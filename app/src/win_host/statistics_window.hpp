#pragma once
// Included in the Windows host namespace after the WebView helpers.
class StatsWindow : public std::enable_shared_from_this<StatsWindow>
{
public:
    StatsWindow(HWND host, HINSTANCE instance, std::filesystem::path appRoot, ComPtr<ICoreWebView2Environment> environment)
        : host_(host), instance_(instance), appRoot_(std::move(appRoot)), environment_(std::move(environment))
    {
    }

    ~StatsWindow() { Close(); }

    bool EnsureOpen(const std::string& matchId, const re1999::Json& snapshot,bool background)
    {
        if (hwnd_ != nullptr && matchId_ == matchId)
        {
            Update(snapshot);
            if (!background) {
                ShowWindow(hwnd_,SW_RESTORE);
                SetForegroundWindow(hwnd_);
            }
            return true;
        }
        Close();
        if (environment_ == nullptr)
        {
            return false;
        }
        matchId_ = matchId;
        pendingSnapshot_ = snapshot;
        hasSnapshot_ = true;
        ready_ = false;

        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = &StatsWindow::WindowProc;
        windowClass.hInstance = instance_;
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        windowClass.lpszClassName = kStatsWindowClass;
        if (RegisterClassExW(&windowClass) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        {
            return false;
        }
        hwnd_ = CreateWindowExW(0, kStatsWindowClass, L"Reverse1999Local — 实时战斗统计",
                                WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1120, 760, nullptr, nullptr,
                                instance_, this);
        if (hwnd_ == nullptr)
        {
            return false;
        }
        if (background) ShowBackground(hwnd_);
        else {
            ShowWindow(hwnd_, SW_SHOWNORMAL);
            SetForegroundWindow(hwnd_);
        }
        UpdateWindow(hwnd_);
        const auto generation = ++generation_;
        auto self = shared_from_this();
        auto handler = Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
            [self,generation](HRESULT result, ICoreWebView2Controller* controller) -> HRESULT {
                if (self->hwnd_ == nullptr || generation!=self->generation_)
                {
                    if (controller != nullptr)
                    {
                        controller->Close();
                    }
                    return S_OK;
                }
                return self->OnControllerCreated(result, controller);
            });
        const HRESULT hr = environment_->CreateCoreWebView2Controller(hwnd_, handler.Get());
        if (FAILED(hr))
        {
            Close();
            return false;
        }
        return true;
    }

    void Update(const re1999::Json& snapshot)
    {
        pendingSnapshot_ = snapshot;
        hasSnapshot_ = true;
        if (ready_)
        {
            PostSnapshot();
        }
    }

    void Close()
    {
        if (hwnd_ != nullptr)
        {
            DestroyWindow(hwnd_);
        }
        hwnd_ = nullptr;
        if (controller_ != nullptr)
        {
            controller_->Close();
            controller_.Reset();
        }
        webview_.Reset();
        ready_ = false;
    }

    [[nodiscard]] bool IsOpen() const noexcept { return hwnd_ != nullptr; }
    [[nodiscard]] const std::string& MatchId() const noexcept { return matchId_; }

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        StatsWindow* window = nullptr;
        if (message == WM_NCCREATE)
        {
            const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
            window = static_cast<StatsWindow*>(create->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));
            window->hwnd_ = hwnd;
        }
        else
        {
            window = reinterpret_cast<StatsWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        if (window != nullptr)
        {
            return window->HandleMessage(message, wParam, lParam);
        }
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
        case WM_SIZE:
            Resize();
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_CLOSE:
            DestroyWindow(hwnd_);
            return 0;
        case WM_DESTROY:
            if (controller_ != nullptr)
            {
                controller_->Close();
                controller_.Reset();
            }
            webview_.Reset();
            hwnd_ = nullptr;
            ready_ = false;
            PostMessageW(host_, kStatsClosed, 0, 0);
            return 0;
        default:
            return DefWindowProcW(hwnd_, message, wParam, lParam);
        }
    }

    HRESULT OnControllerCreated(HRESULT result, ICoreWebView2Controller* controller)
    {
        if (FAILED(result) || controller == nullptr || hwnd_ == nullptr)
        {
            return S_OK;
        }
        controller_ = controller;
        if (FAILED(controller_->get_CoreWebView2(webview_.GetAddressOf())) || webview_ == nullptr)
        {
            return S_OK;
        }
        ComPtr<ICoreWebView2Settings> settings;
        if (SUCCEEDED(webview_->get_Settings(settings.GetAddressOf())) && settings != nullptr)
        {
            settings->put_IsStatusBarEnabled(FALSE);
            settings->put_AreDefaultContextMenusEnabled(FALSE);
            settings->put_IsZoomControlEnabled(FALSE);
            settings->put_AreDevToolsEnabled(FALSE);
        }
        const auto appDirectory = appRoot_.wstring();
        ComPtr<ICoreWebView2_3> webview3;
        if (FAILED(webview_.As(&webview3)) || webview3 == nullptr ||
            FAILED(webview3->SetVirtualHostNameToFolderMapping(
                kAppHost, appDirectory.c_str(), COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW)))
        {
            return S_OK;
        }
        EventRegistrationToken token{};
        webview_->add_NavigationStarting(
            Callback<ICoreWebView2NavigationStartingEventHandler>(
                [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                    LPWSTR uri = nullptr;
                    if (args != nullptr && SUCCEEDED(args->get_Uri(&uri)) && uri != nullptr)
                    {
                        const std::wstring value(uri);
                        CoTaskMemFree(uri);
                        if (!StartsWith(value, L"https://app.re1999.local/web/stats/") &&
                            !StartsWith(value, L"about:"))
                        {
                            args->put_Cancel(TRUE);
                        }
                    }
                    return S_OK;
                })
                .Get(),
            &token);
        webview_->AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
        webview_->add_WebResourceRequested(
            Callback<ICoreWebView2WebResourceRequestedEventHandler>(
                [this](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                    ComPtr<ICoreWebView2WebResourceRequest> request;
                    if (args == nullptr || FAILED(args->get_Request(request.GetAddressOf())) ||
                        request == nullptr)
                    {
                        return S_OK;
                    }
                    LPWSTR uriRaw = nullptr;
                    if (FAILED(request->get_Uri(&uriRaw)) || uriRaw == nullptr)
                    {
                        return S_OK;
                    }
                    const std::wstring uri(uriRaw);
                    CoTaskMemFree(uriRaw);
                    if (!StartsWith(uri, L"https://app.re1999.local/") && !StartsWith(uri, L"data:") &&
                        !StartsWith(uri, L"blob:") && !StartsWith(uri, L"about:") && environment_ != nullptr)
                    {
                        ComPtr<ICoreWebView2WebResourceResponse> response;
                        if (SUCCEEDED(environment_->CreateWebResourceResponse(nullptr, 403, L"Blocked",
                                                                              L"",
                                                                              response.GetAddressOf())))
                        {
                            args->put_Response(response.Get());
                        }
                    }
                    return S_OK;
                })
                .Get(),
            &token);
        webview_->add_WebMessageReceived(
            Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                [this](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                    if (args == nullptr)
                    {
                        return S_OK;
                    }
                    LPWSTR raw = nullptr;
                    if (FAILED(args->get_WebMessageAsJson(&raw)) || raw == nullptr)
                    {
                        return S_OK;
                    }
                    const std::string text = WideToUtf8(raw);
                    CoTaskMemFree(raw);
                    try
                    {
                        const auto message = re1999::Json::parse(text);
                        if (message.is_object() && message.value("type", std::string()) == "stats_ready")
                        {
                            ready_ = true;
                            PostSnapshot();
                        }
                    }
                    catch (...)
                    {
                        // Stats page messages are untrusted; invalid JSON is ignored.
                    }
                    return S_OK;
                })
                .Get(),
            &token);
        Resize();
        controller_->put_IsVisible(TRUE);
        webview_->Navigate(kStatsStartUrl);
        return S_OK;
    }

    void Resize()
    {
        if (controller_ == nullptr || hwnd_ == nullptr)
        {
            return;
        }
        RECT bounds{};
        GetClientRect(hwnd_, &bounds);
        controller_->put_Bounds(bounds);
    }

    void PostSnapshot()
    {
        if (!ready_ || webview_ == nullptr || !hasSnapshot_)
        {
            return;
        }
        const std::wstring wire = Utf8ToWide(pendingSnapshot_.dump());
        webview_->PostWebMessageAsJson(wire.c_str());
    }

    HWND host_ = nullptr;
    unsigned generation_ = 0;
    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    std::filesystem::path appRoot_;
    ComPtr<ICoreWebView2Environment> environment_;
    ComPtr<ICoreWebView2Controller> controller_;
    ComPtr<ICoreWebView2> webview_;
    std::string matchId_;
    re1999::Json pendingSnapshot_ = re1999::Json::object();
    bool hasSnapshot_ = false;
    bool ready_ = false;
};
