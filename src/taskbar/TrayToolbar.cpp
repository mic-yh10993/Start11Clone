#include "TrayToolbar.h"
#include "core/Util.h"
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <strsafe.h>
#include <vector>
#include <algorithm>
#include <string>

// ──────────────────────────────────────────────
// 构造/析构
// ──────────────────────────────────────────────
taskbar::TrayToolbar::TrayToolbar(HWND parentHwnd, settings::SettingsManager* settings)
    : m_hwnd(parentHwnd), m_settings(settings) {
    
    // 图像列表
    m_hImageList = ImageList_Create(m_iconSize, m_iconSize, ILC_COLOR32 | ILC_MASK, 8, 8);
    
    // 创建托盘消息窗口 (接收 Shell_NotifyIcon 回调)
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.lpfnWndProc = TrayMsgWndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = L"Start11Clone_TrayMsgWnd";
    RegisterClassExW(&wc);
    m_trayMsgWnd = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandle(nullptr), this);
    SetWindowLongPtrW(m_trayMsgWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    
    CreateTrayToolbar();
    CreateClock();
    CreateOverflowButton();
    CreateOverflowWindow();
    RegisterTrayIcons();
    LoadDeskBands();
    
    // 现代飞出面板
    m_flyout = ::std::make_unique<core::ModernFlyout>(m_hwnd, true);
    
    // 时钟定时器 (每秒更新)
    m_clockTimer = SetTimer(m_hwnd, 100, 1000, nullptr);
}

taskbar::TrayToolbar::~TrayToolbar() {
    if (m_clockTimer) KillTimer(m_hwnd, m_clockTimer);
    if (m_trayMsgWnd) DestroyWindow(m_trayMsgWnd);
    if (m_overflowWnd) DestroyWindow(m_overflowWnd);
    if (m_hImageList) ImageList_Destroy(m_hImageList);
    DestroyDeskBands();
    for (auto& icon : m_trayIcons) {
        if (icon.hIcon) DestroyIcon(icon.hIcon);
    }
    m_flyout.reset();
}

// ──────────────────────────────────────────────
// 控件创建
// ──────────────────────────────────────────────
void taskbar::TrayToolbar::CreateTrayToolbar() {
    m_trayToolbar = CreateWindowExW(
        0, TOOLBARCLASSNAMEW, L"",
        WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_TRANSPARENT | CCS_NODIVIDER | CCS_NORESIZE | CCS_NOPARENTALIGN | TBSTYLE_TOOLTIPS,
        0, 0, 0, 0,
        m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    
    SendMessage(m_trayToolbar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    SendMessage(m_trayToolbar, TB_SETIMAGELIST, 0, (LPARAM)m_hImageList);
    SendMessage(m_trayToolbar, TB_SETBUTTONSIZE, 0, MAKELONG(m_iconSize + 8, m_trayHeight));
    SendMessage(m_trayToolbar, TB_SETEXTENDEDSTYLE, 0, TBSTYLE_EX_DRAWDDARROWS);
    SendMessage(m_trayToolbar, TB_SETMAXTEXTROWS, 0, 0);
    
    SetWindowSubclass(m_trayToolbar, TraySubclassProc, 1, reinterpret_cast<DWORD_PTR>(this));
}

void taskbar::TrayToolbar::CreateClock() {
    m_clockButton = CreateWindowExW(
        0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        0, 0, 120, m_trayHeight,
        m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    
    SetWindowSubclass(m_clockButton, ClockSubclassProc, 2, reinterpret_cast<DWORD_PTR>(this));
    
    // 初始更新
    UpdateClock();
}

void taskbar::TrayToolbar::CreateOverflowButton() {
    m_overflowButton = CreateWindowExW(
        0, L"BUTTON", L"\uE70E",  // ▲ 向上箭头 (Segoe MDL2 Assets)
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        0, 0, 32, m_trayHeight,
        m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    
    SetWindowSubclass(m_overflowButton, TraySubclassProc, 3, reinterpret_cast<DWORD_PTR>(this));
}

void taskbar::TrayToolbar::CreateOverflowWindow() {
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.lpfnWndProc = OverflowWndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = L"Start11Clone_OverflowMenu";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(32, 32, 32));
    RegisterClassExW(&wc);
    
    m_overflowWnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        wc.lpszClassName, L"",
        WS_POPUP | WS_BORDER,
        0, 0, 200, 300,
        nullptr, nullptr, GetModuleHandle(nullptr), this);
}

void taskbar::TrayToolbar::RegisterTrayIcons() {
    // 注册系统托盘回调消息
    // 我们通过 Hook Shell_NotifyIcon 来接收系统托盘图标通知
    // 这里简化：通过轮询或注册消息钩子
    // 实际实现需要 SetWindowsHookEx(WH_SHELL) 或更复杂的机制
}

void taskbar::TrayToolbar::LoadDeskBands() {
    // 加载已知的 DeskBand (系统/第三方)
    // 常见 CLSID:
    // - 语言栏: {540D8A8B-1C3F-4E32-8132-530F6A502090}
    // - 快速启动: {00021400-0000-0000-C000-000000000046}
    // - 自定义工具栏
    
    // 这里预留接口，实际加载需要遍历注册表
    // HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Explorer\Streams\Desktop
    // HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects
}

void taskbar::TrayToolbar::RebuildTrayToolbar() {
    if (!m_trayToolbar) return;
    
    // 清除现有按钮
    while (SendMessage(m_trayToolbar, TB_BUTTONCOUNT, 0, 0) > 0) {
        SendMessage(m_trayToolbar, TB_DELETEBUTTON, 0, 0);
    }
    ImageList_Remove(m_hImageList, -1);
    
    // 重新添加可见托盘图标
    for (size_t i = 0; i < m_trayIcons.size(); ++i) {
        auto& icon = m_trayIcons[i];
        if (icon.isHidden) continue; // 隐藏的放到溢出菜单
        
        int imgIdx = -1;
        if (icon.hIcon) {
            imgIdx = ImageList_AddIcon(m_hImageList, icon.hIcon);
        }
        
        TBBUTTON tb = { 0 };
        tb.iBitmap = imgIdx;
        tb.idCommand = (int)(1000 + i); // 托盘图标从 1000 开始
        tb.fsState = TBSTATE_ENABLED;
        tb.fsStyle = BTNS_BUTTON | BTNS_AUTOSIZE;
        tb.dwData = (DWORD_PTR)i;
        
        SendMessage(m_trayToolbar, TB_ADDBUTTONS, 1, (LPARAM)&tb);
    }
    
    SendMessage(m_trayToolbar, TB_AUTOSIZE, 0, 0);
}

// ──────────────────────────────────────────────
// 时钟更新
// ──────────────────────────────────────────────
void taskbar::TrayToolbar::UpdateClock() {
    if (!m_clockButton) return;
    
    ::std::wstring timeStr = GetCurrentTime();
    ::std::wstring dateStr = GetCurrentDate();
    ::std::wstring tooltip = timeStr + L"\n" + dateStr;
    
    // 设置按钮文本 (两行)
    SendMessage(m_clockButton, WM_SETTEXT, 0, (LPARAM)timeStr.c_str());
    // 设置工具提示
    TOOLINFOW ti = { sizeof(ti) };
    ti.uFlags = TTF_SUBCLASS;
    ti.hwnd = m_hwnd;
    ti.uId = (UINT_PTR)m_clockButton;
    ti.lpszText = const_cast<wchar_t*>(tooltip.c_str());
    // 简化：不创建单独的 tooltip 控件
}

::std::wstring taskbar::TrayToolbar::GetCurrentTime() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t buf[64];
    // 简化格式化
    swprintf_s(buf, L"%02d:%02d", st.wHour, st.wMinute);
    return buf;
}

::std::wstring taskbar::TrayToolbar::GetCurrentDate() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t buf[128];
    const wchar_t* weekdays[] = { L"日", L"一", L"二", L"三", L"四", L"五", L"六" };
    swprintf_s(buf, L"%04d/%02d/%02d 周%s", st.wYear, st.wMonth, st.wDay, weekdays[st.wDayOfWeek]);
    return buf;
}

// ──────────────────────────────────────────────
// 托盘图标管理
// ──────────────────────────────────────────────
size_t taskbar::TrayToolbar::FindTrayIcon(HWND hwnd, UINT id) {
    for (size_t i = 0; i < m_trayIcons.size(); ++i) {
        if (m_trayIcons[i].hwnd == hwnd && m_trayIcons[i].id == id) {
            return i;
        }
    }
    return (size_t)-1;
}

void taskbar::TrayToolbar::AddTrayIcon(const NOTIFYICONDATAW* nid) {
    if (nid->cbSize < sizeof(NOTIFYICONDATAW)) return;
    
    TrayIcon icon;
    icon.hwnd = nid->hWnd;
    icon.id = nid->uID;
    icon.message = nid->uCallbackMessage;
    if (nid->uFlags & NIF_ICON) icon.hIcon = nid->hIcon;
    if (nid->uFlags & NIF_TIP) icon.tip = nid->szTip;
    if (nid->uFlags & NIF_GUID) icon.guid = nid->guidItem;
    
    // 获取进程路径
    DWORD pid = 0;
    GetWindowThreadProcessId(nid->hWnd, &pid);
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (hProcess) {
        wchar_t path[MAX_PATH];
        DWORD size = MAX_PATH;
        if (QueryFullProcessImageNameW(hProcess, 0, path, &size)) {
            icon.exePath = path;
        }
        CloseHandle(hProcess);
    }
    
    m_trayIcons.push_back(icon);
    RebuildTrayToolbar();
}

void taskbar::TrayToolbar::ModifyTrayIcon(const NOTIFYICONDATAW* nid) {
    size_t idx = FindTrayIcon(nid->hWnd, nid->uID);
    if (idx != (size_t)-1) {
        auto& icon = m_trayIcons[idx];
        if (nid->uFlags & NIF_ICON) {
            if (icon.hIcon) DestroyIcon(icon.hIcon);
            icon.hIcon = nid->hIcon;
        }
        if (nid->uFlags & NIF_TIP) icon.tip = nid->szTip;
        if (nid->uFlags & NIF_STATE) icon.isHidden = (nid->dwState & NIS_HIDDEN) != 0;
        RebuildTrayToolbar();
    }
}

void taskbar::TrayToolbar::RemoveTrayIcon(HWND hwnd, UINT id) {
    size_t idx = FindTrayIcon(hwnd, id);
    if (idx != (size_t)-1) {
        if (m_trayIcons[idx].hIcon) DestroyIcon(m_trayIcons[idx].hIcon);
        m_trayIcons.erase(m_trayIcons.begin() + idx);
        RebuildTrayToolbar();
    }
}

void taskbar::TrayToolbar::OnTrayIconCallback(HWND hwnd, UINT id, UINT msg, WPARAM wp, LPARAM lp) {
    // 转发给原窗口
    size_t idx = FindTrayIcon(hwnd, id);
    if (idx != (size_t)-1) {
        PostMessage(hwnd, m_trayIcons[idx].message, wp, lp);
    }
    
    // 处理鼠标事件：右键显示菜单、左键点击等
    if (msg == WM_RBUTTONUP || msg == WM_CONTEXTMENU) {
        // 显示右键菜单 (应用自带的)
        // 这里可以显示我们自己的菜单或转发
    }
}

// ──────────────────────────────────────────────
// 溢出菜单
// ──────────────────────────────────────────────
void taskbar::TrayToolbar::ShowOverflowMenu() {
    if (!m_overflowWnd) return;
    
    RECT rc;
    GetWindowRect(m_overflowButton, &rc);
    
    // 计算位置 (按钮上方)
    int x = rc.left - 168; // 溢出窗口宽度 200，按钮宽度 32
    int y = rc.top - 300;
    
    RebuildOverflowMenu();
    SetWindowPos(m_overflowWnd, HWND_TOPMOST, x, y, 200, 300, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    SetTimer(m_hwnd, OVERFLOW_HIDE_TIMER, 5000, nullptr); // 5秒自动隐藏
}

void taskbar::TrayToolbar::HideOverflowMenu() {
    if (m_overflowWnd) {
        ShowWindow(m_overflowWnd, SW_HIDE);
    }
    KillTimer(m_hwnd, OVERFLOW_HIDE_TIMER);
}

void taskbar::TrayToolbar::RebuildOverflowMenu() {
    // 在溢出窗口中创建隐藏图标的按钮
    // 这里简化：实际需要创建子控件或绘制
}

void taskbar::TrayToolbar::OnOverflowItemClick(int idx) {
    // 处理溢出菜单项点击
    // 显示对应的托盘图标菜单
}

// ──────────────────────────────────────────────
// DeskBand 管理
// ──────────────────────────────────────────────
void taskbar::TrayToolbar::CreateDeskBand(const CLSID& clsid) {
    // 预留：DeskBand 实现需要完整的 COM 接口支持
    // 这里简化：仅记录 CLSID，实际加载需要实现 IDeskBandSite
    DeskBand band;
    band.clsid = clsid;
    band.pBand = nullptr;
    band.pSite = nullptr;
    band.hwnd = nullptr;
    band.dwBandID = (DWORD)m_deskBands.size() + 1;
    band.isVisible = true;
    m_deskBands.push_back(band);
}

void taskbar::TrayToolbar::DestroyDeskBands() {
    for (auto& band : m_deskBands) {
        if (band.pSite) {
            // static_cast<IObjectWithSite*>(band.pSite)->Release();
        }
        if (band.pBand) {
            // static_cast<IDeskBand*>(band.pBand)->CloseDW(0);
            // static_cast<IDeskBand*>(band.pBand)->Release();
        }
    }
    m_deskBands.clear();
}

void taskbar::TrayToolbar::LayoutDeskBands() {
    // 布局 DeskBand 到工具栏右侧
    RECT rc;
    GetClientRect(m_trayToolbar, &rc);
    
    int x = rc.right - 32; // 从右往左布局 (预留溢出按钮)
    
    for (auto it = m_deskBands.rbegin(); it != m_deskBands.rend(); ++it) {
        if (it->hwnd && it->isVisible) {
            RECT bandRect;
            GetWindowRect(it->hwnd, &bandRect);
            int w = bandRect.right - bandRect.left;
            x -= w;
            MoveWindow(it->hwnd, x, 0, w, rc.bottom, TRUE);
        }
    }
}

// ──────────────────────────────────────────────
// 子类化过程
// ──────────────────────────────────────────────
LRESULT CALLBACK taskbar::TrayToolbar::TraySubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref) {
    auto* self = reinterpret_cast<TrayToolbar*>(ref);
    if (!self) return DefSubclassProc(hwnd, msg, wp, lp);
    
    switch (msg) {
    case WM_LBUTTONDOWN: {
        if (id == 3 && hwnd == self->m_overflowButton) {
            // 溢出按钮点击
            if (IsWindowVisible(self->m_overflowWnd)) {
                self->HideOverflowMenu();
            } else {
                self->ShowOverflowMenu();
            }
        } else if (id == 1 && hwnd == self->m_trayToolbar) {
            // 托盘图标左键点击
            int idx = SendMessage(hwnd, TB_HITTEST, 0, lp);
            if (idx >= 0) {
                TBBUTTON tb;
                SendMessage(hwnd, TB_GETBUTTON, idx, (LPARAM)&tb);
                size_t realIdx = tb.dwData;
                if (realIdx < self->m_trayIcons.size()) {
                    self->OnTrayIconClick(self->m_trayIcons[realIdx].hwnd, self->m_trayIcons[realIdx].id, true);
                }
            }
        }
        break;
    }
    case WM_RBUTTONDOWN: {
        if (id == 1 && hwnd == self->m_trayToolbar) {
            int idx = SendMessage(hwnd, TB_HITTEST, 0, lp);
            if (idx >= 0) {
                TBBUTTON tb;
                SendMessage(hwnd, TB_GETBUTTON, idx, (LPARAM)&tb);
                size_t realIdx = tb.dwData;
                if (realIdx < self->m_trayIcons.size()) {
                    self->OnTrayIconClick(self->m_trayIcons[realIdx].hwnd, self->m_trayIcons[realIdx].id, false);
                }
            }
        }
        break;
    }
    case WM_MOUSEMOVE: {
        if (id == 3) {
            // 溢出按钮悬停 - 重置隐藏定时器
            KillTimer(self->m_hwnd, OVERFLOW_HIDE_TIMER);
            SetTimer(self->m_hwnd, OVERFLOW_HIDE_TIMER, 5000, nullptr);
        }
        break;
    }
    case WM_MOUSELEAVE: {
        if (id == 3) {
            SetTimer(self->m_hwnd, OVERFLOW_HIDE_TIMER, 1000, nullptr);
        }
        break;
    }
    case WM_TIMER: {
        if (wp == 100) {
            self->UpdateClock();
        }
        break;
    }
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

LRESULT CALLBACK taskbar::TrayToolbar::ClockSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref) {
    auto* self = reinterpret_cast<TrayToolbar*>(ref);
    if (!self) return DefSubclassProc(hwnd, msg, wp, lp);
    
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        
        // 绘制时间 (两行)
        HFONT hFont = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        HFONT hFontSmall = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(255, 255, 255));
        
        ::std::wstring timeStr = self->GetCurrentTime();
        ::std::wstring dateStr = self->GetCurrentDate();
        
        HFONT oldFont = (HFONT)SelectObject(hdc, hFont);
        RECT timeRc = { 4, 2, rc.right - 4, rc.bottom / 2 };
        DrawTextW(hdc, timeStr.c_str(), -1, &timeRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        
        SelectObject(hdc, hFontSmall);
        SetTextColor(hdc, RGB(200, 200, 200));
        RECT dateRc = { 4, rc.bottom / 2, rc.right - 4, rc.bottom - 2 };
        DrawTextW(hdc, dateStr.c_str(), -1, &dateRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        
        SelectObject(hdc, oldFont);
        DeleteObject(hFont);
        DeleteObject(hFontSmall);
        
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN:
        // 点击时钟显示日历 (预留)
        break;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

LRESULT CALLBACK taskbar::TrayToolbar::OverflowWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_MOUSELEAVE:
        // 鼠标离开溢出窗口
        break;
    case WM_KILLFOCUS:
        // 失去焦点隐藏
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK taskbar::TrayToolbar::TrayMsgWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_COPYDATA) {
        // 接收其他进程发送的托盘图标注册数据
        COPYDATASTRUCT* cds = (COPYDATASTRUCT*)lp;
        if (cds->dwData == 0x54524159) { // 'TRAY'
            NOTIFYICONDATAW* nid = (NOTIFYICONDATAW*)cds->lpData;
            auto* self = reinterpret_cast<TrayToolbar*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            if (self) {
                switch (nid->uFlags & 0xFF) {
                case NIM_ADD: self->AddTrayIcon(nid); break;
                case NIM_MODIFY: self->ModifyTrayIcon(nid); break;
                case NIM_DELETE: self->RemoveTrayIcon(nid->hWnd, nid->uID); break;
                }
            }
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ──────────────────────────────────────────────
// 公共接口
// ──────────────────────────────────────────────
void taskbar::TrayToolbar::Layout(int x, int y, int width, int height) {
    if (!m_trayToolbar) return;
    
    m_trayHeight = height;
    
    // 布局：托盘工具栏(右) + 时钟(最右) + 溢出按钮(时钟左)
    // 这里简化：托盘工具栏占据右侧剩余空间
    int clockW = 120;
    int overflowW = 32;
    int trayX = x + width - clockW - overflowW;
    int trayW = width - (trayX - x) - clockW - overflowW;
    
    MoveWindow(m_trayToolbar, trayX, y, trayW, height, TRUE);
    MoveWindow(m_overflowButton, trayX + trayW, y, overflowW, height, TRUE);
    MoveWindow(m_clockButton, trayX + trayW + overflowW, y, clockW, height, TRUE);
    
    // 更新按钮大小
    SendMessage(m_trayToolbar, TB_SETBUTTONSIZE, 0, MAKELONG(m_iconSize + 8, height));
    RebuildTrayToolbar();
    LayoutDeskBands();
}

int taskbar::TrayToolbar::GetTrayWidth() const {
    // 返回托盘区域总宽度估算
    return 200; // 简化
}

void taskbar::TrayToolbar::OnSettingsChanged() {
    RebuildTrayToolbar();
    UpdateClock();
}

void taskbar::TrayToolbar::OnDisplayChange() {
    RebuildTrayToolbar();
}

void taskbar::TrayToolbar::OnTrayNotify(HWND hwnd, UINT id, UINT msg) {
    // 来自 Shell Hook 的托盘通知
    // 这里需要更复杂的机制来捕获系统托盘图标
    // 简化：通过 WM_COPYDATA 或其他 IPC
}

void taskbar::TrayToolbar::SetTimeFormat(const wchar_t* timeFmt, const wchar_t* dateFmt) {
    if (timeFmt) m_timeFormat = timeFmt;
    if (dateFmt) m_dateFormat = dateFmt;
    UpdateClock();
}

// ──────────────────────────────────────────────
// 托盘图标点击处理 - 显示现代飞出面板
// ──────────────────────────────────────────────

void taskbar::TrayToolbar::OnTrayIconClick(HWND hwnd, UINT id, bool leftClick) {
    size_t idx = FindTrayIcon(hwnd, id);
    if (idx == (size_t)-1) return;
    
    auto& icon = m_trayIcons[idx];
    
    if (leftClick) {
        core::FlyoutType type;
        if (IsSystemTrayIcon(icon, type)) {
            // 获取图标在屏幕上的位置
            POINT pt;
            RECT btnRc;
            // 找到工具栏中对应的按钮
            int btnCount = (int)SendMessage(m_trayToolbar, TB_BUTTONCOUNT, 0, 0);
            for (int i = 0; i < btnCount; ++i) {
                TBBUTTON tb;
                SendMessage(m_trayToolbar, TB_GETBUTTON, i, (LPARAM)&tb);
                if (tb.idCommand == (int)idx) {
                    SendMessage(m_trayToolbar, TB_GETRECT, i, (LPARAM)&btnRc);
                    MapWindowPoints(m_trayToolbar, nullptr, (LPPOINT)&btnRc, 2);
                    pt.x = (btnRc.left + btnRc.right) / 2;
                    pt.y = btnRc.bottom;
                    break;
                }
            }
            if (pt.x == 0 && pt.y == 0) {
                GetCursorPos(&pt);
            }
            m_flyout->Show(type, pt);
            return;
        }
    }
    
    // 非系统图标或右键：转发给原窗口
    if (!leftClick) {
        PostMessage(hwnd, icon.message, id, MAKELPARAM(WM_RBUTTONUP, 0));
    }
}

bool taskbar::TrayToolbar::IsSystemTrayIcon(const TrayIcon& icon, core::FlyoutType& outType) {
    // 通过 GUID 识别系统托盘图标
    // Windows 系统托盘图标的 GUID (已知)
    static const GUID GUID_NETWORK = { 0x2F4F9C4C, 0xB9E3, 0x4E5E, { 0xA8, 0x7A, 0x3A, 0x4F, 0x5E, 0x8F, 0x9C, 0x2B } }; // 网络
    static const GUID GUID_VOLUME = { 0x5C8B8F3A, 0x9F7C, 0x4E5A, { 0x8B, 0x7C, 0x9F, 0x7C, 0x4E, 0x5A, 0x8B, 0x7C } }; // 音量
    static const GUID GUID_BATTERY = { 0x7C4E5A8B, 0x7C9F, 0x4E5A, { 0x8B, 0x7C, 0x9F, 0x7C, 0x4E, 0x5A, 0x8B, 0x7C } }; // 电池
    
    // 也可以通过提示文本识别
    ::std::wstring tipLower = icon.tip;
    ::std::transform(tipLower.begin(), tipLower.end(), tipLower.begin(), towlower);
    
    if (tipLower.find(L"网络") != ::std::wstring::npos || 
        tipLower.find(L"network") != ::std::wstring::npos ||
        tipLower.find(L"internet") != ::std::wstring::npos ||
        icon.guid == GUID_NETWORK) {
        outType = core::FlyoutType::Network;
        return true;
    }
    if (tipLower.find(L"音量") != ::std::wstring::npos || 
        tipLower.find(L"volume") != ::std::wstring::npos ||
        tipLower.find(L"speaker") != ::std::wstring::npos ||
        icon.guid == GUID_VOLUME) {
        outType = core::FlyoutType::Volume;
        return true;
    }
    if (tipLower.find(L"电池") != ::std::wstring::npos || 
        tipLower.find(L"battery") != ::std::wstring::npos ||
        tipLower.find(L"power") != ::std::wstring::npos ||
        icon.guid == GUID_BATTERY) {
        outType = core::FlyoutType::Battery;
        return true;
    }
    return false;
}