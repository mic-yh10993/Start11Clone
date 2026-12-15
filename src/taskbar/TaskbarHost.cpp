#include "TaskbarHost.h"
#include "core/Util.h"
#include "resource.h"
#include <shellapi.h>

using namespace taskbar;

TaskbarWindow::TaskbarWindow(HMONITOR monitor, settings::SettingsManager* settings)
    : m_monitor(monitor), m_settings(settings) {
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfo(monitor, &mi);
    m_rcMonitor = mi.rcWork;

    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"Start11Clone_Taskbar";
    wc.hIcon = LoadIcon(wc.hInstance, MAKEINTRESOURCE(IDI_MAIN));
    RegisterClassExW(&wc);

    m_hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
        wc.lpszClassName, L"", WS_POPUP | WS_VISIBLE,
        m_rcMonitor.left, m_rcMonitor.bottom - 48,
        m_rcMonitor.right - m_rcMonitor.left, 48,
        nullptr, nullptr, wc.hInstance, this);
    SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

    RegisterAppBar(true);
    SetPos();

    // 创建开始菜单
    m_startMenu = std::make_unique<startmenu::StartMenuWindow>(monitor, settings);
    m_startMenu->SetOnClose([this]() {
        // 开始菜单关闭时的回调
    });

    // 创建任务栏按钮区域
    m_buttons = std::make_unique<TaskbarButtons>(m_hwnd, settings);

    // 创建系统托盘/时钟区域
    m_tray = std::make_unique<TrayToolbar>(m_hwnd, settings);
}
TaskbarWindow::~TaskbarWindow() {
    m_tray.reset();
    m_buttons.reset();
    m_startMenu.reset();
    RegisterAppBar(false);
    if (m_hwnd) DestroyWindow(m_hwnd);
}
void TaskbarWindow::RegisterAppBar(bool reg) {
    m_abd.cbSize = sizeof(m_abd);
    m_abd.hWnd = m_hwnd;
    m_abd.uCallbackMessage = RegisterWindowMessageW(L"Start11Clone_AppBarMsg");
    m_abd.uEdge = m_edge;
    m_abd.rc = m_rcMonitor;
    SHAppBarMessage(reg ? ABM_NEW : ABM_REMOVE, &m_abd);
}
void TaskbarWindow::SetPos() {
    m_abd.cbSize = sizeof(m_abd);
    m_abd.hWnd = m_hwnd;
    m_abd.uEdge = m_edge;
    m_abd.rc = m_rcMonitor;
    m_abd.rc.top = m_abd.rc.bottom - 48;
    SHAppBarMessage(ABM_SETPOS, &m_abd);
    MoveWindow(m_hwnd, m_abd.rc.left, m_abd.rc.top,
               m_abd.rc.right - m_abd.rc.left, m_abd.rc.bottom - m_abd.rc.top, TRUE);
    Layout();
}
void TaskbarWindow::Layout() {
    if (!m_hwnd) return;
    RECT rc;
    GetClientRect(m_hwnd, &rc);
    
    // 布局：开始按钮(左) + 任务按钮(中) + 托盘/时钟(右)
    int startBtnW = 50;
    int trayW = m_tray ? m_tray->GetTrayWidth() : 200;
    int trayAreaW = trayW + 32 + 120; // 托盘工具栏 + 溢出按钮 + 时钟
    int btnW = rc.right - startBtnW - trayAreaW;
    
    if (m_buttons) {
        HWND tb = m_buttons->GetToolbar();
        if (tb && btnW > 0) {
            MoveWindow(tb, startBtnW, 0, btnW, rc.bottom, TRUE);
        }
    }
    
    if (m_tray) {
        m_tray->Layout(startBtnW + btnW, 0, trayAreaW, rc.bottom);
    }
}
LRESULT CALLBACK TaskbarWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    auto* self = reinterpret_cast<TaskbarWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        HBRUSH brush = CreateSolidBrush(RGB(20,20,20));
        FillRect(hdc, &rc, brush);
        DeleteObject(brush);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SETTINGCHANGE:
        if (self->m_settings) self->UpdateSettings();
        break;
    case WM_DISPLAYCHANGE:
        PostMessageW(hwnd, WM_USER + 1, 0, 0);
        break;
    case WM_USER + 1:
        if (self->m_settings) self->m_settings->Update([](auto&){});
        break;
    case WM_USER + 10:  // 窗口创建延迟处理
        if (self->m_buttons) self->m_buttons->OnWindowCreated((HWND)wp);
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
void TaskbarWindow::UpdateSettings() { 
    SetPos(); 
    if (m_startMenu) m_startMenu->UpdateSettings();
    if (m_buttons) m_buttons->OnSettingsChanged();
    if (m_tray) m_tray->OnSettingsChanged();
}
void TaskbarWindow::ToggleStartMenu() {
    if (m_startMenu) {
        if (m_startMenu->IsVisible()) {
            m_startMenu->Hide();
        } else {
            m_startMenu->Show();
        }
    }
}

TaskbarHost::TaskbarHost(settings::SettingsManager* settings) : m_settings(settings) {
    m_settingsSub = m_settings->Subscribe([this](const auto& s) { OnSettingsChanged(s); });
    CreateAllBars();
}
TaskbarHost::~TaskbarHost() {
    m_settings->Unsubscribe(m_settingsSub);
    DestroyAllBars();
}
void TaskbarHost::CreateAllBars() {
    DestroyAllBars();
    auto monitors = util::EnumMonitors();
    const auto& s = m_settings->Get();
    
    if (!s.replaceTaskbar) return;
    
    if (s.multiMonitorMode == 0) {
        // 仅主屏幕
        if (!monitors.empty()) {
            m_bars.emplace_back(std::make_unique<TaskbarWindow>(monitors[0].h, m_settings));
        }
    } else if (s.multiMonitorMode == 1) {
        // 所有屏幕显示相同任务栏
        for (auto& mon : monitors) {
            m_bars.emplace_back(std::make_unique<TaskbarWindow>(mon.h, m_settings));
        }
    } else if (s.multiMonitorMode == 2) {
        // 每屏独立任务栏（只显示该屏的窗口）
        for (auto& mon : monitors) {
            m_bars.emplace_back(std::make_unique<TaskbarWindow>(mon.h, m_settings));
        }
    }
}
void TaskbarHost::DestroyAllBars() { m_bars.clear(); }
void TaskbarHost::OnSettingsChanged(const settings::Settings&) {
    CreateAllBars();
}
void TaskbarHost::OnDisplayChange() { CreateAllBars(); }
void TaskbarHost::ToggleStartMenu(HMONITOR monitor) {
    for (auto& bar : m_bars) {
        if (bar->Monitor() == monitor) {
            bar->ToggleStartMenu();
            break;
        }
    }
}
void TaskbarHost::OnWindowCreated(HWND hwnd) {
    for (auto& bar : m_bars) {
        if (bar->GetButtons()) bar->GetButtons()->OnWindowCreated(hwnd);
    }
}
void TaskbarHost::OnWindowDestroyed(HWND hwnd) {
    for (auto& bar : m_bars) {
        if (bar->GetButtons()) bar->GetButtons()->OnWindowDestroyed(hwnd);
    }
}
void TaskbarHost::OnWindowActivated(HWND hwnd) {
    for (auto& bar : m_bars) {
        if (bar->GetButtons()) bar->GetButtons()->OnWindowActivated(hwnd);
    }
}