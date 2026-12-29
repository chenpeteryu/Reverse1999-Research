#include "re1999/round_request.hpp"
#include "re1999/engine.hpp"
#include "re1999/battle_replay.hpp"
#include "re1999/battle_rules.hpp"

#include <Windows.h>
#include <objbase.h>
#include <wrl.h>
#include <WebView2.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace
{
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

constexpr wchar_t kWindowClass[] = L"Reverse1999LocalWindow";
constexpr wchar_t kAppHost[] = L"app.re1999.local";
constexpr wchar_t kAppStartUrl[] = L"https://app.re1999.local/web/index.html";
constexpr wchar_t kControlPipeName[] = L"\\\\.\\pipe\\re1999local-control";
constexpr UINT kPostedControlMessage = WM_APP + 0x41;

std::wstring Utf8ToWide(const std::string& text)
{
    if (text.empty())
    {
        return {};
    }
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (size <= 0)
    {
        return {};
    }
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    return result;
}

std::string WideToUtf8(const std::wstring& text)
{
    if (text.empty())
    {
        return {};
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0,
                                         nullptr, nullptr);
    if (size <= 0)
    {
        return {};
    }
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr,
                        nullptr);
    return result;
}

std::wstring GetEnvironmentString(const wchar_t* name)
{
    const DWORD needed = GetEnvironmentVariableW(name, nullptr, 0);
    if (needed == 0)
    {
        return {};
    }
    std::wstring buffer(static_cast<std::size_t>(needed), L'\0');
    const DWORD written = GetEnvironmentVariableW(name, buffer.data(), needed);
    if (written == 0 || written >= needed)
    {
        return {};
    }
    buffer.resize(written);
    return buffer;
}

std::filesystem::path GetExecutablePath()
{
    std::wstring buffer(MAX_PATH, L'\0');
    for (;;)
    {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0)
        {
            return {};
        }
        if (length < buffer.size() - 1)
        {
            buffer.resize(length);
            return std::filesystem::path(buffer);
        }
        buffer.resize(buffer.size() * 2);
    }
}

bool StartsWith(const std::wstring& value, const wchar_t* prefix)
{
    return value.rfind(prefix, 0) == 0;
}

class ControlPipeServer : public std::enable_shared_from_this<ControlPipeServer>
{
public:
    explicit ControlPipeServer(HWND window) : window_(window)
    {
    }

    void Start()
    {
        if (running_.exchange(true))
        {
            return;
        }
        auto self = shared_from_this();
        std::thread([self]() { self->Loop(); }).detach();
    }

    void Stop()
    {
        if (!running_.exchange(false))
        {
            return;
        }
        // Unblock ConnectNamedPipe by making one dummy client connection.
        for (int attempt = 0; attempt < 80; ++attempt)
        {
            HANDLE wake = CreateFileW(kControlPipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                      0, nullptr);
            if (wake != INVALID_HANDLE_VALUE)
            {
                CloseHandle(wake);
                break;
            }
            Sleep(5);
        }
    }

    void UpdateState(re1999::Json state)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        lastState_ = std::move(state);
        hasState_ = true;
    }

    void SetReplayHandler(std::function<re1999::Json(const re1999::Json&)> handler)
    {
        std::lock_guard<std::mutex> lock(handlerMutex_);
        replayHandler_ = std::move(handler);
    }

    void SetReplayRoundHandler(std::function<re1999::Json(const re1999::Json&)> handler)
    {
        std::lock_guard<std::mutex> lock(handlerMutex_);
        replayRoundHandler_ = std::move(handler);
    }

    void SetRoundRequestHandler(std::function<re1999::Json()> handler)
    {
        std::lock_guard<std::mutex> lock(handlerMutex_);
        roundRequestHandler_ = std::move(handler);
    }

    void SetCardRulesHandler(std::function<re1999::Json()> handler)
    {
        std::lock_guard<std::mutex> lock(handlerMutex_);
        cardRulesHandler_ = std::move(handler);
    }

    bool PostToUi(const re1999::Json& message) const
    {
        const std::wstring wire = Utf8ToWide(message.dump());
        auto* payload = new std::wstring(wire);
        if (PostMessageW(window_, kPostedControlMessage, 0, reinterpret_cast<LPARAM>(payload)) == FALSE)
        {
            delete payload;
            return false;
        }
        return true;
    }

private:
    void Loop()
    {
        while (running_.load())
        {
            HANDLE pipe = CreateNamedPipeW(
                kControlPipeName,
                PIPE_ACCESS_DUPLEX,
                PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
                PIPE_UNLIMITED_INSTANCES,
                65536,
                65536,
                0,
                nullptr);
            if (pipe == INVALID_HANDLE_VALUE)
            {
                Sleep(50);
                continue;
            }
            BOOL connected = ConnectNamedPipe(pipe, nullptr);
            if (connected == FALSE && GetLastError() == ERROR_PIPE_CONNECTED)
            {
                connected = TRUE;
            }
            if (!connected || !running_.load())
            {
                if (connected != FALSE)
                {
                    DisconnectNamedPipe(pipe);
                }
                CloseHandle(pipe);
                if (!running_.load())
                {
                    break;
                }
                continue;
            }

            std::string request;
            char buffer[4096];
            bool complete = false;
            while (!complete && request.size() < (1u << 20))
            {
                DWORD bytesRead = 0;
                const BOOL ok = ReadFile(pipe, buffer, sizeof(buffer), &bytesRead, nullptr);
                if (bytesRead > 0)
                {
                    request.append(buffer, bytesRead);
                    if (request.find('\n') != std::string::npos)
                    {
                        complete = true;
                    }
                }
                if (ok == FALSE)
                {
                    break;
                }
            }
            if (!request.empty() && request.size() < (1u << 20))
            {
                const std::string response = Process(request);
                DWORD written = 0;
                WriteFile(pipe, response.data(), static_cast<DWORD>(response.size()), &written, nullptr);
                FlushFileBuffers(pipe);
            }
            DisconnectNamedPipe(pipe);
            CloseHandle(pipe);
        }
    }

    std::string Process(const std::string& requestText) const
    {
        re1999::Json response;
        try
        {
            const auto request = re1999::Json::parse(requestText);
            const std::string command = request.value("command", "");
            if (command == "ping")
            {
                response = {{"ok", true}, {"pong", true}};
            }
            else if (command == "state")
            {
                std::lock_guard<std::mutex> lock(mutex_);
                response = {{"ok", true}, {"hasState", hasState_}, {"state", lastState_}};
            }
            else if (command == "post")
            {
                const auto found = request.find("message");
                if (found == request.end() || !found->is_object())
                {
                    response = {{"ok", false}, {"error", "post requires an object 'message'"}};
                }
                else
                {
                    const std::wstring wire = Utf8ToWide(found->dump());
                    auto* payload = new std::wstring(wire);
                    if (PostMessageW(window_, kPostedControlMessage, 0, reinterpret_cast<LPARAM>(payload)) == FALSE)
                    {
                        delete payload;
                        response = {{"ok", false}, {"error", "failed to post to UI thread"}};
                    }
                    else
                    {
                        response = {{"ok", true}, {"accepted", true}};
                    }
                }
            }
            else if (command == "replay_file")
            {
                std::function<re1999::Json(const re1999::Json&)> handler;
                {
                    std::lock_guard<std::mutex> lock(handlerMutex_);
                    handler = replayHandler_;
                }
                if (!handler)
                {
                    response = {{"ok", false}, {"error", "replay handler unavailable"}};
                }
                else
                {
                    response = handler(request);
                }
            }
            else if (command == "replay_round")
            {
                std::function<re1999::Json(const re1999::Json&)> handler;
                {
                    std::lock_guard<std::mutex> lock(handlerMutex_);
                    handler = replayRoundHandler_;
                }
                if (!handler)
                {
                    response = {{"ok", false}, {"error", "replay-round handler unavailable"}};
                }
                else
                {
                    response = handler(request);
                }
            }
            else if (command == "round_request")
            {
                std::function<re1999::Json()> handler;
                {
                    std::lock_guard<std::mutex> lock(handlerMutex_);
                    handler = roundRequestHandler_;
                }
                response = handler ? handler()
                                   : re1999::Json{{"ok", false}, {"error", "round-request handler unavailable"}};
            }
            else if (command == "card_rules")
            {
                std::function<re1999::Json()> handler;
                {
                    std::lock_guard<std::mutex> lock(handlerMutex_);
                    handler = cardRulesHandler_;
                }
                response = handler ? handler()
                                   : re1999::Json{{"ok", false}, {"error", "card-rules handler unavailable"}};
            }
            else
            {
                response = {{"ok", false}, {"error", "unknown control command"}};
            }
        }
        catch (const std::exception& error)
        {
            response = {{"ok", false}, {"error", std::string("invalid control JSON: ") + error.what()}};
        }
        return response.dump() + "\n";
    }

    HWND window_ = nullptr;
    std::atomic<bool> running_{false};
    mutable std::mutex mutex_;
    re1999::Json lastState_ = re1999::Json::object();
    bool hasState_ = false;
    mutable std::mutex handlerMutex_;
    std::function<re1999::Json(const re1999::Json&)> replayHandler_;
    std::function<re1999::Json(const re1999::Json&)> replayRoundHandler_;
    std::function<re1999::Json()> roundRequestHandler_;
    std::function<re1999::Json()> cardRulesHandler_;
};

class App
{
public:
    bool Initialize(HINSTANCE instance, int showCommand)
    {
        instance_ = instance;
        const auto exePath = GetExecutablePath();
        const auto exeDir = exePath.parent_path();
        const std::string exeUtf8 = WideToUtf8(exePath.wstring());
        const auto fromEngine = re1999::Engine::FindAppRoot(exeUtf8);
        if (!fromEngine.empty())
        {
            appRoot_ = fromEngine;
        }
        else if (const auto envRoot = GetEnvironmentString(L"RE1999_APP_ROOT"); !envRoot.empty())
        {
            appRoot_ = std::filesystem::path(envRoot);
        }
        if (appRoot_.empty())
        {
            MessageBoxW(nullptr, L"Cannot locate app root (expected data/, resources/, web/).", L"Reverse1999Local",
                        MB_ICONERROR);
            return false;
        }

        re1999::Diagnostics diagnostics;
        if (!engine_.Load(appRoot_, diagnostics))
        {
            const std::wstring detail = Utf8ToWide(diagnostics.ToJson().dump(2));
            const std::wstring message = L"Failed to load local game data:\n\n" + detail;
            MessageBoxW(nullptr, message.c_str(), L"Reverse1999Local", MB_ICONERROR);
            return false;
        }

        // Merge every loaded character's card rule table (active_1/active_2/unique
        // plus passives; playable flags used for hand payload validation).
        for (const auto& [characterId, character] : engine_.Content().characters)
        {
            (void)characterId;
            const auto table = re1999::battle::CardRuleTableFromCharacterJson(character.definition);
            for (const auto& skill : character.skills)
            {
                if (const auto* info = table.Find(static_cast<int>(skill.id)))
                {
                    cardRules_.Add(*info);
                }
            }
        }

        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = &App::WindowProc;
        windowClass.hInstance = instance_;
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.hbrBackground = CreateSolidBrush(RGB(6, 17, 20));
        windowClass.lpszClassName = kWindowClass;
        if (RegisterClassExW(&windowClass) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        {
            return false;
        }

        int width = 1440;
        int height = 900;
        int x = 0;
        int y = 0;
        MONITORINFO monitorInfo{};
        monitorInfo.cbSize = sizeof(monitorInfo);
        if (GetMonitorInfoW(MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY), &monitorInfo) != FALSE)
        {
            const RECT& work = monitorInfo.rcWork;
            const int workWidth = work.right - work.left;
            const int workHeight = work.bottom - work.top;
            width = (std::max)(1120, (workWidth * 94) / 100);
            height = (std::max)(700, (workHeight * 94) / 100);
            x = work.left + (workWidth - width) / 2;
            y = work.top + (workHeight - height) / 2;
        }
        else
        {
            const int screenWidth = GetSystemMetrics(SM_CXSCREEN);
            const int screenHeight = GetSystemMetrics(SM_CYSCREEN);
            x = (screenWidth - width) / 2;
            y = (screenHeight - height) / 2;
        }
        hwnd_ = CreateWindowExW(0, kWindowClass, L"Reverse1999Local — 重返未来：1999 本地模拟器",
                                WS_OVERLAPPEDWINDOW, x, y, width, height, nullptr, nullptr, instance_, this);
        if (hwnd_ == nullptr)
        {
            return false;
        }
        controlPipe_ = std::make_shared<ControlPipeServer>(hwnd_);
        controlPipe_->SetReplayHandler([this](const re1999::Json& request) { return HandleReplayFileRequest(request); });
        controlPipe_->SetReplayRoundHandler([this](const re1999::Json& request) { return HandleReplayRoundRequest(request); });
        controlPipe_->SetRoundRequestHandler([this]() { return HandleRoundRequestQuery(); });
        controlPipe_->SetCardRulesHandler([this]() { return HandleCardRulesQuery(); });
        controlPipe_->Start();
        ShowWindow(hwnd_, showCommand);
        UpdateWindow(hwnd_);
        InitializeWebView(exeDir);
        return true;
    }

    int Run()
    {
        MSG message{};
        while (GetMessageW(&message, nullptr, 0, 0) > 0)
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        return static_cast<int>(message.wParam);
    }

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        App* app = nullptr;
        if (message == WM_NCCREATE)
        {
            const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
            app = static_cast<App*>(create->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
            app->hwnd_ = hwnd;
        }
        else
        {
            app = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        if (app != nullptr)
        {
            return app->HandleMessage(message, wParam, lParam);
        }
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
        case kPostedControlMessage:
        {
            std::unique_ptr<std::wstring> payload(reinterpret_cast<std::wstring*>(lParam));
            if (webview_ != nullptr && payload != nullptr)
            {
                webview_->PostWebMessageAsJson(payload->c_str());
            }
            return 0;
        }
        case WM_GETMINMAXINFO:
            if (lParam != 0)
            {
                auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
                UINT dpi = GetDpiForWindow(hwnd_);
                if (dpi == 0)
                {
                    dpi = 96;
                }
                info->ptMinTrackSize.x = MulDiv(1120, static_cast<int>(dpi), 96);
                info->ptMinTrackSize.y = MulDiv(700, static_cast<int>(dpi), 96);
            }
            return 0;
        case WM_SIZE:
            ResizeWebView();
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_DESTROY:
            if (controlPipe_ != nullptr)
            {
                controlPipe_->Stop();
            }
            if (controller_ != nullptr)
            {
                controller_->Close();
                controller_.Reset();
            }
            webview_.Reset();
            environment_.Reset();
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd_, message, wParam, lParam);
        }
    }

    std::filesystem::path GetUserDataFolder(const std::filesystem::path& exeDir) const
    {
        if (const auto overrideDir = GetEnvironmentString(L"RE1999_WEBVIEW_USER_DATA"); !overrideDir.empty())
        {
            return std::filesystem::path(overrideDir);
        }
        if (const auto localAppData = GetEnvironmentString(L"LOCALAPPDATA"); !localAppData.empty())
        {
            return std::filesystem::path(localAppData) / L"Reverse1999Local" / L"WebView2";
        }
        return exeDir / L"WebView2Data";
    }

    void InitializeWebView(const std::filesystem::path& exeDir)
    {
        if (const auto debugPort = GetEnvironmentString(L"RE1999_DEBUG_PORT"); !debugPort.empty())
        {
            const std::wstring browserArguments = L"--remote-debugging-port=" + debugPort;
            SetEnvironmentVariableW(L"WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS", browserArguments.c_str());
        }
        const auto userDataFolder = GetUserDataFolder(exeDir);
        std::error_code error;
        std::filesystem::create_directories(userDataFolder, error);

        auto handler = Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [this](HRESULT result, ICoreWebView2Environment* environment) -> HRESULT {
                return OnEnvironmentCreated(result, environment);
            });
        const HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(nullptr, userDataFolder.c_str(), nullptr,
                                                                    handler.Get());
        if (FAILED(hr))
        {
            ShowFatal(L"CreateCoreWebView2EnvironmentWithOptions", hr);
        }
    }

    HRESULT OnEnvironmentCreated(HRESULT result, ICoreWebView2Environment* environment)
    {
        if (FAILED(result) || environment == nullptr)
        {
            ShowFatal(L"WebView2 environment creation", result);
            return S_OK;
        }
        environment_ = environment;
        auto handler = Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
            [this](HRESULT controllerResult, ICoreWebView2Controller* controller) -> HRESULT {
                return OnControllerCreated(controllerResult, controller);
            });
        const HRESULT hr = environment_->CreateCoreWebView2Controller(hwnd_, handler.Get());
        if (FAILED(hr))
        {
            ShowFatal(L"CreateCoreWebView2Controller", hr);
        }
        return S_OK;
    }

    HRESULT OnControllerCreated(HRESULT result, ICoreWebView2Controller* controller)
    {
        if (FAILED(result) || controller == nullptr)
        {
            ShowFatal(L"WebView2 controller creation", result);
            return S_OK;
        }
        controller_ = controller;
        if (FAILED(controller_->get_CoreWebView2(webview_.GetAddressOf())) || webview_ == nullptr)
        {
            ShowFatal(L"get_CoreWebView2", E_FAIL);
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
            ShowFatal(L"SetVirtualHostNameToFolderMapping", E_FAIL);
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
                        if (!StartsWith(value, L"https://app.re1999.local/web/") &&
                            !StartsWith(value, L"about:"))
                        {
                            args->put_Cancel(TRUE);
                        }
                    }
                    return S_OK;
                })
                .Get(),
            &token);

        webview_->add_NewWindowRequested(
            Callback<ICoreWebView2NewWindowRequestedEventHandler>(
                [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
                    if (args != nullptr)
                    {
                        args->put_Handled(TRUE);
                    }
                    return S_OK;
                })
                .Get(),
            &token);

        webview_->AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
        webview_->add_WebResourceRequested(
            Callback<ICoreWebView2WebResourceRequestedEventHandler>(
                [this](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                    return OnWebResourceRequested(args);
                })
                .Get(),
            &token);

        webview_->add_WebMessageReceived(
            Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                [this](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                    return OnWebMessageReceived(args);
                })
                .Get(),
            &token);

        ResizeWebView();
        controller_->put_IsVisible(TRUE);
        const HRESULT navigateResult = webview_->Navigate(kAppStartUrl);
        if (FAILED(navigateResult))
        {
            ShowFatal(L"Navigate", navigateResult);
        }
        return S_OK;
    }

    HRESULT OnWebResourceRequested(ICoreWebView2WebResourceRequestedEventArgs* args)
    {
        if (args == nullptr)
        {
            return S_OK;
        }
        ComPtr<ICoreWebView2WebResourceRequest> request;
        if (FAILED(args->get_Request(request.GetAddressOf())) || request == nullptr)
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
        if (StartsWith(uri, L"https://app.re1999.local/"))
        {
            return S_OK;
        }
        if (StartsWith(uri, L"data:") || StartsWith(uri, L"blob:") || StartsWith(uri, L"about:"))
        {
            return S_OK;
        }
        if (environment_ != nullptr)
        {
            ComPtr<ICoreWebView2WebResourceResponse> response;
            if (SUCCEEDED(environment_->CreateWebResourceResponse(nullptr, 403, L"Blocked", L"",
                                                                  response.GetAddressOf())))
            {
                args->put_Response(response.Get());
            }
        }
        return S_OK;
    }

    HRESULT OnWebMessageReceived(ICoreWebView2WebMessageReceivedEventArgs* args)
    {
        if (args == nullptr)
        {
            return S_OK;
        }
        LPWSTR jsonRaw = nullptr;
        if (FAILED(args->get_WebMessageAsJson(&jsonRaw)) || jsonRaw == nullptr)
        {
            return S_OK;
        }
        const std::string jsonText = WideToUtf8(jsonRaw);
        CoTaskMemFree(jsonRaw);
        HandleWebMessage(jsonText);
        return S_OK;
    }

    void HandleWebMessage(const std::string& jsonText)
    {
        re1999::Json message;
        try
        {
            message = re1999::Json::parse(jsonText);
        }
        catch (const std::exception& error)
        {
            SendError("HOST_BAD_JSON", std::string("invalid web message: ") + error.what());
            return;
        }
        if (!message.is_object() || message.value("protocol", 0) != 1 ||
            !message.contains("type") || !message.at("type").is_string())
        {
            SendError("HOST_BAD_MESSAGE", "web message has no protocol 1/type");
            return;
        }
        const std::string type = message.at("type").get<std::string>();
        if (type == "ui_ready")
        {
            SendJson(engine_.BuildCatalogMessage());
            return;
        }
        if (type == "battle_preview_request")
        {
            const std::string stageId = message.value("stageId", "");
            std::vector<std::string> party;
            if (const auto found = message.find("party"); found != message.end() && found->is_array())
            {
                for (const auto& item : *found)
                {
                    if (item.is_string())
                    {
                        party.push_back(item.get<std::string>());
                    }
                }
            }
            const re1999::Json preview = engine_.BuildBattlePreviewMessage(stageId, party);
            if (preview.value("type", std::string()) == "battle_preview")
            {
                std::lock_guard<std::mutex> lock(battleMutex_);
                battlePreviewJson_ = preview;
                battleRuntime_ = re1999::battle::BattleRuntimeFromPreview(preview);
                hasBattleRuntime_ = true;
                pending_.Reset();
                ++battleRevision_;
            }
            SendJson(preview);
            return;
        }
        if (type == "app_state")
        {
            if (controlPipe_ != nullptr)
            {
                controlPipe_->UpdateState(message.value("state", re1999::Json::object()));
            }
            return;
        }
        if (type == "battle_round_request")
        {
            std::lock_guard<std::mutex> lock(battleMutex_);
            if (!hasBattleRuntime_)
            {
                SendError("ROUND_REQUEST_NO_PREVIEW", "no active battle preview");
                return;
            }
            const auto error = pending_.Submit(message, battlePreviewJson_, battleRuntime_, cardRules_);
            if (error) SendError(error->code, error->message);
            else ++battleRevision_;
            return;
        }
        SendError("HOST_UNKNOWN_MESSAGE", "unsupported web message type: " + type);
    }

    void SendJson(const re1999::Json& payload)
    {
        if (webview_ == nullptr)
        {
            return;
        }
        const std::wstring wide = Utf8ToWide(payload.dump());
        webview_->PostWebMessageAsJson(wide.c_str());
    }

    void SendError(const std::string& code, const std::string& message)
    {
        SendJson(re1999::Json{{"protocol", 1}, {"type", "host_error"}, {"code", code}, {"message", message}});
    }

    static re1999::Json IssuesToJson(const std::vector<re1999::battle::ReplayIssue>& issues)
    {
        re1999::Json list = re1999::Json::array();
        for (const auto& issue : issues)
        {
            list.push_back({{"code", issue.code}, {"path", issue.path}, {"message", issue.message}});
        }
        return list;
    }

    // Pipe-thread handler for {"command":"replay_file","replay":{BattleReplay}}.
    // Replays from the stored preview, updates the host runtime on success, and
    // posts a "battle_state" message to the page (protocol 1).
    re1999::Json HandleReplayFileRequest(const re1999::Json& request)
    {
        const auto replayIt = request.find("replay");
        if (replayIt == request.end() || !replayIt->is_object())
        {
            return re1999::Json{{"ok", false}, {"error", "replay_file requires an object 'replay'"}};
        }
        re1999::Json preview;
        std::uint64_t revision = 0;
        {
            std::lock_guard<std::mutex> lock(battleMutex_);
            if (!hasBattleRuntime_)
            {
                return re1999::Json{{"ok", false}, {"error", "no active battle preview; run ui start-battle first"}};
            }
            preview = battlePreviewJson_;
            revision = battleRevision_;
        }
        re1999::battle::BattleRuntime finalRuntime;
        const auto result = re1999::battle::ReplayBattleFile(preview, *replayIt, cardRules_, &finalRuntime);
        re1999::Json message = {
            {"protocol", 1},
            {"type", "battle_state"},
            {"ok", result.ok},
            {"state", result.state},
            {"events", result.events},
            {"skipped", IssuesToJson(result.skipped)},
            {"ignoredFields", result.ignoredFields},
        };
        if (!result.ok)
        {
            message["errors"] = IssuesToJson(result.errors);
        }
        else
        {
            std::lock_guard<std::mutex> lock(battleMutex_);
            if (revision != battleRevision_)
                return re1999::Json{{"ok", false}, {"error", "battle changed during replay"}};
            battleRuntime_ = std::move(finalRuntime);
            pending_.Reset();
            ++battleRevision_;
            message["cardRules"] =
                re1999::battle::BattleCardRulesToJson(re1999::battle::EvaluateBattleCardRules(battleRuntime_, cardRules_));
        }
        bool posted = false;
        if (controlPipe_ != nullptr)
        {
            posted = controlPipe_->PostToUi(message);
        }
        re1999::Json response = {
            {"ok", result.ok},
            {"state", result.state},
            {"errors", IssuesToJson(result.errors)},
            {"events", result.events},
            {"skipped", IssuesToJson(result.skipped)},
            {"ignoredFields", result.ignoredFields},
            {"posted", posted},
        };
        if (!result.ok)
        {
            response["error"] = "replay rejected";
        }
        return response;
    }

    // Pipe-thread handler for {"command":"replay_round","packet":{RoundPacket}}.
    // Applies ONE authoritative round packet to the persistent host BattleRuntime
    // (initialized from the last battle preview). On success the runtime is
    // committed and a battle_state message is posted; on failure nothing changes.
    re1999::Json HandleReplayRoundRequest(const re1999::Json& request)
    {
        const auto packetIt = request.find("packet");
        if (packetIt == request.end() || !packetIt->is_object())
        {
            return re1999::Json{{"ok", false}, {"error", "replay_round requires an object 'packet'"}};
        }
        re1999::battle::ReplayResult result;
        bool posted = false;
        {
            std::lock_guard<std::mutex> lock(battleMutex_);
            if (!hasBattleRuntime_)
            {
                return re1999::Json{{"ok", false}, {"error", "no active battle preview; run ui start-battle first"}};
            }
            re1999::battle::BattleRuntime work = battleRuntime_;
            result = re1999::battle::ApplyRoundPacket(work, *packetIt, cardRules_);
            if (result.ok)
            {
                battleRuntime_ = std::move(work);
                pending_.Reset();
                ++battleRevision_;
            }
            re1999::Json message = {
                {"protocol", 1},
                {"type", "battle_state"},
                {"ok", result.ok},
                {"state", result.state},
                {"events", result.events},
                {"skipped", IssuesToJson(result.skipped)},
                {"ignoredFields", result.ignoredFields},
            };
            if (!result.ok)
            {
                message["errors"] = IssuesToJson(result.errors);
            }
            else
            {
                message["cardRules"] =
                    re1999::battle::BattleCardRulesToJson(re1999::battle::EvaluateBattleCardRules(battleRuntime_, cardRules_));
            }
            if (controlPipe_ != nullptr)
            {
                posted = controlPipe_->PostToUi(message);
            }
        }
        re1999::Json response = {
            {"ok", result.ok},
            {"state", result.state},
            {"errors", IssuesToJson(result.errors)},
            {"events", result.events},
            {"skipped", IssuesToJson(result.skipped)},
            {"ignoredFields", result.ignoredFields},
            {"posted", posted},
        };
        if (!result.ok)
        {
            response["error"] = "round packet rejected";
        }
        return response;
    }

    // Pipe-thread handler for {"command":"round_request"}: returns the last
    // RoundRequest (opers) submitted by the page in authoritative mode.
    re1999::Json HandleRoundRequestQuery()
    {
        std::lock_guard<std::mutex> lock(battleMutex_);
        return re1999::Json{{"ok", true}, {"hasRequest", pending_.HasRequest()}, {"request", pending_.Request()}};
    }

    // Pipe-thread handler for {"command":"card_rules"}: host-computed client
    // front-end rule projection over the current BattleRuntime (play/move costs,
    // canPlay/canMove, combine-with-next, baseline isCardOpEnd).
    re1999::Json HandleCardRulesQuery()
    {
        std::lock_guard<std::mutex> lock(battleMutex_);
        if (!hasBattleRuntime_)
        {
            return re1999::Json{{"ok", true}, {"hasBattleRuntime", false}, {"cardRules", nullptr}};
        }
        return re1999::Json{
            {"ok", true},
            {"hasBattleRuntime", true},
            {"cardRules",
             re1999::battle::BattleCardRulesToJson(re1999::battle::EvaluateBattleCardRules(battleRuntime_, cardRules_))},
        };
    }

    void ResizeWebView()
    {
        if (controller_ == nullptr || hwnd_ == nullptr)
        {
            return;
        }
        RECT bounds{};
        GetClientRect(hwnd_, &bounds);
        controller_->put_Bounds(bounds);
    }

    void ShowFatal(const wchar_t* operation, HRESULT result)
    {
        wchar_t message[512]{};
        swprintf_s(message, L"%s failed (HRESULT 0x%08X).\n\nInstall or repair the Microsoft Edge WebView2 Runtime and retry.",
                   operation, static_cast<unsigned int>(result));
        MessageBoxW(hwnd_, message, L"Reverse1999Local — WebView2", MB_ICONERROR);
    }

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    std::filesystem::path appRoot_;
    re1999::Engine engine_;
    re1999::battle::CardRuleTable cardRules_;
    std::mutex battleMutex_;
    re1999::Json battlePreviewJson_ = re1999::Json::object();
    re1999::battle::BattleRuntime battleRuntime_;
    bool hasBattleRuntime_ = false;
    std::uint64_t battleRevision_ = 0;
    re1999::battle::PendingRound pending_;
    ComPtr<ICoreWebView2Environment> environment_;
    ComPtr<ICoreWebView2Controller> controller_;
    ComPtr<ICoreWebView2> webview_;
    std::shared_ptr<ControlPipeServer> controlPipe_;
};
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE /*previousInstance*/, PWSTR /*commandLine*/,
                    int showCommand)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
    {
        return 1;
    }
    int exitCode = 1;
    {
        App app;
        if (app.Initialize(instance, showCommand))
        {
            exitCode = app.Run();
        }
    }
    CoUninitialize();
    return exitCode;
}
