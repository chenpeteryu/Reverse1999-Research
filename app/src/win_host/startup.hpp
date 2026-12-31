#pragma once

class Startup
{
    std::mutex mutex_;
    int percent_=1;
    std::wstring step_=L"正在读取扩展配置";
    HANDLE lock_=nullptr;
public:
    bool visible=true;
    ~Startup() { if (lock_) CloseHandle(lock_); }

    bool Acquire(const std::filesystem::path& root,bool background)
    {
        const auto profile=GetEnvironmentString(L"RE1999_WEBVIEW_USER_DATA");
        const auto key=root.wstring()+L"|"+profile;
        const auto name=L"Local\\Reverse1999-"+std::to_wstring(std::hash<std::wstring>{}(key));
        lock_=CreateMutexW(nullptr,FALSE,name.c_str());
        if (!lock_ || GetLastError()!=ERROR_ALREADY_EXISTS) return true;
        if (background) return false;
        HWND previous=nullptr;
        for (int i=0;i<20 && !previous;++i)
        {
            HWND candidate=nullptr;
            while ((candidate=FindWindowExW(nullptr,candidate,kWindowClass,nullptr))!=nullptr)
                if (GetPropW(candidate,name.c_str())) { previous=candidate; break; }
            if (!previous) Sleep(25);
        }
        if (previous)
        {
            if (IsIconic(previous)) ShowWindowAsync(previous,SW_RESTORE);
            SetForegroundWindow(previous);
            FlashWindow(previous,TRUE);
        }
        return false;
    }
    void Bind(HWND hwnd,const std::filesystem::path& root)
    {
        const auto key=root.wstring()+L"|"+GetEnvironmentString(L"RE1999_WEBVIEW_USER_DATA");
        const auto name=L"Local\\Reverse1999-"+std::to_wstring(std::hash<std::wstring>{}(key));
        SetPropW(hwnd,name.c_str(),reinterpret_cast<HANDLE>(1));
    }
    void Set(int percent,std::wstring step)
    {
        std::lock_guard guard(mutex_);
        percent_=percent;
        step_=std::move(step);
    }
    void Paint(HWND window)
    {
        PAINTSTRUCT ps{};
        HDC dc=BeginPaint(window,&ps);
        RECT r{};
        GetClientRect(window,&r);
        if (!r.right || !r.bottom) { EndPaint(window,&ps); return; }
        int percent;
        std::wstring step;
        {
            std::lock_guard guard(mutex_);
            percent=percent_;
            step=step_;
        }
        HDC mem=CreateCompatibleDC(dc);
        auto bitmap=CreateCompatibleBitmap(dc,r.right,r.bottom);
        auto old=SelectObject(mem,bitmap);
        auto rect=[&](int x,int y,int width,int height,COLORREF color) {
            RECT area{x,y,x+width,y+height};
            auto brush=CreateSolidBrush(color);
            FillRect(mem,&area,brush);
            DeleteObject(brush);
        };
        const double scale=GetDpiForWindow(window)/96.0;
        auto px=[&](int value){return static_cast<int>(value*scale);};
        const int width=(std::min)(px(580),static_cast<int>(r.right)*4/5);
        const int x=(r.right-width)/2, y=r.bottom/2;
        auto label=[&](int dy,int size,const std::wstring& text,COLORREF color,UINT align) {
            RECT box{x,y+px(dy),x+width,y+px(dy+size+10)};
            auto font=CreateFontW(-px(size),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,
                CLEARTYPE_QUALITY,0,L"Microsoft YaHei UI");
            auto previous=SelectObject(mem,font);
            SetBkMode(mem,TRANSPARENT);
            SetTextColor(mem,color);
            DrawTextW(mem,text.c_str(),-1,&box,align|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
            SelectObject(mem,previous);
            DeleteObject(font);
        };
        const auto gold=RGB(222,193,143);
        rect(0,0,r.right,r.bottom,RGB(12,26,29));
        label(-108,14,L"R E V E R S E   /   1 9 9 9",gold,DT_LEFT);
        label(-73,30,L"正在启动本地模拟器",RGB(241,238,227),DT_LEFT);
        label(-73,30,std::to_wstring(percent)+L"%",gold,DT_RIGHT);
        rect(x,y,width,px(4),RGB(48,68,70));
        rect(x,y,width*percent/100,px(4),gold);
        label(24,17,step,RGB(224,231,226),DT_LEFT);
        label(67,14,L"程序已启动，请勿重复打开。",RGB(160,182,181),DT_LEFT);
        BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);
        SelectObject(mem,old);
        DeleteObject(bitmap);
        DeleteDC(mem);
        EndPaint(window,&ps);
    }
};
