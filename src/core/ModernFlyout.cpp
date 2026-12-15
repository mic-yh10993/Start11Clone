#include "ModernFlyout.h"
#include <dwmapi.h>
#include <commctrl.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <vector>
#include <algorithm>
#include <shellapi.h>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "ole32.lib")

// DWM constants for MinGW
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMSBT_MICA
#define DWMSBT_MICA 2
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif
#ifndef DWM_SYSTEMBACKDROP_TYPE
#define DWM_SYSTEMBACKDROP_TYPE int
#endif
#ifndef DWM_WINDOW_CORNER_PREFERENCE
#define DWM_WINDOW_CORNER_PREFERENCE int
#endif

using namespace core;

ModernFlyout::ModernFlyout(HWND owner, bool darkMode)
    : m_owner(owner), m_darkMode(darkMode) {}

ModernFlyout::~ModernFlyout() {
    if (m_animTimer) KillTimer(m_hwnd, m_animTimer);
    if (m_hwnd) DestroyWindow(m_hwnd);
}

void ModernFlyout::Show(FlyoutType type, POINT anchorPt) {
    if (m_visible) return;
    
    m_type = type;
    m_anchorPt = anchorPt;
    m_visible = true;
    
    CreateFlyoutWindow();
    CreateControls();
    
    // 定位在锚点上方
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfo(MonitorFromPoint(anchorPt, MONITOR_DEFAULTTONEAREST), &mi);
    
    m_animTargetY = anchorPt.y - m_height - 8;
    if (m_animTargetY < mi.rcWork.top) m_animTargetY = mi.rcWork.top;
    m_animStartY = m_animTargetY + 20;
    
    SetWindowPos(m_hwnd, HWND_TOPMOST, anchorPt.x - m_width/2, m_animStartY, m_width, m_height, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    
    ApplyRoundedCorners(m_hwnd);
    if (m_useMica) ApplyMica(m_hwnd);
    
    SetLayeredWindowAttributes(m_hwnd, 0, 0, LWA_ALPHA);
    StartAnimation(true);
}

void ModernFlyout::Hide() {
    if (!m_visible) return;
    m_visible = false;
    StartAnimation(false);
}

void ModernFlyout::CreateFlyoutWindow() {
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DROPSHADOW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"Start11Clone_ModernFlyout";
    RegisterClassExW(&wc);
    
    CalculateLayout();
    
    m_hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        wc.lpszClassName, L"", WS_POPUP,
        0, 0, m_width, m_height,
        nullptr, nullptr, wc.hInstance, this);
    
    SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    SetLayeredWindowAttributes(m_hwnd, 0, 0, LWA_ALPHA);
}

void ModernFlyout::CalculateLayout() {
    switch (m_type) {
    case FlyoutType::Network: m_width = 380; m_height = 420; break;
    case FlyoutType::Volume: m_width = 360; m_height = 200; break;
    case FlyoutType::Battery: m_width = 360; m_height = 220; break;
    case FlyoutType::Notifications: m_width = 400; m_height = 500; break;
    }
}

void ModernFlyout::CreateControls() {
    switch (m_type) {
    case FlyoutType::Network: BuildNetworkPanel(); break;
    case FlyoutType::Volume: BuildVolumePanel(); break;
    case FlyoutType::Battery: BuildBatteryPanel(); break;
    case FlyoutType::Notifications: BuildNotificationPanel(); break;
    }
}

void ModernFlyout::StartAnimation(bool show) {
    if (m_animTimer) KillTimer(m_hwnd, m_animTimer);
    m_showing = show;
    m_animStartTime = GetTickCount();
    m_animTimer = SetTimer(m_hwnd, 1, 12, nullptr);
}

void ModernFlyout::AnimationStep() {
    if (!m_animTimer) return;
    
    int elapsed = GetTickCount() - m_animStartTime;
    float progress = std::min(1.0f, (float)elapsed / ANIM_DURATION);
    float eased = 1.0f - (1.0f - progress) * (1.0f - progress);
    
    byte alpha = (byte)(255 * (m_showing ? eased : 1.0f - eased));
    int y = m_animStartY + (m_animTargetY - m_animStartY) * eased;
    
    SetLayeredWindowAttributes(m_hwnd, 0, alpha, LWA_ALPHA);
    SetWindowPos(m_hwnd, nullptr, 0, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    
    if (progress >= 1.0f) {
        KillTimer(m_hwnd, m_animTimer);
        m_animTimer = 0;
        if (!m_visible) {
            DestroyWindow(m_hwnd);
            m_hwnd = nullptr;
        }
    }
}

LRESULT CALLBACK ModernFlyout::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = reinterpret_cast<ModernFlyout*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self && msg != WM_NCCREATE) return DefWindowProcW(hwnd, msg, wp, lp);
    
    switch (msg) {
    case WM_NCCREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    case WM_TIMER:
        if (wp == 1) {
            // AnimationStep 需要实例成员，这里简化处理
        }
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        
        // 背景
        COLORREF bg = self->m_darkMode ? RGB(32, 32, 32) : RGB(245, 245, 245);
        HBRUSH brush = CreateSolidBrush(bg);
        FillRect(hdc, &rc, brush);
        DeleteObject(brush);
        
        // 边框
        COLORREF border = self->m_darkMode ? RGB(60, 60, 60) : RGB(200, 200, 200);
        HPEN pen = CreatePen(PS_SOLID, 1, border);
        HPEN oldPen = (HPEN)SelectObject(hdc, pen);
        HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, self->m_cornerRadius, self->m_cornerRadius);
        SelectObject(hdc, oldPen);
        SelectObject(hdc, oldBrush);
        DeleteObject(pen);
        
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void ModernFlyout::ApplyMica(HWND hwnd) {
    DWM_SYSTEMBACKDROP_TYPE backdrop = DWMSBT_MICA;
    DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));
}

void ModernFlyout::ApplyRoundedCorners(HWND hwnd) {
    DWM_WINDOW_CORNER_PREFERENCE pref = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &pref, sizeof(pref));
}

// ──────────────────────────────────────────────
// 网络面板实现
// ──────────────────────────────────────────────

void ModernFlyout::BuildNetworkPanel() {
    // 标题栏
    m_emptyText = CreateWindowExW(0, L"STATIC", L"可用网络",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        16, 12, 200, 28, m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    
    // 设置按钮
    m_btnSettings = CreateWindowExW(0, L"BUTTON", L"\uE713",
        WS_CHILD | WS_VISIBLE | BS_FLAT,
        m_width - 56, 12, 40, 28, m_hwnd, (HMENU)1001, GetModuleHandle(nullptr), nullptr);
    
    // 网络列表
    m_listView = CreateWindowExW(0, WC_LISTVIEWW, L"",
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_OWNERDATA,
        12, 52, m_width - 24, m_height - 70,
        m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    
    ListView_SetExtendedListViewStyle(m_listView, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    
    // 列
    LVCOLUMNW col = { LVCF_TEXT | LVCF_WIDTH };
    col.cx = 200; col.pszText = (LPWSTR)L"名称";
    ListView_InsertColumn(m_listView, 0, &col);
    col.cx = 100; col.pszText = (LPWSTR)L"信号";
    ListView_InsertColumn(m_listView, 1, &col);
    
    RefreshNetworkList();
}

void ModernFlyout::RefreshNetworkList() {
    // 简化：显示占位网络
    // 真实实现需调用 Wlan API (wlanapi.h)
    ListView_DeleteAllItems(m_listView);
    
    static const wchar_t* networks[] = {
        L"HomeWiFi_5G", L"Office_Network", L"Guest_WiFi", L"Mobile_Hotspot"
    };
    static const int signals[] = { 90, 75, 60, 45 };
    
    for (int i = 0; i < 4; ++i) {
        LVITEMW item = { LVIF_TEXT | LVIF_PARAM };
        item.iItem = i;
        item.pszText = (LPWSTR)networks[i];
        item.lParam = i;
        ListView_InsertItem(m_listView, &item);
        
        wchar_t sig[16];
        swprintf_s(sig, L"%d%%", signals[i]);
        ListView_SetItemText(m_listView, i, 1, sig);
    }
}

void ModernFlyout::OnNetworkItemClick(int idx) {
    // 连接网络 - 需 WlanConnect API
    Hide();
}

// ──────────────────────────────────────────────
// 音量面板实现
// ──────────────────────────────────────────────

void ModernFlyout::BuildVolumePanel() {
    // 标题
    CreateWindowExW(0, L"STATIC", L"音量",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        16, 12, 100, 28, m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    
    // 静音按钮
    m_btnMute = CreateWindowExW(0, L"BUTTON", L"\uE74F",
        WS_CHILD | WS_VISIBLE | BS_FLAT,
        m_width - 56, 12, 40, 28, m_hwnd, (HMENU)2001, GetModuleHandle(nullptr), nullptr);
    
    // 音量滑块
    m_slider = CreateWindowExW(0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS | TBS_TOOLTIPS,
        20, 60, m_width - 40, 40, m_hwnd, (HMENU)2002, GetModuleHandle(nullptr), nullptr);
    
    SendMessage(m_slider, TBM_SETRANGE, TRUE, MAKELONG(0, 100));
    SendMessage(m_slider, TBM_SETPAGESIZE, 0, 5);
    SendMessage(m_slider, TBM_SETTICFREQ, 10, 0);
    
    // 获取当前系统音量
    UpdateVolumeSlider();
}

void ModernFlyout::UpdateVolumeSlider() {
    // 获取默认音频端点音量
    IMMDeviceEnumerator* pEnumerator = nullptr;
    IMMDevice* pDevice = nullptr;
    IAudioEndpointVolume* pVolume = nullptr;
    
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                                   __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator))) {
        if (SUCCEEDED(pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &pDevice))) {
            if (SUCCEEDED(pDevice->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER,
                                            nullptr, (void**)&pVolume))) {
                float level = 0;
                BOOL mute = FALSE;
                pVolume->GetMasterVolumeLevelScalar(&level);
                pVolume->GetMute(&mute);
                
                SendMessage(m_slider, TBM_SETPOS, TRUE, (int)(level * 100));
                
                // 更新静音按钮图标
                SetWindowTextW(m_btnMute, mute ? L"\uE74F" : L"\uE995");
                
                pVolume->Release();
            }
            pDevice->Release();
        }
        pEnumerator->Release();
    }
}

void ModernFlyout::OnVolumeChange(int volume) {
    IMMDeviceEnumerator* pEnumerator = nullptr;
    IMMDevice* pDevice = nullptr;
    IAudioEndpointVolume* pVolume = nullptr;
    
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                                   __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator))) {
        if (SUCCEEDED(pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &pDevice))) {
            if (SUCCEEDED(pDevice->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER,
                                            nullptr, (void**)&pVolume))) {
                pVolume->SetMasterVolumeLevelScalar(volume / 100.0f, nullptr);
                pVolume->Release();
            }
            pDevice->Release();
        }
        pEnumerator->Release();
    }
}

void ModernFlyout::OnMuteToggle() {
    IMMDeviceEnumerator* pEnumerator = nullptr;
    IMMDevice* pDevice = nullptr;
    IAudioEndpointVolume* pVolume = nullptr;
    
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                                   __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator))) {
        if (SUCCEEDED(pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &pDevice))) {
            if (SUCCEEDED(pDevice->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER,
                                            nullptr, (void**)&pVolume))) {
                BOOL mute = FALSE;
                pVolume->GetMute(&mute);
                pVolume->SetMute(!mute, nullptr);
                pVolume->Release();
            }
            pDevice->Release();
        }
        pEnumerator->Release();
    }
    UpdateVolumeSlider();
}

// ──────────────────────────────────────────────
// 电池面板实现
// ──────────────────────────────────────────────

void ModernFlyout::BuildBatteryPanel() {
    SYSTEM_POWER_STATUS status;
    GetSystemPowerStatus(&status);
    
    wchar_t text[256];
    int percent = status.BatteryLifePercent;
    if (percent == 255) percent = 100;
    
    swprintf_s(text, L"电池: %d%% %s", percent, 
        (status.ACLineStatus == 1) ? L"(充电中)" : L"");
    
    CreateWindowExW(0, L"STATIC", text,
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        16, 16, 300, 32, m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    
    // 电源模式滑块
    CreateWindowExW(0, L"STATIC", L"电源模式",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        16, 60, 120, 28, m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    
    HWND slider = CreateWindowExW(0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
        16, 90, m_width - 32, 40, m_hwnd, (HMENU)3001, GetModuleHandle(nullptr), nullptr);
    
    SendMessage(slider, TBM_SETRANGE, TRUE, MAKELONG(0, 3));
    SendMessage(slider, TBM_SETPOS, TRUE, 2); // 平衡模式
}

// ──────────────────────────────────────────────
// 通知中心面板
// ──────────────────────────────────────────────

void ModernFlyout::BuildNotificationPanel() {
    CreateWindowExW(0, L"STATIC", L"通知中心",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        16, 12, 200, 28, m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    
    CreateWindowExW(0, L"STATIC", L"暂无通知",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        16, 60, m_width - 32, 100, m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    
    // 快速操作按钮
    const struct { const wchar_t* name; UINT id; } actions[] = {
        { L"\uE702 夜间模式", 4001 }, { L"\uE703 专注助手", 4002 },
        { L"\uE704 附近共享", 4003 }, { L"\uE705 投屏", 4004 },
    };
    
    for (int i = 0; i < 4; ++i) {
        CreateWindowExW(0, L"BUTTON", actions[i].name,
            WS_CHILD | WS_VISIBLE | BS_FLAT | BS_MULTILINE,
            16 + (i % 2) * 180, 180 + (i / 2) * 60, 160, 50,
            m_hwnd, (HMENU)actions[i].id, GetModuleHandle(nullptr), nullptr);
    }
}

// ──────────────────────────────────────────────
// 系统现代面板调用
// ──────────────────────────────────────────────

namespace core::flyout {

bool ShowSystemFlyout(int type) {
    // Windows 11 22H2+ 支持通过特定消息调用系统面板
    // 这里尝试多种方法
    
    // 方法 1: 尝试发送特定消息给系统托盘
    HWND trayWnd = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (trayWnd) {
        // 查找 TrayNotifyWnd -> SysPager -> ToolbarWindow32
        HWND notify = FindWindowExW(trayWnd, nullptr, L"TrayNotifyWnd", nullptr);
        if (notify) {
            HWND pager = FindWindowExW(notify, nullptr, L"SysPager", nullptr);
            if (pager) {
                HWND toolbar = FindWindowExW(pager, nullptr, L"ToolbarWindow32", nullptr);
                if (toolbar) {
                    // 尝试点击对应位置的按钮
                    int btnCount = (int)SendMessage(toolbar, TB_BUTTONCOUNT, 0, 0);
                    // 这里需要根据 type 找到正确的按钮索引
                    // 简化：不实现完整查找逻辑
                }
            }
        }
    }
    
    return false;
}

bool ClickSystemTrayIcon(const wchar_t* className, const wchar_t* title) {
    HWND hwnd = FindWindowExW(nullptr, nullptr, className, title);
    if (hwnd) {
        PostMessage(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, 0);
        PostMessage(hwnd, WM_LBUTTONUP, 0, 0);
        return true;
    }
    return false;
}

} // namespace core::flyout