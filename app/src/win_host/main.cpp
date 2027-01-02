#include "re1999/round_request.hpp"
#include "re1999/engine.hpp"
#include "re1999/battle_replay.hpp"
#include "re1999/battle_rules.hpp"
#include "re1999/local_match.hpp"
#include "re1999/extensions.hpp"
#include "re1999/stage10805.hpp"

#include <Windows.h>
#include <objbase.h>
#include <wrl.h>
#include <WebView2.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <iomanip>
#include <map>
#include <memory>
#include <mutex>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

constexpr wchar_t kWindowClass[] = L"Reverse1999LocalWindow";
constexpr wchar_t kStatsWindowClass[] = L"Reverse1999LocalStatsWindow";
constexpr wchar_t kAppHost[] = L"app.re1999.local";
constexpr wchar_t kAppStartUrl[] = L"https://app.re1999.local/web/index.html";
constexpr wchar_t kStatsStartUrl[] = L"https://app.re1999.local/web/stats/index.html";
constexpr wchar_t kControlPipeName[] = L"\\\\.\\pipe\\re1999local-control";
constexpr UINT kStatsClosed = WM_APP + 0x42;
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

// Show directly at the bottom. A first ShowWindow call can inherit a launcher's
// STARTF_USESHOWWINDOW override. Never alter Z order again after this initial show.
void ShowBackground(HWND window)
{
    SetWindowPos(window,HWND_BOTTOM,0,0,0,0,
        SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
}
#include "statistics_window.hpp"
#include "startup.hpp"
#include "formations.hpp"

void StartupError(HWND window,const wchar_t* message,const wchar_t* title,UINT flags)
{
    if (__argc<=1)
    {
        MessageBoxW(window,message,title,flags);
        return;
    }
    // Keep redirected stderr intact. GUI processes normally have no console.
    HANDLE output=GetStdHandle(STD_ERROR_HANDLE);
    if (!output || output==INVALID_HANDLE_VALUE || GetFileType(output)==FILE_TYPE_UNKNOWN)
    {
        AttachConsole(ATTACH_PARENT_PROCESS);
        output=GetStdHandle(STD_ERROR_HANDLE);
    }
    const std::wstring line=std::wstring(title)+L": "+message+L"\r\n";
    DWORD mode=0,written=0;
    if (GetConsoleMode(output,&mode))
        WriteConsoleW(output,line.data(),static_cast<DWORD>(line.size()),&written,nullptr);
    else
    {
        const auto bytes=WideToUtf8(line);
        WriteFile(output,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr);
    }
    PostQuitMessage(1);
}

class App
{
    re1999::Json psychubes_=re1999::Json::object();
    bool background_=false;
public:
    bool Initialize(HINSTANCE instance, int showCommand)
    {
        instance_ = instance;
        for (int i=1;i<__argc;++i)
            if (std::wstring_view(__wargv[i])==L"--background") background_=true;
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
            StartupError(nullptr, L"Cannot locate app root (expected data/, resources/, web/).", L"Reverse1999Local",
                        MB_ICONERROR);
            return false;
        }

        if (!startup_.Acquire(appRoot_,background_))
        {
            if (__argc>1) StartupError(nullptr,L"同目录已有运行实例。请关闭该实例或使用独立测试目录。",L"APP_ALREADY_RUNNING",MB_ICONERROR);
            return false;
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
        startup_.Bind(hwnd_,appRoot_);
        if (background_) ShowBackground(hwnd_);
        else ShowWindow(hwnd_,showCommand);
        UpdateWindow(hwnd_);
        re1999::Diagnostics diagnostics;
        std::atomic<bool> closing=false;
        auto load=std::async(std::launch::async,[&] {
            extensions_.Read(appRoot_);
            startup_.Set(5,L"扫描角色、敌人和关卡包");
            std::set<std::string> selected;
            for (int i=1;i<__argc;++i)
            {
                std::wstring value=__wargv[i];
                if (value==L"--characters")
                    value=(i+1<__argc) ? __wargv[++i] : L"";
                else if (value.starts_with(L"--characters=")) value.erase(0,13);
                else if (value.starts_with(L"--character"))
                    throw std::runtime_error("Invalid option. Use --characters 3066,3053");
                else continue;
                for (size_t start=0;;)
                {
                    const auto end=value.find(L',',start);
                    auto id=value.substr(start,end-start);
                    if (id.starts_with(L"character.") || id.starts_with(L"character_")) id.erase(0,10);
                    if (id.empty() || id.front()==L'0' || id.find_first_not_of(L"0123456789")!=std::wstring::npos)
                        throw std::runtime_error("--characters 参数错误，请使用 --characters 3066,3053");
                    selected.insert(WideToUtf8(id));
                    if (end==std::wstring::npos) break;
                    start=end+1;
                }
            }
            if (!engine_.Load(appRoot_, diagnostics,[&](std::size_t index,std::size_t total,const auto& path) {
                if (closing) throw std::runtime_error("cancelled");
                const auto name=path.filename()=="definition.json" ? path.parent_path().filename() : path.filename();
                startup_.Set(10+static_cast<int>(70*(index-1)/total),
                    L"读取数据并校验资源    "+std::to_wstring(index)+L" / "+std::to_wstring(total)+L"    "+name.wstring());
            },selected)) return false;
            startup_.Set(80,L"建立角色技能和卡牌规则");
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
            return true;
        });
        while (load.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)
        {
            MSG msg{};
            while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))
            {
                if (msg.message==WM_QUIT) { closing=true; return false; }
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if (!IsWindow(hwnd_)) { closing=true; return false; }
            InvalidateRect(hwnd_,nullptr,FALSE);
            UpdateWindow(hwnd_);
            MsgWaitForMultipleObjects(0,nullptr,FALSE,70,QS_ALLINPUT);
        }
        try
        {
            if (!load.get()) throw std::runtime_error(diagnostics.ToJson().dump(2));
        }
        catch (const std::exception& error)
        {
            StartupError(hwnd_,Utf8ToWide(error.what()).c_str(),L"本地资源加载失败",MB_ICONERROR);
            return false;
        }
        Progress(85,L"启动 WebView2 界面");
        SetTimer(hwnd_,901,45000,nullptr);
        if (const auto fixtureEnv = GetEnvironmentString(L"RE1999_LOCAL_FIXTURE"); !fixtureEnv.empty())
        {
            fixturePath_ = WideToUtf8(fixtureEnv);
            LoadFixtureFile(fixturePath_);
        }

        controlPipe_ = std::make_shared<ControlPipeServer>(hwnd_);
        controlPipe_->SetReplayHandler([this](const re1999::Json& request) { return HandleReplayFileRequest(request); });
        controlPipe_->SetReplayRoundHandler([this](const re1999::Json& request) { return HandleReplayRoundRequest(request); });
        controlPipe_->SetRoundRequestHandler([this]() { return HandleRoundRequestQuery(); });
        controlPipe_->SetCardRulesHandler([this]() { return HandleCardRulesQuery(); });
        controlPipe_->Start();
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
        case WM_PAINT:
            if (startup_.visible) { startup_.Paint(hwnd_); return 0; }
            return DefWindowProcW(hwnd_,message,wParam,lParam);
        case WM_TIMER:
            if (wParam==901 && startup_.visible) {
                Reveal();
                StartupError(hwnd_,L"界面加载超时，请检查本地资源和 WebView2。",L"启动提示",MB_ICONWARNING);
            }
            return 0;
        case kStatsClosed:
            if (statsWindow_ && !statsWindow_->IsOpen())
                SendJson({{"protocol",1},{"type","stats_closed"},{"matchId",statsWindow_->MatchId()}});
            return 0;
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
            statsWindow_.reset();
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
        const auto debugPort = GetEnvironmentString(L"RE1999_DEBUG_PORT");
        if (background_ || !debugPort.empty())
        {
            auto browserArguments=GetEnvironmentString(L"WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS");
            if (!debugPort.empty()) browserArguments+=L" --remote-debugging-port=" + debugPort;
            if (background_) browserArguments+=L" --disable-backgrounding-occluded-windows --disable-renderer-backgrounding --disable-background-timer-throttling";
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
        controller_->put_IsVisible(!startup_.visible);
        Progress(90,L"加载界面和渲染组件");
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
        try
        {
            DispatchWebMessage(jsonText);
        }
        catch (const std::exception& error)
        {
            SendError("HOST_BAD_MESSAGE", std::string("invalid web message: ") + error.what());
        }
        catch (...)
        {
            SendError("HOST_BAD_MESSAGE", "invalid web message");
        }
    }

    void DispatchWebMessage(const std::string& jsonText)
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
        if (!message.is_object() || !message.contains("protocol") || !message.at("protocol").is_number_integer() ||
            message.at("protocol").get<long long>() != 1 ||
            !message.contains("type") || !message.at("type").is_string())
        {
            SendError("HOST_BAD_MESSAGE", "web message has no protocol 1/type");
            return;
        }
        const std::string type = message.at("type").get<std::string>();
        if (type=="formation_list" || type=="formation_save")
        {
            SendJson(FormationRequest(appRoot_,message,engine_.Content()));
            return;
        }
        if (type=="startup_ready") { Reveal(); return; }
        if (type=="startup_render") { Reveal(); return; }
        if (type == "ui_ready")
        {
            Progress(94,L"准备角色、关卡和特效索引");
            re1999::Json catalog = engine_.BuildCatalogMessage();
            std::ifstream equipment(appRoot_/"data"/"psychubes.json");
            if (equipment) {
                auto data=re1999::Json::parse(equipment,nullptr,false);
                if (data.is_object()) psychubes_=std::move(data);
            }
            catalog["psychubes"]=psychubes_;
            catalog["extensions"]=extensions_.entries;
            catalog["extensionErrors"]=extensions_.errors;
            catalog["localFixture"] = fixtureMode_;
            catalog["localFixtureConfigured"] = !fixturePath_.empty();
            if (!fixtureError_.empty())
            {
                catalog["localFixtureError"] = fixtureError_;
            }
            SendJson(catalog);
            return;
        }
        if (type == "local_start")
        {
            HandleLocalStart(message);
            return;
        }
        if (type == "local_state" || type == "local_preview" || type == "local_submit" || type == "local_step")
        {
            HandleLocalRequest(type, message);
            return;
        }
        if (type == "stats_open")
        {
            if (extensions_.statistics) HandleStatsOpen(message);
            else SendError("DISABLED","statistics");
            return;
        }
        if (type == "stats_close")
        {
            HandleStatsClose(message);
            return;
        }
        if (type == "replay_setup_request")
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
            const re1999::Json preview = engine_.BuildReplaySetupMessage(stageId, party);
            if (preview.value("type", std::string()) == "replay_setup")
            {
                std::lock_guard<std::mutex> lock(battleMutex_);
                replaySetupJson_ = preview;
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
            const auto error = pending_.Submit(message, replaySetupJson_, battleRuntime_, cardRules_);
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

    static re1999::Json MakeLocalResult(bool ok, const std::string& error, const re1999::Json& state,
                                        const re1999::Json& events, const std::string& detail = {})
    {
        re1999::Json reply = {
            {"type", "local_result"},
            {"protocol", 1},
            {"ok", ok},
            {"error", error},
            {"state", state},
            {"events", events},
        };
        if (!detail.empty())
        {
            reply["detail"] = detail;
        }
        return reply;
    }

    void ClearFixtureTransport()
    {
        fixtureInitialResponse_ = re1999::Json();
        fixtureReusable_.clear();
        fixtureQueues_.clear();
    }

    void LoadFixtureFile(const std::string& path)
    {
        fixtureMode_ = false;
        fixtureError_.clear();
        ClearFixtureTransport();
        try
        {
            std::ifstream input(std::filesystem::path(Utf8ToWide(path)), std::ios::binary);
            if (!input)
            {
                throw std::runtime_error("cannot open local fixture file: " + path);
            }
            const re1999::Json frames = re1999::Json::parse(input);
            if (!frames.is_array() || frames.empty())
            {
                throw std::runtime_error("local fixture must be a non-empty JSON array");
            }
            for (std::size_t index = 0; index < frames.size(); ++index)
            {
                const auto& frame = frames.at(index);
                if (!frame.is_object() || !frame.contains("request") || !frame.at("request").is_object() ||
                    !frame.contains("response") || !frame.at("response").is_object())
                {
                    throw std::runtime_error("local fixture frame " + std::to_string(index) +
                                             " requires object request/response");
                }
                const auto& request = frame.at("request");
                const auto& response = frame.at("response");
                if (!request.contains("type") || !request.at("type").is_string())
                {
                    throw std::runtime_error("local fixture frame " + std::to_string(index) +
                                             " has no string request.type");
                }
                const std::string requestType = request.at("type").get<std::string>();
                const std::string key = request.dump();
                if (requestType == "local_state")
                {
                    if (fixtureInitialResponse_.is_null())
                    {
                        fixtureInitialResponse_ = response;
                    }
                    continue;
                }
                if (requestType == "local_preview")
                {
                    fixtureReusable_[key] = response;
                    continue;
                }
                fixtureQueues_[key].push_back(response);
            }
            if (!fixtureInitialResponse_.is_object() || !fixtureInitialResponse_.contains("ok") ||
                !fixtureInitialResponse_.at("ok").is_boolean() ||
                !fixtureInitialResponse_.at("ok").get<bool>() ||
                !fixtureInitialResponse_.contains("state") || !fixtureInitialResponse_.at("state").is_object())
            {
                throw std::runtime_error("local fixture has no valid local_state response");
            }
            const auto& state = fixtureInitialResponse_.at("state");
            if (!state.contains("matchId") || !state.at("matchId").is_string() ||
                state.at("matchId").get<std::string>().empty())
            {
                throw std::runtime_error("local fixture local_state has no matchId");
            }
            fixtureMode_ = true;
        }
        catch (const std::exception& error)
        {
            fixtureMode_ = false;
            fixtureError_ = error.what();
            ClearFixtureTransport();
        }
    }

    static std::uint64_t RevisionOf(const re1999::Json& state)
    {
        if (!state.is_object() || !state.contains("revision"))
        {
            return 0;
        }
        const auto& value = state.at("revision");
        if (value.is_number_unsigned())
        {
            return value.get<std::uint64_t>();
        }
        if (value.is_number_integer())
        {
            const long long revision = value.get<long long>();
            return revision < 0 ? 0 : static_cast<std::uint64_t>(revision);
        }
        return 0;
    }

    bool UpdateLocalState(const re1999::Json& state, bool pushStatistics)
    {
        if (!state.is_object() || !state.contains("matchId") || !state.at("matchId").is_string())
        {
            return false;
        }
        const std::string matchId = state.at("matchId").get<std::string>();
        if (matchId.empty())
        {
            return false;
        }
        if (hasLocalState_ && matchId == localMatchId_ && RevisionOf(state) < RevisionOf(localState_))
        {
            return false;
        }
        if (matchId != localMatchId_)
        {
            if (statsWindow_ != nullptr)
            {
                statsWindow_->Close();
            }
            localEntityInfo_.clear();
        }
        localMatchId_ = matchId;
        localState_ = state;
        hasLocalState_ = true;

        const auto battleIt = state.find("battle");
        if (battleIt != state.end() && battleIt->is_object())
        {
            const auto entitiesIt = battleIt->find("entities");
            if (entitiesIt != battleIt->end() && entitiesIt->is_array())
            {
                for (const auto& entity : *entitiesIt)
                {
                    if (!entity.is_object() || !entity.contains("entityId") ||
                        !entity.at("entityId").is_string())
                    {
                        continue;
                    }
                    const std::string entityId = entity.at("entityId").get<std::string>();
                    if (entityId.empty())
                    {
                        continue;
                    }
                    const auto stringField = [&entity](const char* key) -> std::string {
                        const auto found = entity.find(key);
                        return found != entity.end() && found->is_string() ? found->get<std::string>()
                                                                           : std::string();
                    };
                    const auto boolField = [&entity](const char* key) -> bool {
                        const auto found = entity.find(key);
                        return found != entity.end() && found->is_boolean() && found->get<bool>();
                    };
                    const auto intField = [&entity](const char* key) -> int {
                        const auto found = entity.find(key);
                        if (found == entity.end())
                        {
                            return 0;
                        }
                        if (found->is_number_integer())
                        {
                            return found->get<int>();
                        }
                        if (found->is_number_unsigned())
                        {
                            return static_cast<int>(found->get<unsigned int>());
                        }
                        return 0;
                    };

                    const std::string characterId = stringField("characterId");
                    std::string label = entityId;
                    if (!characterId.empty())
                    {
                        const auto character = engine_.Content().characters.find(characterId);
                        if (character != engine_.Content().characters.end() && !character->second.name.empty())
                        {
                            label = character->second.name;
                        }
                        else
                        {
                            label = characterId;
                        }
                    }
                    localEntityInfo_[entityId] = re1999::Json{
                        {"entityId", entityId},
                        {"label", label},
                        {"characterId", characterId},
                        {"team", stringField("team")},
                        {"position", intField("position")},
                        {"isSub", boolField("isSub")},
                        {"listType", stringField("listType")},
                        {"dead", boolField("dead")},
                        {"currentHp", intField("currentHp")},
                        {"maxHp", intField("maxHp")},
                    };
                }
            }
        }

        // Statistics are player-side only. The mainline core already registers
        // only allied rows; this guard also filters legacy/fixture responses so
        // the host snapshot and UI never receive enemy statistic rows.
        if (localState_.contains("statistics") && localState_.at("statistics").is_object())
        {
            auto& statistics = localState_.at("statistics");
            if (statistics.contains("rows") && statistics.at("rows").is_array())
            {
                re1999::Json visibleRows = re1999::Json::array();
                for (const auto& row : statistics.at("rows"))
                {
                    if (!row.is_object() || !row.contains("entityId") ||
                        !row.at("entityId").is_string())
                    {
                        visibleRows.push_back(row);
                        continue;
                    }
                    const auto info = localEntityInfo_.find(row.at("entityId").get<std::string>());
                    if (info != localEntityInfo_.end() && info->second.is_object() &&
                        info->second.value("team", std::string()) == "enemy")
                    {
                        continue;
                    }
                    visibleRows.push_back(row);
                }
                statistics["rows"] = std::move(visibleRows);
            }
        }

        if (pushStatistics && statsWindow_ != nullptr && statsWindow_->IsOpen() &&
            statsWindow_->MatchId() == localMatchId_)
        {
            statsWindow_->Update(BuildStatsSnapshot());
        }
        return true;
    }

    re1999::Json BuildStatsSnapshot() const
    {
        re1999::Json statistics = re1999::Json::object();
        const auto statisticsIt = localState_.find("statistics");
        if (statisticsIt != localState_.end() && statisticsIt->is_object())
        {
            statistics = *statisticsIt;
        }
        re1999::Json entities = re1999::Json::array();
        for (const auto& [entityId, entity] : localEntityInfo_)
        {
            (void)entityId;
            if (entity.is_object() && entity.value("team", std::string()) == "enemy")
            {
                continue;
            }
            entities.push_back(entity);
        }
        return re1999::Json{
            {"protocol", 1},
            {"type", "stats_snapshot"},
            {"matchId", localMatchId_},
            {"revision", RevisionOf(localState_)},
            {"statistics", std::move(statistics)},
            {"entities", std::move(entities)},
        };
    }

    std::unique_ptr<re1999::battle::local::Rules>
    CreateLocalRules(const re1999::battle::local::WorldBuildResult& built)
    {
        return re1999::battle::local::CreateStage10805(built, engine_.Content());
    }

    bool RevisionMatchesCurrent(const re1999::Json& message) const
    {
        if (!message.contains("revision") || !message.at("revision").is_number_integer())
        {
            return false;
        }
        const auto& value = message.at("revision");
        std::uint64_t revision = 0;
        if (value.is_number_unsigned())
        {
            revision = value.get<std::uint64_t>();
        }
        else
        {
            const long long signedRevision = value.get<long long>();
            if (signedRevision < 0)
            {
                return false;
            }
            revision = static_cast<std::uint64_t>(signedRevision);
        }
        return revision == RevisionOf(localState_);
    }

    void HandleLocalStart(const re1999::Json& message)
    {
        re1999::Json reply;
        if (!message.contains("stageId") || !message.at("stageId").is_string() ||
            !message.contains("party") || !message.at("party").is_array())
        {
            reply = MakeLocalResult(false, "INVALID_REQUEST", nullptr, re1999::Json::array(),
                                    "local_start requires stageId and party[]");
            SendJson(reply);
            return;
        }
        const std::string stageId = message.at("stageId").get<std::string>();
        std::vector<std::string> party;
        for (const auto& item : message.at("party"))
        {
            if (!item.is_string())
            {
                reply = MakeLocalResult(false, "INVALID_REQUEST", nullptr, re1999::Json::array(),
                                        "local_start party entries must be character ids");
                SendJson(reply);
                return;
            }
            party.push_back(item.get<std::string>());
        }

        {
            std::lock_guard<std::mutex> lock(localMutex_);
            if (fixtureMode_)
            {
                // Reload the explicitly configured fixture so a new match starts
                // from its first paired response and never borrows old queues.
                LoadFixtureFile(fixturePath_);
                if (!fixtureMode_)
                {
                    reply = MakeLocalResult(false, "FIXTURE_LOAD_FAILED", nullptr, re1999::Json::array(),
                                            fixtureError_);
                }
                else
                {
                    if (statsWindow_ != nullptr)
                    {
                        statsWindow_->Close();
                    }
                    localMatch_.reset();
                    localRules_.reset();
                    localEntityInfo_.clear();
                    localState_ = re1999::Json::object();
                    hasLocalState_ = false;
                    localMatchId_.clear();
                    reply = fixtureInitialResponse_;
                    reply["fixtureMode"] = true;
                    if (reply.contains("state") && reply.at("state").is_object())
                    {
                        UpdateLocalState(reply.at("state"), false);
                        if (hasLocalState_)
                        {
                            reply["state"] = localState_;
                        }
                    }
                }
            }
            else
            {
                auto built = re1999::battle::local::BuildWorldFromContent(engine_.Content(), stageId, party,
                    message.value("portrays",re1999::Json::object()));
                if (!built.ok)
                {
                    reply = MakeLocalResult(false, built.code.empty() ? "WORLD_BUILD_FAILED" : built.code, nullptr,
                                            re1999::Json::array(), built.message);
                }
                else
                {
                    const auto loadout=message.value("psychubes",re1999::Json::object());
                    for (const auto& unit:built.world.battle.entities) {
                        if (unit.team!="ally" || !loadout.contains(unit.characterId)) continue;
                        const auto item=loadout.at(unit.characterId).get<std::string>();
                        if (!psychubes_.contains(item)) throw std::runtime_error("UNKNOWN_PSYCHUBE");
                        built.world.mechanics["psychubes"][unit.entityId]=item;
                        built.world.mechanics["psychubeBase"][unit.entityId]=psychubes_.at(item).at("base");
                    }
                    auto rules = CreateLocalRules(built);
                    if (rules == nullptr)
                    {
                        reply = MakeLocalResult(false, "LOCAL_RULES_UNAVAILABLE", nullptr,
                                                re1999::Json::array(),
                                                "production local Rules factory is not available");
                    }
                    else
                    {
                        std::random_device randomDevice;
                        const std::uint32_t seed = randomDevice();
                        const std::uint64_t nonce =
                            (static_cast<std::uint64_t>(
                                 std::chrono::steady_clock::now().time_since_epoch().count())
                             << 16) ^
                            static_cast<std::uint64_t>(seed);
                        std::ostringstream matchIdBuilder;
                        matchIdBuilder << "local-" << std::hex << nonce;
                        const std::string matchId = matchIdBuilder.str();
                        if (!extensions_.disabled.empty()) built.world.mechanics["disabledModules"]=extensions_.disabled;
                        auto candidate = std::make_unique<re1999::battle::local::LocalMatch>(
                            matchId, built.world, seed, extensions_.statistics);
                        const re1999::Json stateRequest = {
                            {"protocol", 1}, {"type", "local_state"}, {"matchId", matchId}};
                        re1999::Json stateReply = candidate->Handle(*rules, stateRequest);
                        if (!stateReply.contains("ok") || !stateReply.at("ok").is_boolean() ||
                            !stateReply.at("ok").get<bool>() || !stateReply.contains("state") ||
                            !stateReply.at("state").is_object())
                        {
                            reply = MakeLocalResult(false, "LOCAL_START_FAILED", nullptr,
                                                    re1999::Json::array(),
                                                    stateReply.value("error", std::string("state query failed")));
                        }
                        else
                        {
                            if (statsWindow_ != nullptr)
                            {
                                statsWindow_->Close();
                            }
                            localMatch_ = std::move(candidate);
                            localRules_ = std::move(rules);
                            localEntityInfo_.clear();
                            localState_ = re1999::Json::object();
                            hasLocalState_ = false;
                            localMatchId_.clear();
                            UpdateLocalState(stateReply.at("state"), false);
                            reply = std::move(stateReply);
                            if (hasLocalState_)
                            {
                                reply["state"] = localState_;
                            }
                            reply["seed"] = seed;
                        }
                    }
                }
            }
        }
        SendJson(reply);
    }

    void HandleLocalRequest(const std::string& type, const re1999::Json& message)
    {
        re1999::Json reply;
        {
            std::lock_guard<std::mutex> lock(localMutex_);
            if (fixtureMode_)
            {
                const bool hasMatchId = message.contains("matchId") && message.at("matchId").is_string();
                const std::string matchId = hasMatchId ? message.at("matchId").get<std::string>() : std::string();
                if (!hasMatchId || localMatchId_.empty() || matchId != localMatchId_)
                {
                    reply = MakeLocalResult(false, "MATCH_MISMATCH", nullptr, re1999::Json::array());
                }
                else if (type == "local_state")
                {
                    if (!hasLocalState_)
                    {
                        reply = MakeLocalResult(false, "NO_LOCAL_MATCH", nullptr, re1999::Json::array());
                    }
                    else
                    {
                        reply = MakeLocalResult(true, "", localState_, re1999::Json::array());
                        reply["fixtureMode"] = true;
                    }
                }
                else if (!RevisionMatchesCurrent(message))
                {
                    reply = MakeLocalResult(false, "STALE_REVISION", localState_, re1999::Json::array());
                    reply["fixtureMode"] = true;
                }
                else
                {
                    const std::string key = message.dump();
                    bool found = false;
                    re1999::Json fixtureReply;
                    if (type == "local_preview")
                    {
                        const auto reusable = fixtureReusable_.find(key);
                        if (reusable != fixtureReusable_.end())
                        {
                            fixtureReply = reusable->second;
                            found = true;
                        }
                    }
                    else if (type == "local_submit" || type == "local_step")
                    {
                        const auto queued = fixtureQueues_.find(key);
                        if (queued != fixtureQueues_.end() && !queued->second.empty())
                        {
                            fixtureReply = queued->second.front();
                            queued->second.pop_front();
                            if (queued->second.empty())
                            {
                                fixtureQueues_.erase(queued);
                            }
                            found = true;
                        }
                    }
                    if (!found)
                    {
                        reply = MakeLocalResult(false, "FIXTURE_REQUEST_UNKNOWN", localState_,
                                                re1999::Json::array(),
                                                "request has no paired response in the loaded fixture");
                    }
                    else
                    {
                        reply = std::move(fixtureReply);
                        reply["fixtureMode"] = true;
                        const bool ok = reply.contains("ok") && reply.at("ok").is_boolean() &&
                                        reply.at("ok").get<bool>();
                        const auto stateIt = reply.find("state");
                        if (ok && stateIt != reply.end() && stateIt->is_object())
                        {
                            const bool pushStatistics = type == "local_submit" || type == "local_step";
                            UpdateLocalState(*stateIt, pushStatistics);
                            if (hasLocalState_)
                            {
                                reply["state"] = localState_;
                            }
                        }
                    }
                }
            }
            else if (localMatch_ == nullptr || localRules_ == nullptr)
            {
                reply = MakeLocalResult(false, "NO_LOCAL_MATCH", nullptr, re1999::Json::array(),
                                        "no active local match; send local_start first");
            }
            else
            {
                reply = localMatch_->Handle(*localRules_, message);
                const bool ok = reply.contains("ok") && reply.at("ok").is_boolean() &&
                                reply.at("ok").get<bool>();
                const auto stateIt = reply.find("state");
                if (ok && stateIt != reply.end() && stateIt->is_object())
                {
                    const bool pushStatistics = type == "local_submit" || type == "local_step";
                    UpdateLocalState(*stateIt, pushStatistics);
                    if (hasLocalState_)
                    {
                        reply["state"] = localState_;
                    }
                }
            }
        }
        SendJson(reply);
    }

    void HandleStatsOpen(const re1999::Json& message)
    {
        std::string errorCode;
        std::string errorMessage;
        if (!message.contains("matchId") || !message.at("matchId").is_string())
        {
            SendError("INVALID_REQUEST", "stats_open requires string matchId");
            return;
        }
        const std::string matchId = message.at("matchId").get<std::string>();
        {
            std::lock_guard<std::mutex> lock(localMutex_);
            if (!hasLocalState_ || localMatchId_.empty())
            {
                errorCode = "STATS_NO_MATCH";
                errorMessage = "no active local match";
            }
            else if (matchId != localMatchId_)
            {
                errorCode = "STATS_MATCH_MISMATCH";
                errorMessage = "statistics request belongs to another match";
            }
            else
            {
                if (statsWindow_ == nullptr)
                {
                    statsWindow_ = std::make_shared<StatsWindow>(hwnd_, instance_, appRoot_, environment_);
                }
                if (!statsWindow_->EnsureOpen(localMatchId_, BuildStatsSnapshot(),background_ && GetForegroundWindow()!=hwnd_))
                {
                    errorCode = "STATS_WINDOW_FAILED";
                    errorMessage = "could not create statistics WebView2 window";
                }
            }
        }
        if (!errorCode.empty())
        {
            SendError(errorCode, errorMessage);
        }
    }

    void HandleStatsClose(const re1999::Json& message)
    {
        if (!message.contains("matchId") || !message.at("matchId").is_string())
        {
            SendError("INVALID_REQUEST", "stats_close requires string matchId");
            return;
        }
        const std::string matchId = message.at("matchId").get<std::string>();
        bool mismatch = false;
        {
            std::lock_guard<std::mutex> lock(localMutex_);
            if (!hasLocalState_ || matchId != localMatchId_)
            {
                mismatch = true;
            }
            else if (statsWindow_ != nullptr && statsWindow_->IsOpen())
            {
                statsWindow_->Close();
            }
        }
        if (mismatch)
        {
            SendError("STATS_MATCH_MISMATCH", "statistics close belongs to another match");
        }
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
                return re1999::Json{{"ok", false}, {"error", "no replay session; run ui init-replay first"}};
            }
            preview = replaySetupJson_;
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
                return re1999::Json{{"ok", false}, {"error", "no replay session; run ui init-replay first"}};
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

    Startup startup_;
    void Progress(int value,const wchar_t* step)
    {
        if (!startup_.visible) return;
        startup_.Set(value,step);
        InvalidateRect(hwnd_,nullptr,FALSE);
        UpdateWindow(hwnd_);
    }
    void Reveal()
    {
        if (!startup_.visible) return;
        KillTimer(hwnd_,901);
        startup_.visible=false;
        if (controller_) controller_->put_IsVisible(TRUE);
    }
    void ShowFatal(const wchar_t* operation, HRESULT result)
    {
        Reveal();
        wchar_t message[512]{};
        swprintf_s(message, L"%s failed (HRESULT 0x%08X).\n\nInstall or repair the Microsoft Edge WebView2 Runtime and retry.",
                   operation, static_cast<unsigned int>(result));
        StartupError(hwnd_, message, L"Reverse1999Local — WebView2", MB_ICONERROR);
    }

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    std::filesystem::path appRoot_;
    re1999::Engine engine_;
    re1999::battle::CardRuleTable cardRules_;
    std::mutex battleMutex_;
    re1999::Json replaySetupJson_ = re1999::Json::object();
    re1999::battle::BattleRuntime battleRuntime_;
    bool hasBattleRuntime_ = false;
    std::uint64_t battleRevision_ = 0;
    re1999::battle::PendingRound pending_;
    std::mutex localMutex_;
    std::unique_ptr<re1999::battle::local::LocalMatch> localMatch_;
    std::unique_ptr<re1999::battle::local::Rules> localRules_;
    std::string localMatchId_;
    re1999::Json localState_ = re1999::Json::object();
    bool hasLocalState_ = false;
    std::map<std::string, re1999::Json> localEntityInfo_;
    re1999::battle::local::Extensions extensions_;
    bool fixtureMode_ = false;
    std::string fixturePath_;
    std::string fixtureError_;
    re1999::Json fixtureInitialResponse_;
    std::map<std::string, re1999::Json> fixtureReusable_;
    std::map<std::string, std::deque<re1999::Json>> fixtureQueues_;
    std::shared_ptr<StatsWindow> statsWindow_;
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
