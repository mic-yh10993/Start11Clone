#include <windows.h>
#include <commctrl.h>
#include "core/Settings.h"
#include "core/IPC.h"
#include "core/Util.h"
#include "resource.h"
#include "taskbar/TaskbarHost.h"

// 全局单例
static util::SingleInstance g_single(L"Global\\Start11Clone_MainInstance");
static settings::SettingsManager g_settings;
static ipc::IpcServer g_ipc;
static std::unique_ptr<taskbar::TaskbarHost> g_taskbar;
static HWND g_msgWnd = nullptr;  // 隐藏消息窗口，用于接收热键、Shell Hook
static UINT g_hotkeyId = 0;
static UINT g_shellHookMsg = 0;

// 系统热键 ID (不注册，直接转发给 explorer)
static constexpr UINT HOTKEY_TASKVIEW = 100;  // Win+Tab
static constexpr UINT HOTKEY_NOTIFICATION = 101; // Win+N
static constexpr UINT HOTKEY_WIDGETS = 102; // Win+W
static constexpr UINT HOTKEY_SHOWDESKTOP = 103; // Win+D

// 热键/Shell Hook 消息窗口过程
LRESULT CALLBACK MsgWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g_shellHookMsg) {
        // Shell Hook 事件
        switch (wp) {
        case HSHELL_WINDOWCREATED:
            if (g_taskbar) g_taskbar->OnWindowCreated((HWND)lp);
            break;
        case HSHELL_WINDOWDESTROYED:
            if (g_taskbar) g_taskbar->OnWindowDestroyed((HWND)lp);
            break;
        case HSHELL_WINDOWACTIVATED:
        case HSHELL_RUDEAPPACTIVATED:
            if (g_taskbar) g_taskbar->OnWindowActivated((HWND)lp);
            break;
        case HSHELL_TASKMAN:
            // 任务管理器
            break;
        }
        return 0;
    }
    
    switch (msg) {
    case WM_HOTKEY:
        // 我们自己的开始菜单热键
        if (wp == g_hotkeyId && g_taskbar) {
            POINT pt; GetCursorPos(&pt);
            HMONITOR monitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
            g_taskbar->ToggleStartMenu(monitor);
        }
        // 系统热键转发：Win+Tab (任务视图/虚拟桌面)
        else if (wp == HOTKEY_TASKVIEW) {
            PostMessageW(HWND_BROADCAST, WM_HOTKEY, HOTKEY_TASKVIEW, MAKELPARAM(MOD_WIN, VK_TAB));
        }
        // 系统热键转发：Win+N (通知中心)
        else if (wp == HOTKEY_NOTIFICATION) {
            PostMessageW(HWND_BROADCAST, WM_HOTKEY, HOTKEY_NOTIFICATION, MAKELPARAM(MOD_WIN, 0x4E)); // N
        }
        // 系统热键转发：Win+W (小组件)
        else if (wp == HOTKEY_WIDGETS) {
            PostMessageW(HWND_BROADCAST, WM_HOTKEY, HOTKEY_WIDGETS, MAKELPARAM(MOD_WIN, 0x57)); // W
        }
        // 系统热键转发：Win+D (显示桌面)
        else if (wp == HOTKEY_SHOWDESKTOP) {
            PostMessageW(HWND_BROADCAST, WM_HOTKEY, HOTKEY_SHOWDESKTOP, MAKELPARAM(MOD_WIN, 0x44)); // D
        }
        return 0;
    case WM_SETTINGCHANGE:
        // 热键变更时重新注册
        if (g_msgWnd) {
            UnregisterHotKey(g_msgWnd, g_hotkeyId);
            auto s = g_settings.Get();
            if (s.hotkeyVk != 0) {
                g_hotkeyId = RegisterHotKey(g_msgWnd, 1, s.hotkeyMod, s.hotkeyVk);
            }
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// IPC 处理
void HandleIpc(ipc::Cmd cmd, const void* data, uint32_t size, HANDLE hClient) {
    switch (cmd) {
    case ipc::Cmd::GetSettings: {
        auto s = g_settings.Get();
        g_ipc.SendResponse(hClient, ipc::Cmd::GetSettings, &s, sizeof(s));
        break;
    }
    case ipc::Cmd::SetSettings:
        if (size == sizeof(settings::Settings))
            g_settings.Set(*static_cast<const settings::Settings*>(data));
        break;
    case ipc::Cmd::ToggleStartMenu:
        if (g_taskbar) {
            POINT pt; GetCursorPos(&pt);
            HMONITOR monitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
            g_taskbar->ToggleStartMenu(monitor);
        }
        break;
    case ipc::Cmd::ReloadConfig:
        g_settings.Update([](auto&){});
        break;
    case ipc::Cmd::Exit:
        PostQuitMessage(0);
        break;
    }
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {
    if (g_single.AlreadyRunning()) {
        return 0;
    }

    // 初始化 COM
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(hr)) return 1;

    // 公共控件 6.0
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_STANDARD_CLASSES | ICC_LINK_CLASS | ICC_PROGRESS_CLASS | ICC_BAR_CLASSES };
    InitCommonControlsEx(&icc);

    // 创建隐藏消息窗口（用于热键、设置变更通知、Shell Hook）
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.lpfnWndProc = MsgWndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"Start11Clone_MsgWnd";
    RegisterClassExW(&wc);
    g_msgWnd = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, hInst, nullptr);

    // 注册全局热键
    auto s = g_settings.Get();
    if (s.hotkeyVk != 0) {
        g_hotkeyId = RegisterHotKey(g_msgWnd, 1, s.hotkeyMod, s.hotkeyVk);
    }

    // 注册系统热键转发 (Win+Tab, Win+N, Win+W, Win+D)
    // 这些热键由系统 explorer 处理，我们只需注册并转发
    RegisterHotKey(g_msgWnd, HOTKEY_TASKVIEW, MOD_WIN, VK_TAB);      // Win+Tab -> 任务视图
    RegisterHotKey(g_msgWnd, HOTKEY_NOTIFICATION, MOD_WIN, 0x4E);     // Win+N -> 通知中心
    RegisterHotKey(g_msgWnd, HOTKEY_WIDGETS, MOD_WIN, 0x57);          // Win+W -> 小组件
    RegisterHotKey(g_msgWnd, HOTKEY_SHOWDESKTOP, MOD_WIN, 0x44);      // Win+D -> 显示桌面

    // 注册 Shell Hook 监听窗口创建/销毁/激活
    g_shellHookMsg = RegisterWindowMessageW(L"SHELLHOOK");
    RegisterShellHookWindow(g_msgWnd);

    // IPC 服务端
    g_ipc.Start(HandleIpc);

    // 任务栏宿主
    g_taskbar = std::make_unique<taskbar::TaskbarHost>(&g_settings);

    // 消息循环
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    DeregisterShellHookWindow(g_msgWnd);
    if (g_hotkeyId) UnregisterHotKey(g_msgWnd, g_hotkeyId);
    UnregisterHotKey(g_msgWnd, HOTKEY_TASKVIEW);
    UnregisterHotKey(g_msgWnd, HOTKEY_NOTIFICATION);
    UnregisterHotKey(g_msgWnd, HOTKEY_WIDGETS);
    UnregisterHotKey(g_msgWnd, HOTKEY_SHOWDESKTOP);
    g_taskbar.reset();
    g_ipc.Stop();
    CoUninitialize();
    return static_cast<int>(msg.wParam);
}