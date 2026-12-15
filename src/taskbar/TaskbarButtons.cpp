#include "TaskbarButtons.h"
#include "core/Util.h"
#include "core/TaskbarCOM.h"
#include "core/ModernMenu.h"
#include <shellapi.h>
#include <shobjidl.h>
#include <propkey.h>
#include <propsys.h>
#include <dwmapi.h>
#include <commctrl.h>
#include <psapi.h>
#include <shlobj.h>
#include <vector>
#include <algorithm>

using namespace taskbar;

// ──────────────────────────────────────────────
// 构造/析构
// ──────────────────────────────────────────────
TaskbarButtons::TaskbarButtons(HWND parentHwnd, settings::SettingsManager* settings)
    : m_hwnd(parentHwnd), m_settings(settings) {
    
    // 获取任务栏所在显示器
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfo(MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST), &mi);
    m_monitor = MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST);
    
    CreateToolbar();
    LoadPinnedApps();
    RefreshRunningWindows();
    GroupButtons();
    RebuildToolbar();
    
    // 缩略图预览窗口类
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.lpfnWndProc = ThumbWndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = L"Start11Clone_ThumbPreview";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(30, 30, 30));
    RegisterClassExW(&wc);
}

TaskbarButtons::~TaskbarButtons() {
    if (m_thumbTimer) KillTimer(m_thumbWnd, m_thumbTimer);
    if (m_thumbWnd) DestroyWindow(m_thumbWnd);
    if (m_hImageList) ImageList_Destroy(m_hImageList);
    if (m_jumpMenu) m_jumpMenu->Release();
    for (auto& btn : m_buttons) {
        if (btn.hIcon) DestroyIcon(btn.hIcon);
    }
}

// ──────────────────────────────────────────────
// 工具栏创建
// ──────────────────────────────────────────────
void TaskbarButtons::CreateToolbar() {
    // 图像列表
    m_hImageList = ImageList_Create(24, 24, ILC_COLOR32 | ILC_MASK, 16, 8);
    
    // 工具栏控件
    m_toolbar = CreateWindowExW(
        0, TOOLBARCLASSNAMEW, L"",
        WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_LIST | TBSTYLE_TRANSPARENT | CCS_NODIVIDER | CCS_NORESIZE | CCS_NOPARENTALIGN,
        0, 0, 0, 0,
        m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    
    SendMessage(m_toolbar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    SendMessage(m_toolbar, TB_SETIMAGELIST, 0, (LPARAM)m_hImageList);
    SendMessage(m_toolbar, TB_SETBUTTONSIZE, 0, MAKELONG(m_buttonWidth, m_buttonHeight));
    SendMessage(m_toolbar, TB_SETEXTENDEDSTYLE, 0, TBSTYLE_EX_DRAWDDARROWS | TBSTYLE_EX_MIXEDBUTTONS);
    SendMessage(m_toolbar, TB_SETMAXTEXTROWS, 0, 0);
    
    // 子类化处理鼠标悬停/右键
    SetWindowSubclass(m_toolbar, ToolbarSubclassProc, 1, reinterpret_cast<DWORD_PTR>(this));
}

void TaskbarButtons::RebuildToolbar() {
    if (!m_toolbar) return;
    
    // 清除现有按钮
    while (SendMessage(m_toolbar, TB_BUTTONCOUNT, 0, 0) > 0) {
        SendMessage(m_toolbar, TB_DELETEBUTTON, 0, 0);
    }
    ImageList_Remove(m_hImageList, -1);
    
    // 重新添加
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        auto& btn = m_buttons[i];
        
        // 添加图标
        int imgIdx = -1;
        if (btn.hIcon) {
            imgIdx = ImageList_AddIcon(m_hImageList, btn.hIcon);
        } else {
            // 默认图标
            HICON hDef = LoadIcon(nullptr, IDI_APPLICATION);
            imgIdx = ImageList_AddIcon(m_hImageList, hDef);
        }
        
        TBBUTTON tb = { 0 };
        tb.iBitmap = imgIdx;
        tb.idCommand = (int)i;
        tb.fsState = TBSTATE_ENABLED;
        tb.fsStyle = BTNS_BUTTON | BTNS_AUTOSIZE | BTNS_SHOWTEXT;
        tb.dwData = (DWORD_PTR)i;
        tb.iString = (INT_PTR)btn.name.c_str();
        
        // 运行中应用加边框/高亮
        if (btn.isRunning) {
            tb.fsState |= TBSTATE_CHECKED;
        }
        if (btn.isActive) {
            tb.fsState |= TBSTATE_PRESSED;
        }
        
        SendMessage(m_toolbar, TB_ADDBUTTONS, 1, (LPARAM)&tb);
    }
    
    SendMessage(m_toolbar, TB_AUTOSIZE, 0, 0);
}

// ──────────────────────────────────────────────
// 固定应用持久化
// ──────────────────────────────────────────────
void TaskbarButtons::LoadPinnedApps() {
    wchar_t buf[4096];
    DWORD size = sizeof(buf);
    HKEY hk;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Start11Clone\\TaskbarPinned", 0, KEY_READ, &hk) == ERROR_SUCCESS) {
        if (RegGetValueW(hk, nullptr, L"Apps", RRF_RT_REG_SZ, nullptr, buf, &size) == ERROR_SUCCESS) {
            wchar_t* ctx = nullptr;
            wchar_t* token = wcstok_s(buf, L";", &ctx);
            while (token) {
                TaskButton btn;
                btn.exePath = token;
                btn.isPinned = true;
                btn.isRunning = false;
                
                // 获取名称和图标
                SHFILEINFOW sfi = { 0 };
                SHGetFileInfoW(btn.exePath.c_str(), 0, &sfi, sizeof(sfi), SHGFI_DISPLAYNAME | SHGFI_ICON | SHGFI_SMALLICON);
                btn.name = sfi.szDisplayName;
                btn.hIcon = sfi.hIcon;
                btn.appId = GetAppUserModelIdFromPath(btn.exePath.c_str());
                
                size_t idx = AddButton(btn);
                m_appIdToPinnedIndex[btn.appId] = idx;
                
                token = wcstok_s(nullptr, L";", &ctx);
            }
        }
        RegCloseKey(hk);
    }
    
    // 默认固定应用
    if (m_buttons.empty()) {
        const wchar_t* defaults[] = {
            L"C:\\Windows\\System32\\cmd.exe",
            L"C:\\Windows\\System32\\notepad.exe",
            L"C:\\Windows\\System32\\calc.exe",
            L"C:\\Program Files\\Microsoft Edge\\Application\\msedge.exe",
            L"C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe",
            L"C:\\Windows\\explorer.exe"
        };
        for (auto path : defaults) {
            if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) {
                TaskButton btn;
                btn.exePath = path;
                btn.isPinned = true;
                btn.isRunning = false;
                
                SHFILEINFOW sfi = { 0 };
                SHGetFileInfoW(path, 0, &sfi, sizeof(sfi), SHGFI_DISPLAYNAME | SHGFI_ICON | SHGFI_SMALLICON);
                btn.name = sfi.szDisplayName;
                btn.hIcon = sfi.hIcon;
                btn.appId = GetAppUserModelIdFromPath(path);
                
                size_t idx = AddButton(btn);
                m_appIdToPinnedIndex[btn.appId] = idx;
            }
        }
    }
}

std::wstring TaskbarButtons::GetAppUserModelIdFromPath(const wchar_t* path) {
    // 简化：从路径生成 AppUserModelID
    std::wstring p = path;
    size_t pos = p.find_last_of(L"\\/");
    if (pos != std::wstring::npos) p = p.substr(pos + 1);
    pos = p.find_last_of(L'.');
    if (pos != std::wstring::npos) p = p.substr(0, pos);
    return L"Start11Clone." + p;
}

void TaskbarButtons::SavePinnedApps() {
    HKEY hk;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Start11Clone\\TaskbarPinned", 0, nullptr, 0, KEY_WRITE, nullptr, &hk, nullptr) == ERROR_SUCCESS) {
        std::wstring data;
        for (auto& btn : m_buttons) {
            if (btn.isPinned) {
                if (!data.empty()) data += L";";
                data += btn.exePath;
            }
        }
        RegSetKeyValueW(hk, nullptr, L"Apps", REG_SZ, data.c_str(), (DWORD)(data.size() * sizeof(wchar_t) + 2));
        RegCloseKey(hk);
    }
}

// ──────────────────────────────────────────────
// 按钮管理
// ──────────────────────────────────────────────
size_t TaskbarButtons::AddButton(const TaskButton& btn) {
    size_t idx = m_buttons.size();
    m_buttons.push_back(btn);
    if (btn.hwnd) m_hwndToIndex[btn.hwnd] = idx;
    if (!btn.appId.empty()) m_appIdToPinnedIndex[btn.appId] = idx;
    return idx;
}

void TaskbarButtons::RemoveButton(size_t index) {
    if (index >= m_buttons.size()) return;
    auto& btn = m_buttons[index];
    if (btn.hwnd) m_hwndToIndex.erase(btn.hwnd);
    if (!btn.appId.empty()) m_appIdToPinnedIndex.erase(btn.appId);
    if (btn.hIcon) { DestroyIcon(btn.hIcon); btn.hIcon = nullptr; }
    m_buttons.erase(m_buttons.begin() + index);
    // 重建索引
    m_hwndToIndex.clear();
    m_appIdToPinnedIndex.clear();
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        if (m_buttons[i].hwnd) m_hwndToIndex[m_buttons[i].hwnd] = i;
        if (!m_buttons[i].appId.empty()) m_appIdToPinnedIndex[m_buttons[i].appId] = i;
    }
}

size_t TaskbarButtons::FindButtonByHwnd(HWND hwnd) {
    auto it = m_hwndToIndex.find(hwnd);
    return it != m_hwndToIndex.end() ? it->second : (size_t)-1;
}

size_t TaskbarButtons::FindButtonByAppId(const std::wstring& appId) {
    auto it = m_appIdToPinnedIndex.find(appId);
    return it != m_appIdToPinnedIndex.end() ? it->second : (size_t)-1;
}

void TaskbarButtons::UpdateButtonState(size_t index) {
    if (index >= m_buttons.size()) return;
    RebuildToolbar();
}

// ──────────────────────────────────────────────
// 运行中窗口枚举
// ──────────────────────────────────────────────
void TaskbarButtons::RefreshRunningWindows() {
    // 标记现有运行中按钮为需检查
    for (auto& btn : m_buttons) {
        if (btn.isRunning && !btn.isPinned) {
            btn.isRunning = false;
            btn.hwnd = nullptr;
            btn.groupedHwnds.clear();
        }
    }
    
    // 枚举所有顶层可见窗口
    EnumWindows(EnumWindowsProc, reinterpret_cast<LPARAM>(this));
    
    // 移除不再运行的非固定按钮
    for (int i = (int)m_buttons.size() - 1; i >= 0; --i) {
        if (m_buttons[i].isRunning == false && m_buttons[i].isPinned == false) {
            RemoveButton(i);
        }
    }
}

BOOL CALLBACK TaskbarButtons::EnumWindowsProc(HWND hwnd, LPARAM lParam) {
    auto* self = reinterpret_cast<TaskbarButtons*>(lParam);
    
    // 过滤：可见、非工具窗口、有标题、非任务栏自身
    if (!IsWindowVisible(hwnd)) return TRUE;
    if (GetWindowLong(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
    if (GetWindowLong(hwnd, GWL_EXSTYLE) & WS_EX_NOACTIVATE) return TRUE;
    
    wchar_t title[256];
    if (GetWindowTextW(hwnd, title, 256) == 0) return TRUE;
    
    // 排除自己的窗口
    if (hwnd == self->m_hwnd || hwnd == self->m_toolbar) return TRUE;
    if (hwnd == self->m_thumbWnd) return TRUE;
    
    // 多显示器独立模式：只显示当前显示器上的窗口
    if (self->m_settings && self->m_settings->Get().multiMonitorMode == 2) {
        HMONITOR winMon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        if (winMon != self->m_monitor) return TRUE;
    }
    
    // 检查是否已有按钮
    size_t idx = self->FindButtonByHwnd(hwnd);
    if (idx != (size_t)-1) {
        self->m_buttons[idx].isRunning = true;
        self->m_buttons[idx].hwnd = hwnd;
        self->m_buttons[idx].name = self->GetWindowTitle(hwnd);
        if (!self->m_buttons[idx].hIcon) {
            self->m_buttons[idx].hIcon = self->GetWindowIcon(hwnd);
        }
        // 记录窗口所在显示器
        self->m_buttons[idx].monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        return TRUE;
    }
    
    // 查找同 AppId 的固定按钮
    std::wstring appId = self->GetAppUserModelId(hwnd);
    idx = self->FindButtonByAppId(appId);
    if (idx != (size_t)-1) {
        self->m_buttons[idx].isRunning = true;
        self->m_buttons[idx].hwnd = hwnd;
        self->m_buttons[idx].name = self->GetWindowTitle(hwnd);
        if (!self->m_buttons[idx].hIcon) {
            self->m_buttons[idx].hIcon = self->GetWindowIcon(hwnd);
        }
        return TRUE;
    }
    
    // 新运行中应用
    TaskButton btn;
    btn.hwnd = hwnd;
    btn.appId = appId;
    btn.name = self->GetWindowTitle(hwnd);
    btn.exePath = self->GetExePath(hwnd);
    btn.hIcon = self->GetWindowIcon(hwnd);
    btn.isPinned = false;
    btn.isRunning = true;
    btn.isActive = (GetForegroundWindow() == hwnd);
    
    self->AddButton(btn);
    return TRUE;
}

HICON TaskbarButtons::GetWindowIcon(HWND hwnd) {
    HICON hIcon = nullptr;
    // 尝试获取小图标
    SendMessageTimeout(hwnd, WM_GETICON, ICON_SMALL, 0, SMTO_ABORTIFHUNG, 100, (PDWORD_PTR)&hIcon);
    if (!hIcon) SendMessageTimeout(hwnd, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG, 100, (PDWORD_PTR)&hIcon);
    if (!hIcon) hIcon = (HICON)GetClassLongPtr(hwnd, GCLP_HICONSM);
    if (!hIcon) hIcon = (HICON)GetClassLongPtr(hwnd, GCLP_HICON);
    if (hIcon) {
        HICON hCopy = nullptr;
        DuplicateIcon(GetModuleHandle(nullptr), hIcon);
        return hCopy;
    }
    return nullptr;
}

std::wstring TaskbarButtons::GetAppUserModelId(HWND hwnd) {
    // 尝试读取 AppUserModelID 属性
    IPropertyStore* pStore = nullptr;
    if (SUCCEEDED(SHGetPropertyStoreForWindow(hwnd, IID_PPV_ARGS(&pStore)))) {
        PROPVARIANT pv;
        PropVariantInit(&pv);
        if (SUCCEEDED(pStore->GetValue(PKEY_AppUserModel_ID, &pv))) {
            std::wstring id = pv.pwszVal ? pv.pwszVal : L"";
            PropVariantClear(&pv);
            pStore->Release();
            if (!id.empty()) return id;
        }
        pStore->Release();
    }
    // 回退：从 exe 路径生成
    return GetAppUserModelIdFromPath(GetExePath(hwnd).c_str());
}

std::wstring TaskbarButtons::GetWindowTitle(HWND hwnd) {
    wchar_t title[512];
    GetWindowTextW(hwnd, title, 512);
    return title;
}

std::wstring TaskbarButtons::GetExePath(HWND hwnd) {
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (hProcess) {
        wchar_t path[MAX_PATH];
        DWORD size = MAX_PATH;
        if (QueryFullProcessImageNameW(hProcess, 0, path, &size)) {
            CloseHandle(hProcess);
            return path;
        }
        CloseHandle(hProcess);
    }
    return L"";
}

// ──────────────────────────────────────────────
// 窗口分组
// ──────────────────────────────────────────────
void TaskbarButtons::GroupButtons() {
    // 按 AppId 分组
    std::unordered_map<std::wstring, std::vector<size_t>> groups;
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        if (m_buttons[i].isRunning && !m_buttons[i].appId.empty()) {
            groups[m_buttons[i].appId].push_back(i);
        }
    }
    
    int groupId = 0;
    for (auto& [appId, indices] : groups) {
        if (indices.size() > 1) {
            // 多窗口合并
            for (size_t idx : indices) {
                m_buttons[idx].groupId = groupId;
                if (idx != indices[0]) {
                    m_buttons[indices[0]].groupedHwnds.push_back(m_buttons[idx].hwnd);
                }
            }
            groupId++;
        } else if (indices.size() == 1) {
            m_buttons[indices[0]].groupId = -1;
        }
    }
}

// ──────────────────────────────────────────────
// 工具栏子类化 - 鼠标交互
// ──────────────────────────────────────────────
LRESULT CALLBACK TaskbarButtons::ToolbarSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref) {
    auto* self = reinterpret_cast<TaskbarButtons*>(ref);
    if (!self) return DefSubclassProc(hwnd, msg, wp, lp);
    
    switch (msg) {
    case WM_LBUTTONDOWN: {
        int idx = SendMessage(hwnd, TB_HITTEST, 0, lp);
        if (idx >= 0) self->OnToolbarClick(idx);
        break;
    }
    case WM_RBUTTONDOWN: {
        int idx = SendMessage(hwnd, TB_HITTEST, 0, lp);
        if (idx >= 0) {
            POINT pt; GetCursorPos(&pt);
            self->OnToolbarRightClick(idx, pt);
        }
        break;
    }
    case WM_MOUSEMOVE: {
        int idx = SendMessage(hwnd, TB_HITTEST, 0, lp);
        if (idx >= 0) self->OnToolbarMouseMove(idx);
        else self->OnToolbarMouseLeave();
        break;
    }
    case WM_MOUSELEAVE:
        self->OnToolbarMouseLeave();
        break;
    case WM_TIMER:
        if (wp == 2) {  // 缩略图定时器
            self->UpdateThumbnail();
        }
        break;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

void TaskbarButtons::OnToolbarClick(int idx) {
    if (idx < 0 || idx >= (int)m_buttons.size()) return;
    auto& btn = m_buttons[idx];
    
    if (btn.isRunning && btn.hwnd) {
        if (btn.groupId >= 0 && !btn.groupedHwnds.empty()) {
            // 分组：显示缩略图选择器
            ShowThumbnail(btn.hwnd, idx);
        } else {
            // 单窗口：切换激活/最小化
            if (GetForegroundWindow() == btn.hwnd) {
                ShowWindow(btn.hwnd, SW_MINIMIZE);
            } else {
                SetForegroundWindow(btn.hwnd);
                ShowWindow(btn.hwnd, SW_RESTORE);
            }
        }
    } else if (btn.isPinned && !btn.isRunning) {
        // 固定但未运行：启动
        ShellExecuteW(nullptr, L"open", btn.exePath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}

void TaskbarButtons::OnToolbarRightClick(int idx, POINT pt) {
    if (idx < 0 || idx >= (int)m_buttons.size()) return;
    auto& btn = m_buttons[idx];
    
    // 使用现代 OwnerDraw 菜单
    core::ModernMenu menu(m_hwnd, pt.x, pt.y, true);
    
    // 获取应用图标
    HICON hAppIcon = btn.hIcon;
    HICON hSmallIcon = nullptr;
    if (hAppIcon) {
        DuplicateIcon(GetModuleHandle(nullptr), hAppIcon);
    }
    
    if (btn.isRunning) {
        // 固定/取消固定（默认项加粗）
        core::MenuItem pinItem(1003, 
            btn.isPinned ? L"从任务栏取消固定" : L"固定到任务栏",
            hSmallIcon);
        pinItem.isDefault = true;
        menu.AddItem(pinItem);
        
        menu.AddSeparator();
        
        core::MenuItem closeItem(1001, L"关闭窗口", L"", hSmallIcon);
        menu.AddItem(closeItem);
        
        if (btn.groupId >= 0) {
            core::MenuItem closeAllItem(1002, L"关闭所有窗口", L"", hSmallIcon);
            menu.AddItem(closeAllItem);
        }
        
        menu.AddSeparator();
        
        core::MenuItem taskMgrItem(1004, L"任务管理器", L"Ctrl+Shift+Esc", hSmallIcon);
        menu.AddItem(taskMgrItem);
    } else if (btn.isPinned) {
        core::MenuItem unpinItem(1003, L"从任务栏取消固定", L"", hSmallIcon);
        unpinItem.isDefault = true;
        menu.AddItem(unpinItem);
    }
    
    int cmd = menu.TrackPopup();
    
    if (hSmallIcon) DestroyIcon(hSmallIcon);
    
    switch (cmd) {
    case 1001: PostMessage(btn.hwnd, WM_CLOSE, 0, 0); break;
    case 1002:
        PostMessage(btn.hwnd, WM_CLOSE, 0, 0);
        for (HWND h : btn.groupedHwnds) PostMessage(h, WM_CLOSE, 0, 0);
        break;
    case 1003:
        btn.isPinned = !btn.isPinned;
        if (!btn.isPinned) {
            m_appIdToPinnedIndex.erase(btn.appId);
        } else {
            m_appIdToPinnedIndex[btn.appId] = idx;
        }
        SavePinnedApps();
        RebuildToolbar();
        break;
    case 1004:
        ShellExecuteW(nullptr, L"open", L"taskmgr.exe", nullptr, nullptr, SW_SHOW);
        break;
    }
}

void TaskbarButtons::OnToolbarMouseMove(int idx) {
    if (idx < 0 || idx >= (int)m_buttons.size()) return;
    auto& btn = m_buttons[idx];
    
    if (btn.isRunning && btn.hwnd) {
        // 延迟显示缩略图
        if (m_thumbTimer) KillTimer(m_toolbar, m_thumbTimer);
        m_thumbTarget = btn.hwnd;
        m_thumbTimer = SetTimer(m_toolbar, 2, THUMB_DELAY, nullptr);
    } else {
        OnToolbarMouseLeave();
    }
}

void TaskbarButtons::OnToolbarMouseLeave() {
    if (m_thumbTimer) {
        KillTimer(m_toolbar, m_thumbTimer);
        m_thumbTimer = 0;
    }
    HideThumbnail();
}

// ──────────────────────────────────────────────
// 缩略图预览
// ──────────────────────────────────────────────
void TaskbarButtons::ShowThumbnail(HWND targetHwnd, int buttonIdx) {
    if (!targetHwnd) return;
    
    RECT btnRect;
    SendMessage(m_toolbar, TB_GETRECT, buttonIdx, (LPARAM)&btnRect);
    MapWindowPoints(m_toolbar, nullptr, (LPPOINT)&btnRect, 2);
    
    // 创建缩略图窗口
    if (!m_thumbWnd) {
        m_thumbWnd = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            L"Start11Clone_ThumbPreview", L"",
            WS_POPUP | WS_BORDER,
            0, 0, THUMB_SIZE, THUMB_SIZE,
            nullptr, nullptr, GetModuleHandle(nullptr), this);
    }
    
    // 计算位置（按钮上方居中）
    int x = btnRect.left + (btnRect.right - btnRect.left) / 2 - THUMB_SIZE / 2;
    int y = btnRect.top - THUMB_SIZE - 8;
    
    // 注册 DWM 缩略图
    HTHUMBNAIL hThumb = nullptr;
    HRESULT hr = DwmRegisterThumbnail(m_thumbWnd, targetHwnd, &hThumb);
    if (SUCCEEDED(hr) && hThumb) {
        m_thumbHandle = hThumb;
        DWM_THUMBNAIL_PROPERTIES props = { sizeof(props) };
        props.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY;
        props.rcDestination = { 0, 0, THUMB_SIZE, THUMB_SIZE };
        props.fVisible = TRUE;
        props.opacity = 255;
        DwmUpdateThumbnailProperties(hThumb, &props);
    }
    
    SetWindowPos(m_thumbWnd, HWND_TOPMOST, x, y, THUMB_SIZE, THUMB_SIZE, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    m_thumbTarget = targetHwnd;
}

void TaskbarButtons::HideThumbnail() {
    if (m_thumbWnd) {
        ShowWindow(m_thumbWnd, SW_HIDE);
    }
    // 注销缩略图
    if (m_thumbHandle) {
        DwmUnregisterThumbnail(m_thumbHandle);
        m_thumbHandle = nullptr;
    }
}

void TaskbarButtons::UpdateThumbnail() {
    // 定时器触发，可在此更新缩略图位置等
}

LRESULT CALLBACK TaskbarButtons::ThumbWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ──────────────────────────────────────────────
// 跳转列表 (ICustomDestinationList 真实实现)
// ──────────────────────────────────────────────
void TaskbarButtons::ShowJumpList(HWND targetHwnd, POINT pt) {
    m_jumpTargetHwnd = targetHwnd;
    
    if (m_useJumpLists && m_taskbarList.IsAvailable()) {
        // 尝试显示系统原生跳转列表（需要应用已注册 AppUserModelID）
        // 这里触发系统显示，实际列表由应用自身通过 ICustomDestinationList 设置
        // 我们只能为自家应用设置；外部应用靠它们自己注册
    }
    
    // 兜底：显示自定义右键菜单（包含任务栏特有操作）
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING, 2001, L"关闭窗口");
    AppendMenuW(hMenu, MF_STRING, 2002, L"固定到任务栏");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, 2003, L"任务管理器");
    
    int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, 
        pt.x, pt.y, 0, m_hwnd, nullptr);
    DestroyMenu(hMenu);
    
    auto& btn = m_buttons[FindButtonByHwnd(targetHwnd)];
    switch (cmd) {
    case 2001: PostMessage(targetHwnd, WM_CLOSE, 0, 0); break;
    case 2002: 
        btn.isPinned = true; 
        m_appIdToPinnedIndex[btn.appId] = FindButtonByHwnd(targetHwnd);
        SavePinnedApps(); 
        RebuildToolbar(); 
        break;
    case 2003: ShellExecuteW(nullptr, L"open", L"taskmgr.exe", nullptr, nullptr, SW_SHOW); break;
    }
}

void TaskbarButtons::BuildJumpList(HWND hwnd) {
    // 为自家应用/已知应用构建跳转列表
    // 需要在应用启动时或固定时调用一次
    // 这里演示为 Start11Clone 自身构建
    size_t idx = FindButtonByHwnd(hwnd);
    if (idx == (size_t)-1) return;
    
    auto& btn = m_buttons[idx];
    if (btn.appId.empty()) return;
    
    HRESULT hr = m_jumpList.Begin(btn.appId.c_str());
    if (FAILED(hr)) return;
    
    std::vector<taskbar::JumpItem> tasks;
    
    // 任务：关闭
    tasks.push_back({taskbar::JumpItem::Link, btn.exePath, L"", L"关闭", btn.exePath, 0, L"Tasks"});
    // 任务：固定/取消固定
    tasks.push_back({taskbar::JumpItem::Link, btn.exePath, L"", btn.isPinned ? L"取消固定" : L"固定到任务栏", btn.exePath, 0, L"Tasks"});
    // 分隔符
    m_jumpList.AddSeparator(L"Tasks");
    // 任务：新建窗口
    tasks.push_back({taskbar::JumpItem::Link, btn.exePath, L"", L"新建窗口", btn.exePath, 0, L"Tasks"});
    // 任务：以管理员运行
    tasks.push_back({taskbar::JumpItem::Link, btn.exePath, L"", L"以管理员身份运行", btn.exePath, 0, L"Tasks"});
    
    m_jumpList.AddTasks(tasks);
    m_jumpList.Commit();
}

// ──────────────────────────────────────────────
// 进度条 / 覆盖图标 / 缩略图工具栏
// ──────────────────────────────────────────────
void TaskbarButtons::SetButtonProgress(HWND hwnd, double progress, bool error) {
    // progress: 0.0-1.0, error=true 显示红色错误状态
    size_t idx = FindButtonByHwnd(hwnd);
    if (idx == (size_t)-1) return;
    
    if (progress < 0) {
        m_taskbarList.SetProgressState(hwnd, TBPF_NOPROGRESS);
    } else if (progress >= 1.0) {
        m_taskbarList.SetProgressState(hwnd, error ? TBPF_ERROR : TBPF_NORMAL);
        m_taskbarList.SetProgressValue(hwnd, 100, 100);
    } else if (error) {
        m_taskbarList.SetProgressState(hwnd, TBPF_ERROR);
        m_taskbarList.SetProgressValue(hwnd, (ULONGLONG)(progress * 100), 100);
    } else if (progress == 0) {
        m_taskbarList.SetProgressState(hwnd, TBPF_INDETERMINATE);
    } else {
        m_taskbarList.SetProgressState(hwnd, TBPF_NORMAL);
        m_taskbarList.SetProgressValue(hwnd, (ULONGLONG)(progress * 100), 100);
    }
}

void TaskbarButtons::SetButtonOverlayIcon(HWND hwnd, HICON icon, LPCWSTR desc) {
    size_t idx = FindButtonByHwnd(hwnd);
    if (idx == (size_t)-1) return;
    m_taskbarList.SetOverlayIcon(hwnd, icon, desc);
}

void TaskbarButtons::SetButtonThumbnailButtons(HWND hwnd, const std::vector<THUMBBUTTON>& buttons) {
    size_t idx = FindButtonByHwnd(hwnd);
    if (idx == (size_t)-1) return;
    
    std::vector<THUMBBUTTON> tb(buttons.begin(), buttons.end());
    m_taskbarList.ThumbBarAddButtons(hwnd, (UINT)tb.size(), tb.data());
}

void TaskbarButtons::UpdateButtonThumbnailButtons(HWND hwnd, const std::vector<THUMBBUTTON>& buttons) {
    size_t idx = FindButtonByHwnd(hwnd);
    if (idx == (size_t)-1) return;
    
    std::vector<THUMBBUTTON> tb(buttons.begin(), buttons.end());
    m_taskbarList.ThumbBarUpdateButtons(hwnd, (UINT)tb.size(), tb.data());
}

void TaskbarButtons::SetButtonThumbnailImageList(HWND hwnd, HIMAGELIST himl) {
    size_t idx = FindButtonByHwnd(hwnd);
    if (idx == (size_t)-1) return;
    m_taskbarList.ThumbBarSetImageList(hwnd, himl);
}

void TaskbarButtons::SetButtonThumbnailTooltip(HWND hwnd, LPCWSTR tip) {
    size_t idx = FindButtonByHwnd(hwnd);
    if (idx == (size_t)-1) return;
    m_taskbarList.SetThumbnailTooltip(hwnd, tip);
}

void TaskbarButtons::SetButtonTabProperties(HWND hwnd, STPFLAG flags) {
    size_t idx = FindButtonByHwnd(hwnd);
    if (idx == (size_t)-1) return;
    m_taskbarList.SetTabProperties(hwnd, flags);
}

void TaskbarButtons::ClearButtonProgress(HWND hwnd) {
    m_taskbarList.SetProgressState(hwnd, TBPF_NOPROGRESS);
}

// ──────────────────────────────────────────────
// 公共接口 - 窗口事件处理
// ──────────────────────────────────────────────
void TaskbarButtons::OnWindowCreated(HWND hwnd) {
    // 延迟一点让窗口初始化完成
    PostMessage(m_hwnd, WM_USER + 10, (WPARAM)hwnd, 0);
}

void TaskbarButtons::OnWindowDestroyed(HWND hwnd) {
    size_t idx = FindButtonByHwnd(hwnd);
    if (idx != (size_t)-1) {
        auto& btn = m_buttons[idx];
        if (btn.isPinned) {
            btn.isRunning = false;
            btn.hwnd = nullptr;
            btn.groupedHwnds.clear();
        } else {
            RemoveButton(idx);
        }
        GroupButtons();
        RebuildToolbar();
    }
}

void TaskbarButtons::OnWindowActivated(HWND hwnd) {
    // 更新所有按钮的激活状态
    for (auto& btn : m_buttons) {
        bool wasActive = btn.isActive;
        btn.isActive = (btn.hwnd == hwnd);
        if (wasActive != btn.isActive) {
            UpdateButtonState(FindButtonByHwnd(btn.hwnd));
        }
    }
}

void TaskbarButtons::OnTaskbarButtonCreated(HWND hwnd) {
    // 应用调用 SHAppBarMessage 或注册 TaskbarButtonCreated 消息时触发
    RefreshRunningWindows();
    GroupButtons();
    RebuildToolbar();
}

void TaskbarButtons::OnSettingsChanged() {
    RebuildToolbar();
}

void TaskbarButtons::OnDisplayChange() {
    RebuildToolbar();
}