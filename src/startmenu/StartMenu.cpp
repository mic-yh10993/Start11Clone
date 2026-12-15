#include "StartMenu.h"
#include "core/Util.h"
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <windowsx.h>
#include <powrprof.h>
#include <vector>
#include <algorithm>
#include <filesystem>

using namespace startmenu;
namespace fs = std::filesystem;

// ──────────────────────────────────────────────
// 构造/析构
// ──────────────────────────────────────────────
StartMenuWindow::StartMenuWindow(HMONITOR monitor, settings::SettingsManager* settings)
    : m_monitor(monitor), m_settings(settings), m_animStartTime(0), m_showSearchResults(false) {
    
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfo(monitor, &mi);
    m_rcWork = mi.rcWork;
    
    // 窗口类
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"Start11Clone_StartMenu";
    wc.hIcon = LoadIcon(wc.hInstance, MAKEINTRESOURCE(101));
    RegisterClassExW(&wc);
    
    CalculateLayout();
    
    // 分层窗口：支持透明度动画
    m_hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        wc.lpszClassName, L"", WS_POPUP,
        m_x, m_y, m_width, m_height,
        nullptr, nullptr, wc.hInstance, this);
    SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    
    // 初始完全透明
    SetLayeredWindowAttributes(m_hwnd, 0, 0, LWA_ALPHA);
    
    CreateControls();
    LoadApps();
    InitJumpList();
}

StartMenuWindow::~StartMenuWindow() {
    if (m_animTimer) KillTimer(m_hwnd, m_animTimer);
    if (m_hwnd) DestroyWindow(m_hwnd);
}

// ──────────────────────────────────────────────
// 布局计算
// ──────────────────────────────────────────────
void StartMenuWindow::CalculateLayout() {
    int screenH = m_rcWork.bottom - m_rcWork.top;
    
    m_width = 680;
    m_height = (int)(screenH * 0.72);
    if (m_height < 500) m_height = 500;
    if (m_height > 900) m_height = 900;
    
    m_x = m_rcWork.left + 24;  // 左边距 24px
    m_y = m_rcWork.bottom - m_height;
}

void StartMenuWindow::CreateControls() {
    // 搜索框
    m_searchEdit = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        16, 16, m_width - 32, 40,
        m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    SetWindowSubclass(m_searchEdit, SubclassProc, 1, reinterpret_cast<DWORD_PTR>(this));
    SendMessageW(m_searchEdit, EM_SETCUEBANNER, TRUE, (LPARAM)L"搜索应用、设置、文件...");
    HFONT hFont = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    SendMessageW(m_searchEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // 固定应用列表 (ListView 图标模式)
    m_pinnedList = CreateWindowExW(
        0, WC_LISTVIEWW, L"",
        WS_CHILD | WS_VISIBLE | LVS_ICON | LVS_SINGLESEL | LVS_AUTOARRANGE,
        16, 72, m_width - 32, 200,
        m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    ListView_SetExtendedListViewStyle(m_pinnedList, LVS_EX_DOUBLEBUFFER);
    SetWindowSubclass(m_pinnedList, SubclassProc, 2, reinterpret_cast<DWORD_PTR>(this));
    
    // 全部应用列表
    m_allAppsList = CreateWindowExW(
        0, WC_LISTVIEWW, L"",
        WS_CHILD | WS_VISIBLE | LVS_LIST | LVS_SINGLESEL,
        16, 288, m_width - 32, m_height - 360,
        m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    ListView_SetExtendedListViewStyle(m_allAppsList, LVS_EX_DOUBLEBUFFER);
    SetWindowSubclass(m_allAppsList, SubclassProc, 3, reinterpret_cast<DWORD_PTR>(this));
    
    // 搜索结果列表 (初始隐藏)
    m_searchResultsList = CreateWindowExW(
        0, WC_LISTVIEWW, L"",
        WS_CHILD | LVS_LIST | LVS_SINGLESEL,
        16, 72, m_width - 32, m_height - 140,
        m_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    ListView_SetExtendedListViewStyle(m_searchResultsList, LVS_EX_DOUBLEBUFFER);
    SetWindowSubclass(m_searchResultsList, SubclassProc, 6, reinterpret_cast<DWORD_PTR>(this));
    
    // 电源按钮
    m_powerButton = CreateWindowExW(
        0, L"BUTTON", L"\uE7E7 电源",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        16, m_height - 56, 120, 40,
        m_hwnd, (HMENU)1001, GetModuleHandle(nullptr), nullptr);
    SetWindowSubclass(m_powerButton, SubclassProc, 4, reinterpret_cast<DWORD_PTR>(this));
    
    // 用户按钮
    wchar_t username[256];
    DWORD len = 256;
    GetUserNameW(username, &len);
    m_userButton = CreateWindowExW(
        0, L"BUTTON", username,
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        m_width - 200, m_height - 56, 184, 40,
        m_hwnd, (HMENU)1002, GetModuleHandle(nullptr), nullptr);
    SetWindowSubclass(m_userButton, SubclassProc, 5, reinterpret_cast<DWORD_PTR>(this));
    
    // 图像列表
    HIMAGELIST hImgLarge = ImageList_Create(48, 48, ILC_COLOR32 | ILC_MASK, 16, 8);
    HIMAGELIST hImgSmall = ImageList_Create(24, 24, ILC_COLOR32 | ILC_MASK, 32, 16);
    HIMAGELIST hImgSearch = ImageList_Create(24, 24, ILC_COLOR32 | ILC_MASK, 32, 16);
    ListView_SetImageList(m_pinnedList, hImgLarge, LVSIL_NORMAL);
    ListView_SetImageList(m_allAppsList, hImgSmall, LVSIL_SMALL);
    ListView_SetImageList(m_searchResultsList, hImgSearch, LVSIL_SMALL);
}

// ──────────────────────────────────────────────
// 应用加载
// ──────────────────────────────────────────────
void StartMenuWindow::LoadApps() {
    LoadPinnedApps();
    LoadAllApps();
    LoadRecentApps();
    
    // 填充固定应用列表
    HIMAGELIST hImgLarge = ListView_GetImageList(m_pinnedList, LVSIL_NORMAL);
    for (size_t i = 0; i < m_pinnedApps.size(); ++i) {
        HICON hIcon = ExtractIcon(m_pinnedApps[i].iconPath.c_str(), m_pinnedApps[i].iconIndex, 48);
        int idx = ImageList_AddIcon(hImgLarge, hIcon);
        if (hIcon) DestroyIcon(hIcon);
        
        LVITEMW item = { 0 };
        item.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
        item.iItem = (int)i;
        item.pszText = const_cast<wchar_t*>(m_pinnedApps[i].name.c_str());
        item.iImage = idx;
        item.lParam = (LPARAM)i;
        ListView_InsertItem(m_pinnedList, &item);
    }
    
    // 填充全部应用列表（按字母分组）
    HIMAGELIST hImgSmall = ListView_GetImageList(m_allAppsList, LVSIL_SMALL);
    wchar_t lastGroup = 0;
    for (size_t i = 0; i < m_allApps.size(); ++i) {
        wchar_t firstChar = m_allApps[i].name.empty() ? L'#' : towupper(m_allApps[i].name[0]);
        if (firstChar != lastGroup) {
            LVGROUP grp = { sizeof(grp) };
            grp.mask = LVGF_HEADER | LVGF_GROUPID;
            grp.pszHeader = &firstChar;
            grp.cchHeader = 1;
            grp.iGroupId = firstChar;
            ListView_InsertGroup(m_allAppsList, -1, &grp);
            lastGroup = firstChar;
        }
        
        HICON hIcon = ExtractIcon(m_allApps[i].iconPath.c_str(), m_allApps[i].iconIndex, 24);
        int idx = ImageList_AddIcon(hImgSmall, hIcon);
        if (hIcon) DestroyIcon(hIcon);
        
        LVITEMW item = { 0 };
        item.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM | LVIF_GROUPID;
        item.iItem = (int)i;
        item.pszText = const_cast<wchar_t*>(m_allApps[i].name.c_str());
        item.iImage = idx;
        item.lParam = (LPARAM)i;
        item.iGroupId = firstChar;
        ListView_InsertItem(m_allAppsList, &item);
    }
}

void StartMenuWindow::LoadPinnedApps() {
    m_pinnedApps.clear();
    
    // 从注册表/INI 读取固定应用列表
    wchar_t buf[4096];
    DWORD size = sizeof(buf);
    HKEY hk;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Start11Clone\\Pinned", 0, KEY_READ, &hk) == ERROR_SUCCESS) {
        if (RegGetValueW(hk, nullptr, L"Apps", RRF_RT_REG_SZ, nullptr, buf, &size) == ERROR_SUCCESS) {
            // 解析分号分隔的路径列表
            wchar_t* ctx = nullptr;
            wchar_t* token = wcstok_s(buf, L";", &ctx);
            while (token) {
                AppItem item;
                item.path = token;
                item.isPinned = true;
                
                // 获取名称和图标
                SHFILEINFOW sfi = { 0 };
                SHGetFileInfoW(item.path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_DISPLAYNAME | SHGFI_ICON | SHGFI_LARGEICON);
                item.name = sfi.szDisplayName;
                if (sfi.hIcon) DestroyIcon(sfi.hIcon);
                
                m_pinnedApps.push_back(std::move(item));
                token = wcstok_s(nullptr, L";", &ctx);
            }
        }
        RegCloseKey(hk);
    }
    
    // 默认固定应用
    if (m_pinnedApps.empty()) {
        const wchar_t* defaults[] = {
            L"C:\\Windows\\System32\\cmd.exe",
            L"C:\\Windows\\System32\\notepad.exe",
            L"C:\\Windows\\System32\\calc.exe",
            L"C:\\Program Files\\Microsoft Office\\root\\Office16\\WINWORD.EXE",
            L"C:\\Program Files\\Microsoft Office\\root\\Office16\\EXCEL.EXE",
            L"C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe"
        };
        for (auto path : defaults) {
            if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) {
                AppItem item;
                item.path = path;
                item.isPinned = true;
                SHFILEINFOW sfi = { 0 };
                SHGetFileInfoW(path, 0, &sfi, sizeof(sfi), SHGFI_DISPLAYNAME | SHGFI_ICON | SHGFI_LARGEICON);
                item.name = sfi.szDisplayName;
                if (sfi.hIcon) DestroyIcon(sfi.hIcon);
                m_pinnedApps.push_back(std::move(item));
            }
        }
    }
}

void StartMenuWindow::LoadAllApps() {
    m_allApps.clear();
    
    // 启动菜单文件夹
    PWSTR startMenuPath = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_CommonStartMenu, 0, nullptr, &startMenuPath))) {
        // 遍历 .lnk 文件
        std::function<void(const fs::path&)> scanDir = [&](const fs::path& dir) {
                for (auto& entry : fs::directory_iterator(dir)) {
                    if (entry.is_directory()) {
                        scanDir(entry.path());
                    } else if (entry.path().extension() == L".lnk") {
                        AppItem item;
                        item.path = entry.path().wstring();
                        item.isPinned = false;
                        
                        IShellLinkW* psl = nullptr;
                        if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&psl)))) {
                            IPersistFile* ppf = nullptr;
                            if (SUCCEEDED(psl->QueryInterface(IID_PPV_ARGS(&ppf)))) {
                                if (SUCCEEDED(ppf->Load(item.path.c_str(), STGM_READ))) {
                                    wchar_t target[MAX_PATH];
                                    psl->GetPath(target, MAX_PATH, nullptr, SLGP_UNCPRIORITY);
                                    item.path = target;
                                }
                                ppf->Release();
                            }
                            psl->Release();
                        }
                        
                        SHFILEINFOW sfi = { 0 };
                        SHGetFileInfoW(item.path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_DISPLAYNAME | SHGFI_ICON | SHGFI_SMALLICON);
                        item.name = sfi.szDisplayName;
                        if (sfi.hIcon) DestroyIcon(sfi.hIcon);
                        
                        if (!item.name.empty()) m_allApps.push_back(std::move(item));
                    }
                }
        };
        
        scanDir(startMenuPath);
        CoTaskMemFree(startMenuPath);
    }
    
    // 用户启动菜单
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_StartMenu, 0, nullptr, &startMenuPath))) {
        // 使用相同的 scanDir lambda
            for (auto& entry : fs::directory_iterator(startMenuPath)) {
                if (entry.is_directory()) {
                    // 递归扫描
                    std::function<void(const fs::path&)> scanDir2 = [&](const fs::path& dir) {
                            for (auto& e : fs::directory_iterator(dir)) {
                                if (e.is_directory()) {
                                    scanDir2(e.path());
                                } else if (e.path().extension() == L".lnk") {
                                    AppItem item;
                                    item.path = e.path().wstring();
                                    item.isPinned = false;
                                    
                                    IShellLinkW* psl = nullptr;
                                    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&psl)))) {
                                        IPersistFile* ppf = nullptr;
                                        if (SUCCEEDED(psl->QueryInterface(IID_PPV_ARGS(&ppf)))) {
                                            if (SUCCEEDED(ppf->Load(item.path.c_str(), STGM_READ))) {
                                                wchar_t target[MAX_PATH];
                                                psl->GetPath(target, MAX_PATH, nullptr, SLGP_UNCPRIORITY);
                                                item.path = target;
                                            }
                                            ppf->Release();
                                        }
                                        psl->Release();
                                    }
                                    
                                    SHFILEINFOW sfi = { 0 };
                                    SHGetFileInfoW(item.path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_DISPLAYNAME | SHGFI_ICON | SHGFI_SMALLICON);
                                    item.name = sfi.szDisplayName;
                                    if (sfi.hIcon) DestroyIcon(sfi.hIcon);
                                    
                                    if (!item.name.empty()) m_allApps.push_back(std::move(item));
                                }
                            }

                    };
                    scanDir2(entry.path());
                } else if (entry.path().extension() == L".lnk") {
                    AppItem item;
                    item.path = entry.path().wstring();
                    item.isPinned = false;
                    
                    IShellLinkW* psl = nullptr;
                    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&psl)))) {
                        IPersistFile* ppf = nullptr;
                        if (SUCCEEDED(psl->QueryInterface(IID_PPV_ARGS(&ppf)))) {
                            if (SUCCEEDED(ppf->Load(item.path.c_str(), STGM_READ))) {
                                wchar_t target[MAX_PATH];
                                psl->GetPath(target, MAX_PATH, nullptr, SLGP_UNCPRIORITY);
                                item.path = target;
                            }
                            ppf->Release();
                        }
                        psl->Release();
                    }
                    
                    SHFILEINFOW sfi = { 0 };
                    SHGetFileInfoW(item.path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_DISPLAYNAME | SHGFI_ICON | SHGFI_SMALLICON);
                    item.name = sfi.szDisplayName;
                    if (sfi.hIcon) DestroyIcon(sfi.hIcon);
                    
                    if (!item.name.empty()) m_allApps.push_back(std::move(item));
                }
            }
        CoTaskMemFree(startMenuPath);
    }
    
    // 按名称排序
    std::sort(m_allApps.begin(), m_allApps.end(),
        [](const AppItem& a, const AppItem& b) {
            return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
        });
}

void StartMenuWindow::LoadRecentApps() {
    m_recentApps.clear();
    // 最近使用 - 从 Recent 文件夹读取
    PWSTR recentPath = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Recent, 0, nullptr, &recentPath))) {
            std::vector<std::pair<fs::file_time_type, fs::path>> files;
            for (auto& entry : fs::directory_iterator(recentPath)) {
                if (!entry.is_directory()) {
                    files.emplace_back(entry.last_write_time(), entry.path());
                }
            }
            std::sort(files.begin(), files.end(),
                [](auto& a, auto& b) { return a.first > b.first; });
            
            for (size_t i = 0; i < std::min<size_t>(files.size(), 10); ++i) {
                AppItem item;
                item.path = files[i].second.wstring();
                SHFILEINFOW sfi = { 0 };
                SHGetFileInfoW(item.path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_DISPLAYNAME | SHGFI_ICON | SHGFI_SMALLICON);
                item.name = sfi.szDisplayName;
                if (sfi.hIcon) DestroyIcon(sfi.hIcon);
                if (!item.name.empty()) m_recentApps.push_back(std::move(item));
            }
        CoTaskMemFree(recentPath);
    }
}

void StartMenuWindow::SavePinnedApps() {
    HKEY hk;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Start11Clone\\Pinned", 0, nullptr, 0, KEY_WRITE, nullptr, &hk, nullptr) == ERROR_SUCCESS) {
        std::wstring data;
        for (auto& app : m_pinnedApps) {
            if (!data.empty()) data += L";";
            data += app.path;
        }
        RegSetKeyValueW(hk, nullptr, L"Apps", REG_SZ, data.c_str(), (DWORD)(data.size() * sizeof(wchar_t) + 2));
        RegCloseKey(hk);
    }
}

// ──────────────────────────────────────────────
// 显示/隐藏动画
// ──────────────────────────────────────────────
void StartMenuWindow::Show() {
    if (m_visible || m_animating) return;
    m_visible = true;
    m_animating = true;
    m_animStart = 0;
    m_animTarget = 255;
    m_animStartTime = GetTickCount();
    
    ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);
    SetForegroundWindow(m_hwnd);
    SetFocus(m_searchEdit);
    
    StartAnimation(true);
}

void StartMenuWindow::Hide() {
    if (!m_visible || m_animating) return;
    m_animating = true;
    m_animStart = 255;
    m_animTarget = 0;
    m_animStartTime = GetTickCount();
    
    StartAnimation(false);
}

void StartMenuWindow::StartAnimation(bool show) {
    if (m_animTimer) KillTimer(m_hwnd, m_animTimer);
    
    int duration = m_settings ? m_settings->Get().animationSpeed : ANIM_DURATION;
    int steps = 10;
    UINT interval = duration / steps;
    
    m_animTimer = SetTimer(m_hwnd, 1, interval, nullptr);
    
    // 初始位置偏移
    if (show) {
        UpdatePosition(20);  // 从下方 20px 开始
        UpdateLayeredAlpha(0);
    }
}

void StartMenuWindow::AnimationStep() {
    if (!m_animTimer) return;
    
    int elapsed = GetTickCount() - m_animStartTime;
    int duration = m_settings ? m_settings->Get().animationSpeed : ANIM_DURATION;
    float progress = std::min(1.0f, (float)elapsed / duration);
    
    // 缓动函数
    float eased = 1.0f - (1.0f - progress) * (1.0f - progress);  // ease-out quad
    
    byte alpha = (byte)(m_animStart + (m_animTarget - m_animStart) * eased);
    int yOffset = (int)(20 * (1.0f - eased));
    
    UpdateLayeredAlpha(alpha);
    UpdatePosition(yOffset);
    
    if (progress >= 1.0f) {
        KillTimer(m_hwnd, m_animTimer);
        m_animTimer = 0;
        m_animating = false;
        
        if (m_animTarget == 0) {
            m_visible = false;
            ShowWindow(m_hwnd, SW_HIDE);
            if (m_onClose) m_onClose();
        }
    }
}

void StartMenuWindow::UpdateLayeredAlpha(byte alpha) {
    SetLayeredWindowAttributes(m_hwnd, 0, alpha, LWA_ALPHA);
}

void StartMenuWindow::UpdatePosition(int yOffset) {
    SetWindowPos(m_hwnd, nullptr, m_x, m_y + yOffset, 0, 0,
        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

// ──────────────────────────────────────────────
// 绘制
// ──────────────────────────────────────────────
void StartMenuWindow::OnPaint(HDC hdc) {
    RECT rcClient;
    GetClientRect(m_hwnd, &rcClient);
    
    // 双缓冲
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, rcClient.right, rcClient.bottom);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);
    
    DrawBackground(memDC, rcClient);
    DrawSearchBox(memDC, rcClient);
    if (m_showSearchResults) {
        DrawSearchResults(memDC, rcClient);
    } else {
        DrawPinnedSection(memDC, rcClient);
        DrawAllAppsSection(memDC, rcClient);
        DrawRecentSection(memDC, rcClient);
    }
    DrawPowerUserSection(memDC, rcClient);
    
    BitBlt(hdc, 0, 0, rcClient.right, rcClient.bottom, memDC, 0, 0, SRCCOPY);
    
    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}

void StartMenuWindow::DrawBackground(HDC hdc, RECT& rc) {
    // Mica/亚克力效果背景 - 这里用纯色模拟
    HBRUSH brush = CreateSolidBrush(RGB(32, 32, 32));  // 深色模式
    FillRect(hdc, &rc, brush);
    DeleteObject(brush);
    
    // 圆角矩形路径裁剪
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(60, 60, 60));
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    
    int radius = m_settings ? m_settings->Get().cornerRadius : 8;
    RoundRect(hdc, 0, 0, rc.right, rc.bottom, radius * 2, radius * 2);
    
    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBrush);
    DeleteObject(pen);
}

void StartMenuWindow::DrawSearchBox(HDC hdc, RECT& rc) {
    RECT searchRc = { 16, 16, rc.right - 16, 56 };
    HBRUSH brush = CreateSolidBrush(RGB(45, 45, 45));
    FillRect(hdc, &searchRc, brush);
    DeleteObject(brush);
    
    // 搜索图标
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(180, 180, 180));
    HFONT hFont = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe MDL2 Assets");
    HFONT oldFont = (HFONT)SelectObject(hdc, hFont);
    TextOutW(hdc, 24, 22, L"\uE721", 1);  // 搜索图标
    SelectObject(hdc, oldFont);
    DeleteObject(hFont);
}

void StartMenuWindow::DrawPinnedSection(HDC hdc, RECT& rc) {
    // 标题
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));
    HFONT hFont = CreateFontW(-16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HFONT oldFont = (HFONT)SelectObject(hdc, hFont);
    TextOutW(hdc, 20, 72, L"固定", 2);
    SelectObject(hdc, oldFont);
    DeleteObject(hFont);
}

void StartMenuWindow::DrawAllAppsSection(HDC hdc, RECT& rc) {
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));
    HFONT hFont = CreateFontW(-16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HFONT oldFont = (HFONT)SelectObject(hdc, hFont);
    TextOutW(hdc, 20, 288, L"所有应用", 4);
    SelectObject(hdc, oldFont);
    DeleteObject(hFont);
}

void StartMenuWindow::DrawRecentSection(HDC hdc, RECT& rc) {
    // 推荐/最近区域
}

void StartMenuWindow::DrawPowerUserSection(HDC hdc, RECT& rc) {
    // 底部分隔线
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(60, 60, 60));
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, 16, rc.bottom - 64, nullptr);
    LineTo(hdc, rc.right - 16, rc.bottom - 64);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

// ──────────────────────────────────────────────
// 键盘导航
// ──────────────────────────────────────────────
void StartMenuWindow::OnKeyDown(WPARAM vk) {
    switch (vk) {
    case VK_ESCAPE:
        Hide();
        break;
    case VK_UP:
        NavigateUp();
        break;
    case VK_DOWN:
        NavigateDown();
        break;
    case VK_LEFT:
        NavigateLeft();
        break;
    case VK_RIGHT:
        NavigateRight();
        break;
    case VK_RETURN:
        ActivateFocused();
        break;
    case VK_TAB:
        // 在区域间切换焦点
        m_focusSection = (m_focusSection + 1) % 4;
        m_focusedIndex = -1;
        InvalidateRect(m_hwnd, nullptr, TRUE);
        break;
    }
}

void StartMenuWindow::NavigateUp() {
    if (m_focusSection == 0) { // 固定区域
        if (m_focusedIndex >= 6) m_focusedIndex -= 6;
        else if (m_focusedIndex >= 0) m_focusedIndex = -1;
    } else if (m_focusSection == 1) { // 全部应用
        int idx = ListView_GetNextItem(m_allAppsList, -1, LVNI_SELECTED);
        if (idx > 0) ListView_SetItemState(m_allAppsList, idx - 1, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    } else if (m_focusSection == 4) { // 搜索结果
        int idx = ListView_GetNextItem(m_searchResultsList, -1, LVNI_SELECTED);
        if (idx > 0) ListView_SetItemState(m_searchResultsList, idx - 1, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }
    InvalidateRect(m_hwnd, nullptr, TRUE);
}

void StartMenuWindow::NavigateDown() {
    if (m_focusSection == 0) {
        if (m_focusedIndex == -1) m_focusedIndex = 0;
        else if (m_focusedIndex + 6 < (int)m_pinnedApps.size()) m_focusedIndex += 6;
    } else if (m_focusSection == 1) {
        int idx = ListView_GetNextItem(m_allAppsList, -1, LVNI_SELECTED);
        if (idx < (int)m_allApps.size() - 1) ListView_SetItemState(m_allAppsList, idx + 1, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    } else if (m_focusSection == 4) {
        int idx = ListView_GetNextItem(m_searchResultsList, -1, LVNI_SELECTED);
        if (idx < (int)m_searchResults.size() - 1) ListView_SetItemState(m_searchResultsList, idx + 1, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }
    InvalidateRect(m_hwnd, nullptr, TRUE);
}

void StartMenuWindow::NavigateLeft() {
    if (m_focusSection == 0 && m_focusedIndex > 0) {
        m_focusedIndex--;
        InvalidateRect(m_hwnd, nullptr, TRUE);
    }
}

void StartMenuWindow::NavigateRight() {
    if (m_focusSection == 0 && m_focusedIndex + 1 < (int)m_pinnedApps.size()) {
        m_focusedIndex++;
        InvalidateRect(m_hwnd, nullptr, TRUE);
    }
}

void StartMenuWindow::ActivateFocused() {
    if (m_focusSection == 0 && m_focusedIndex >= 0 && m_focusedIndex < (int)m_pinnedApps.size()) {
        ExecuteApp(m_pinnedApps[m_focusedIndex]);
        AddToRecentApps(m_pinnedApps[m_focusedIndex]);
    } else if (m_focusSection == 1) {
        int idx = ListView_GetNextItem(m_allAppsList, -1, LVNI_SELECTED);
        if (idx >= 0 && idx < (int)m_allApps.size()) {
            ExecuteApp(m_allApps[idx]);
            AddToRecentApps(m_allApps[idx]);
        }
    } else if (m_focusSection == 4) {
        int idx = ListView_GetNextItem(m_searchResultsList, -1, LVNI_SELECTED);
        if (idx >= 0 && idx < (int)m_searchResults.size()) {
            ExecuteApp(m_searchResults[idx]);
            AddToRecentApps(m_searchResults[idx]);
        }
    }
    Hide();
}

// ──────────────────────────────────────────────
// 电源/用户菜单 (真实实现)
// ──────────────────────────────────────────────
void StartMenuWindow::ShowPowerMenu() {
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING, 2001, L"\uE7E7 睡眠");
    AppendMenuW(hMenu, MF_STRING, 2002, L"\uE7E7 关机");
    AppendMenuW(hMenu, MF_STRING, 2003, L"\uE777 重启");
    AppendMenuW(hMenu, MF_STRING, 2004, L"\uE777 休眠");
    
    RECT rc;
    GetWindowRect(m_powerButton, &rc);
    int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON,
        rc.left, rc.bottom, 0, m_hwnd, nullptr);
    DestroyMenu(hMenu);
    
    switch (cmd) {
    case 2001: // 睡眠
        SetSuspendState(FALSE, TRUE, FALSE);
        break;
    case 2002: // 关机
        ExitWindowsEx(EWX_SHUTDOWN | EWX_FORCEIFHUNG, SHTDN_REASON_MAJOR_OTHER);
        break;
    case 2003: // 重启
        ExitWindowsEx(EWX_REBOOT | EWX_FORCEIFHUNG, SHTDN_REASON_MAJOR_OTHER);
        break;
    case 2004: // 休眠
        SetSuspendState(TRUE, TRUE, FALSE);
        break;
    }
    Hide(); // 操作后隐藏开始菜单
}

void StartMenuWindow::ShowUserMenu() {
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING, 2011, L"\uE713 账户设置");
    AppendMenuW(hMenu, MF_STRING, 2012, L"\uE713 锁定");
    AppendMenuW(hMenu, MF_STRING, 2013, L"\uE713 登出");
    AppendMenuW(hMenu, MF_STRING, 2014, L"\uE713 切换用户");
    
    RECT rc;
    GetWindowRect(m_userButton, &rc);
    int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON,
        rc.left, rc.bottom, 0, m_hwnd, nullptr);
    DestroyMenu(hMenu);
    
    switch (cmd) {
    case 2011: // 账户设置
        ShellExecuteW(nullptr, L"open", L"ms-settings:accounts", nullptr, nullptr, SW_SHOWNORMAL);
        break;
    case 2012: // 锁定
        LockWorkStation();
        break;
    case 2013: // 登出
        ExitWindowsEx(EWX_LOGOFF | EWX_FORCEIFHUNG, SHTDN_REASON_MAJOR_OTHER);
        break;
    case 2014: // 切换用户
        LockWorkStation(); // Win+L 切换用户
        break;
    }
    Hide(); // 操作后隐藏开始菜单
}

// ──────────────────────────────────────────────
// 执行应用
// ──────────────────────────────────────────────
void StartMenuWindow::ExecuteApp(const AppItem& app) {
    SHELLEXECUTEINFOW sei = { sizeof(sei) };
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpFile = app.path.c_str();
    sei.lpParameters = app.args.empty() ? nullptr : app.args.c_str();
    sei.nShow = SW_SHOWNORMAL;
    ShellExecuteExW(&sei);
}

void StartMenuWindow::PinApp(const AppItem& app) {
    // 添加到固定列表
    m_pinnedApps.push_back(app);
    SavePinnedApps();
    ReloadApps();
}

void StartMenuWindow::UnpinApp(const AppItem& app) {
    auto it = std::find_if(m_pinnedApps.begin(), m_pinnedApps.end(),
        [&](const AppItem& a) { return _wcsicmp(a.path.c_str(), app.path.c_str()) == 0; });
    if (it != m_pinnedApps.end()) {
        m_pinnedApps.erase(it);
        SavePinnedApps();
        ReloadApps();
    }
}

// ──────────────────────────────────────────────
// 图标提取
// ──────────────────────────────────────────────
HICON StartMenuWindow::ExtractIcon(const wchar_t* path, int index, int size) {
    HICON hIcon = nullptr;
    if (size >= 48) {
        ExtractIconExW(path, index, &hIcon, nullptr, 1);
    } else {
        ExtractIconExW(path, index, nullptr, &hIcon, 1);
    }
    return hIcon;
}

// ──────────────────────────────────────────────
// 搜索功能
// ──────────────────────────────────────────────
void StartMenuWindow::OnSearchTextChanged() {
    wchar_t buf[256];
    GetWindowTextW(m_searchEdit, buf, 256);
    m_searchQuery = buf;
    PerformSearch(m_searchQuery);
}

void StartMenuWindow::PerformSearch(const std::wstring& query) {
    if (query.empty()) {
        // 空查询：隐藏搜索结果，显示原始列表
        m_showSearchResults = false;
        ShowWindow(m_searchResultsList, SW_HIDE);
        ShowWindow(m_pinnedList, SW_SHOW);
        ShowWindow(m_allAppsList, SW_SHOW);
        m_focusSection = 0;
        m_focusedIndex = -1;
        InvalidateRect(m_hwnd, nullptr, TRUE);
        return;
    }
    
    m_searchResults.clear();
    FilterApps(query, m_searchResults);
    
    // 填充搜索结果列表
    ListView_DeleteAllItems(m_searchResultsList);
    HIMAGELIST hImgSearch = ListView_GetImageList(m_searchResultsList, LVSIL_SMALL);
    ImageList_Remove(hImgSearch, -1);
    
    for (size_t i = 0; i < m_searchResults.size(); ++i) {
        HICON hIcon = ExtractIcon(m_searchResults[i].path.c_str(), m_searchResults[i].iconIndex, 24);
        int idx = ImageList_AddIcon(hImgSearch, hIcon);
        if (hIcon) DestroyIcon(hIcon);
        
        LVITEMW item = { 0 };
        item.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
        item.iItem = (int)i;
        item.pszText = const_cast<wchar_t*>(m_searchResults[i].name.c_str());
        item.iImage = idx;
        item.lParam = (LPARAM)i;
        ListView_InsertItem(m_searchResultsList, &item);
    }
    
    // 显示搜索结果，隐藏原始列表
    m_showSearchResults = true;
    ShowWindow(m_pinnedList, SW_HIDE);
    ShowWindow(m_allAppsList, SW_HIDE);
    ShowWindow(m_searchResultsList, SW_SHOW);
    m_focusSection = 4; // search results
    m_focusedIndex = m_searchResults.empty() ? -1 : 0;
    if (m_focusedIndex >= 0) {
        ListView_SetItemState(m_searchResultsList, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }
    InvalidateRect(m_hwnd, nullptr, TRUE);
}

void StartMenuWindow::FilterApps(const std::wstring& query, std::vector<AppItem>& results) {
    std::wstring lowerQuery = query;
    std::transform(lowerQuery.begin(), lowerQuery.end(), lowerQuery.begin(), ::towlower);
    
    // 搜索固定应用
    for (const auto& app : m_pinnedApps) {
        std::wstring lowerName = app.name;
        std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::towlower);
        if (lowerName.find(lowerQuery) != std::wstring::npos) {
            results.push_back(app);
        }
    }
    
    // 搜索所有应用
    for (const auto& app : m_allApps) {
        std::wstring lowerName = app.name;
        std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::towlower);
        if (lowerName.find(lowerQuery) != std::wstring::npos) {
            bool found = false;
            for (const auto& r : results) {
                if (_wcsicmp(r.path.c_str(), app.path.c_str()) == 0) {
                    found = true;
                    break;
                }
            }
            if (!found) results.push_back(app);
        }
    }
    
    // 搜索设置
    SearchSettings(lowerQuery, results);
    
    // 搜索文件
    SearchFiles(lowerQuery, results);
    
    // 限制结果数量
    if (results.size() > 20) results.resize(20);
}

// 搜索 Windows 设置
void StartMenuWindow::SearchSettings(const std::wstring& lowerQuery, std::vector<AppItem>& results) {
    static const struct { const wchar_t* uri; const wchar_t* name; const wchar_t* icon; } settings[] = {
        { L"ms-settings:display", L"显示设置", L"systemsettings.dll" },
        { L"ms-settings:sound", L"声音设置", L"systemsettings.dll" },
        { L"ms-settings:notifications", L"通知设置", L"systemsettings.dll" },
        { L"ms-settings:appsfeatures", L"应用和功能", L"systemsettings.dll" },
        { L"ms-settings:defaultapps", L"默认应用", L"systemsettings.dll" },
        { L"ms-settings:personalization-background", L"个性化 - 背景", L"systemsettings.dll" },
        { L"ms-settings:personalization-colors", L"个性化 - 颜色", L"systemsettings.dll" },
        { L"ms-settings:personalization-lockscreen", L"个性化 - 锁屏", L"systemsettings.dll" },
        { L"ms-settings:personalization-start", L"个性化 - 开始", L"systemsettings.dll" },
        { L"ms-settings:personalization-taskbar", L"个性化 - 任务栏", L"systemsettings.dll" },
        { L"ms-settings:accounts", L"账户设置", L"systemsettings.dll" },
        { L"ms-settings:signinoptions", L"登录选项", L"systemsettings.dll" },
        { L"ms-settings:network", L"网络和 Internet", L"systemsettings.dll" },
        { L"ms-settings:bluetooth", L"蓝牙和设备", L"systemsettings.dll" },
        { L"ms-settings:windowsupdate", L"Windows 更新", L"systemsettings.dll" },
        { L"ms-settings:recovery", L"恢复", L"systemsettings.dll" },
        { L"ms-settings:troubleshoot", L"疑难解答", L"systemsettings.dll" },
        { L"ms-settings:privacy", L"隐私和安全性", L"systemsettings.dll" },
        { L"ms-settings:gaming", L"游戏", L"systemsettings.dll" },
        { L"ms-settings:easeofaccess", L"轻松使用", L"systemsettings.dll" },
    };
    
    for (const auto& s : settings) {
        std::wstring lowerName = s.name;
        std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::towlower);
        if (lowerName.find(lowerQuery) != std::wstring::npos) {
            AppItem item;
            item.name = s.name;
            item.path = s.uri;
            item.iconPath = s.icon;
            item.iconIndex = 0;
            results.push_back(item);
        }
    }
}

// 简单文件搜索（文档、图片、下载文件夹）
void StartMenuWindow::SearchFiles(const std::wstring& lowerQuery, std::vector<AppItem>& results) {
    if (lowerQuery.size() < 2) return; // 至少 2 字符才搜索文件
    
    wchar_t userProfile[MAX_PATH];
    if (GetEnvironmentVariableW(L"USERPROFILE", userProfile, MAX_PATH) == 0) return;
    
    std::vector<std::wstring> searchDirs = {
        std::wstring(userProfile) + L"\\Documents",
        std::wstring(userProfile) + L"\\Desktop",
        std::wstring(userProfile) + L"\\Downloads",
        std::wstring(userProfile) + L"\\Pictures",
        std::wstring(userProfile) + L"\\Videos",
        std::wstring(userProfile) + L"\\Music",
    };
    
    for (const auto& dir : searchDirs) {
        WIN32_FIND_DATAW fd;
        std::wstring pattern = dir + L"\\*";
        HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
        if (hFind == INVALID_HANDLE_VALUE) continue;
        
        int count = 0;
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            
            std::wstring fileName = fd.cFileName;
            std::wstring lowerName = fileName;
            std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::towlower);
            
            if (lowerName.find(lowerQuery) != std::wstring::npos) {
                AppItem item;
                item.name = fileName;
                item.path = dir + L"\\" + fileName;
                item.iconPath = item.path;
                item.iconIndex = 0;
                results.push_back(item);
                if (++count >= 5) break; // 每个目录最多 5 个
            }
        } while (FindNextFileW(hFind, &fd) && count < 5);
        
        FindClose(hFind);
        if (results.size() >= 20) break;
    }
}

void StartMenuWindow::DrawSearchResults(HDC hdc, RECT& rc) {
    if (!m_showSearchResults) return;
    
    // 标题
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));
    HFONT hFont = CreateFontW(-16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HFONT oldFont = (HFONT)SelectObject(hdc, hFont);
    wchar_t title[64];
    swprintf_s(title, L"搜索结果 (%zu)", m_searchResults.size());
    TextOutW(hdc, 20, 72, title, (int)wcslen(title));
    SelectObject(hdc, oldFont);
    DeleteObject(hFont);
}

// ──────────────────────────────────────────────
// 跳转列表
// ──────────────────────────────────────────────
void StartMenuWindow::InitJumpList() {
    // 预留：ICustomDestinationList 初始化
    // 实际实现需要 COM 初始化和完整的跳转列表管理
}

void StartMenuWindow::UpdateJumpList(const std::wstring& appPath, const std::vector<JumpTask>& tasks) {
    // 预留：更新应用的跳转列表
}

void StartMenuWindow::AddToRecentApps(const AppItem& app) {
    // 添加到最近使用列表（最多 10 个）
    auto it = std::find_if(m_recentApps.begin(), m_recentApps.end(),
        [&](const AppItem& a) { return _wcsicmp(a.path.c_str(), app.path.c_str()) == 0; });
    if (it != m_recentApps.end()) {
        m_recentApps.erase(it);
    }
    m_recentApps.insert(m_recentApps.begin(), app);
    if (m_recentApps.size() > 10) m_recentApps.resize(10);
}

// ──────────────────────────────────────────────
// Shell 右键菜单
// ──────────────────────────────────────────────
void StartMenuWindow::ShowShellContextMenu(const AppItem& app, POINT pt) {
    // 使用 IContextMenu 显示 Shell 扩展菜单
    PIDLIST_ABSOLUTE pidl = nullptr;
    HRESULT hr = SHParseDisplayName(app.path.c_str(), nullptr, &pidl, 0, nullptr);
    if (FAILED(hr) || !pidl) return;
    
    IShellFolder* pDesktop = nullptr;
    hr = SHGetDesktopFolder(&pDesktop);
    if (FAILED(hr)) {
        ILFree(pidl);
        return;
    }
    
    IShellFolder* pFolder = nullptr;
    LPCITEMIDLIST pidlRelative = nullptr;
    hr = pDesktop->BindToObject(pidl, nullptr, IID_PPV_ARGS(&pFolder));
    if (FAILED(hr)) {
        pDesktop->Release();
        ILFree(pidl);
        return;
    }
    
    IContextMenu* pContextMenu = nullptr;
    UINT rgfReserved = 0;
    hr = pFolder->GetUIObjectOf(m_hwnd, 1, &pidlRelative, IID_IContextMenu, &rgfReserved, (void**)&pContextMenu);
    if (SUCCEEDED(hr) && pContextMenu) {
        HMENU hMenu = CreatePopupMenu();
        pContextMenu->QueryContextMenu(hMenu, 0, 4000, 5000, CMF_NORMAL | CMF_EXPLORE);
        
        int cmd = TrackPopupMenu(hMenu, TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD,
            pt.x, pt.y, 0, m_hwnd, nullptr);
        
        if (cmd > 0) {
            CMINVOKECOMMANDINFOEX ici = { sizeof(ici) };
            ici.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE;
            ici.hwnd = m_hwnd;
            ici.lpVerb = MAKEINTRESOURCEA(cmd - 4000);
            ici.lpVerbW = MAKEINTRESOURCEW(cmd - 4000);
            ici.nShow = SW_SHOWNORMAL;
            ici.ptInvoke = pt;
            pContextMenu->InvokeCommand((LPCMINVOKECOMMANDINFO)&ici);
        }
        
        DestroyMenu(hMenu);
        pContextMenu->Release();
    }
    
    pFolder->Release();
    pDesktop->Release();
    ILFree(pidl);
}

// ──────────────────────────────────────────────
// 窗口过程
// ──────────────────────────────────────────────
LRESULT CALLBACK StartMenuWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    
    auto* self = reinterpret_cast<StartMenuWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);
    
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        self->OnPaint(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_KEYDOWN:
        self->OnKeyDown(wp);
        return 0;
    case WM_MOUSEMOVE:
        self->OnMouseMove(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        return 0;
    case WM_LBUTTONDOWN:
        self->OnLButtonDown(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        return 0;
    case WM_LBUTTONUP:
        self->OnLButtonUp(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        return 0;
    case WM_TIMER:
        self->OnTimer((UINT_PTR)wp);
        return 0;
    case WM_KILLFOCUS:
    case WM_NCACTIVATE:
        // 失去焦点时隐藏（延迟一点避免点击子控件触发）
        SetTimer(hwnd, 2, 200, nullptr);
        return 0;
    case WM_DISPLAYCHANGE:
        self->OnDisplayChange();
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        
        if (id == 1001) self->ShowPowerMenu();
        else if (id == 1002) self->ShowUserMenu();
        else if (id == 2001) { SetSuspendState(FALSE, TRUE, FALSE); self->Hide(); }
        else if (id == 2002) { ExitWindowsEx(EWX_SHUTDOWN | EWX_FORCE, 0); self->Hide(); }
        else if (id == 2003) { ExitWindowsEx(EWX_REBOOT | EWX_FORCE, 0); self->Hide(); }
        else if (id == 2011) { /* 设置 */ }
        else if (id == 2012) { LockWorkStation(); self->Hide(); }
        else if (id == 2013) { ExitWindowsEx(EWX_LOGOFF, 0); self->Hide(); }
        // 搜索框文本改变
        else if (code == EN_CHANGE && (HWND)lp == self->m_searchEdit) {
            self->OnSearchTextChanged();
        }
        // 固定/取消固定菜单命令
        else if (id == 3001) { // 取消固定
            int idx = ListView_GetNextItem(self->m_pinnedList, -1, LVNI_SELECTED);
            if (idx >= 0 && idx < (int)self->m_pinnedApps.size()) {
                self->UnpinApp(self->m_pinnedApps[idx]);
            }
        }
        else if (id == 3002) { // 固定
            int idx = ListView_GetNextItem(self->m_allAppsList, -1, LVNI_SELECTED);
            if (idx >= 0 && idx < (int)self->m_allApps.size()) {
                self->PinApp(self->m_allApps[idx]);
            }
        }
        return 0;
    }
    case WM_NOTIFY: {
        LPNMHDR nmhdr = (LPNMHDR)lp;
        if (nmhdr->code == NM_DBLCLK) {
            if (nmhdr->hwndFrom == self->m_pinnedList) {
                int idx = ListView_GetNextItem(self->m_pinnedList, -1, LVNI_SELECTED);
                if (idx >= 0 && idx < (int)self->m_pinnedApps.size()) {
                    self->ExecuteApp(self->m_pinnedApps[idx]);
                    self->AddToRecentApps(self->m_pinnedApps[idx]);
                    self->Hide();
                }
            } else if (nmhdr->hwndFrom == self->m_allAppsList) {
                int idx = ListView_GetNextItem(self->m_allAppsList, -1, LVNI_SELECTED);
                if (idx >= 0 && idx < (int)self->m_allApps.size()) {
                    self->ExecuteApp(self->m_allApps[idx]);
                    self->AddToRecentApps(self->m_allApps[idx]);
                    self->Hide();
                }
            } else if (nmhdr->hwndFrom == self->m_searchResultsList) {
                int idx = ListView_GetNextItem(self->m_searchResultsList, -1, LVNI_SELECTED);
                if (idx >= 0 && idx < (int)self->m_searchResults.size()) {
                    self->ExecuteApp(self->m_searchResults[idx]);
                    self->AddToRecentApps(self->m_searchResults[idx]);
                    self->Hide();
                }
            }
        } else if (nmhdr->code == NM_RCLICK) {
            // 右键显示 Shell 上下文菜单
            int idx = -1;
            const AppItem* app = nullptr;
            if (nmhdr->hwndFrom == self->m_pinnedList) {
                idx = ListView_GetNextItem(self->m_pinnedList, -1, LVNI_SELECTED);
                if (idx >= 0 && idx < (int)self->m_pinnedApps.size()) app = &self->m_pinnedApps[idx];
            } else if (nmhdr->hwndFrom == self->m_allAppsList) {
                idx = ListView_GetNextItem(self->m_allAppsList, -1, LVNI_SELECTED);
                if (idx >= 0 && idx < (int)self->m_allApps.size()) app = &self->m_allApps[idx];
            } else if (nmhdr->hwndFrom == self->m_searchResultsList) {
                idx = ListView_GetNextItem(self->m_searchResultsList, -1, LVNI_SELECTED);
                if (idx >= 0 && idx < (int)self->m_searchResults.size()) app = &self->m_searchResults[idx];
            }
            if (app) {
                POINT pt; GetCursorPos(&pt);
                self->ShowShellContextMenu(*app, pt);
            }
        } else if (nmhdr->code == LVN_KEYDOWN) {
            LPNMLVKEYDOWN lvkd = (LPNMLVKEYDOWN)lp;
            if (lvkd->wVKey == VK_APPS || (lvkd->wVKey == VK_F10 && (GetKeyState(VK_SHIFT) & 0x8000))) {
                // 右键菜单 - 固定/取消固定
                int idx = ListView_GetNextItem(nmhdr->hwndFrom, -1, LVNI_SELECTED);
                if (idx >= 0) {
                    HMENU hMenu = CreatePopupMenu();
                    if (nmhdr->hwndFrom == self->m_pinnedList) {
                        AppendMenuW(hMenu, MF_STRING, 3001, L"从“固定”取消固定");
                    } else {
                        AppendMenuW(hMenu, MF_STRING, 3002, L"固定到“固定”");
                    }
                    POINT pt; GetCursorPos(&pt);
                    TrackPopupMenu(hMenu, TPM_LEFTALIGN, pt.x, pt.y, 0, hwnd, nullptr);
                    DestroyMenu(hMenu);
                }
            }
        }
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK StartMenuWindow::SubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref) {
    auto* self = reinterpret_cast<StartMenuWindow*>(ref);
    if (!self) return DefSubclassProc(hwnd, msg, wp, lp);
    
    switch (msg) {
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) {
            self->Hide();
            return 0;
        }
        if (wp == VK_RETURN) {
            if (hwnd == self->m_searchEdit) {
                // 搜索回车 - 执行第一个搜索结果
                if (self->m_showSearchResults && !self->m_searchResults.empty()) {
                    self->ExecuteApp(self->m_searchResults[0]);
                    self->AddToRecentApps(self->m_searchResults[0]);
                    self->Hide();
                } else {
                    int idx = ListView_GetNextItem(self->m_allAppsList, -1, LVNI_SELECTED);
                    if (idx >= 0 && idx < (int)self->m_allApps.size()) {
                        self->ExecuteApp(self->m_allApps[idx]);
                        self->AddToRecentApps(self->m_allApps[idx]);
                        self->Hide();
                    }
                }
            } else if (hwnd == self->m_searchResultsList) {
                // 搜索结果列表回车
                int idx = ListView_GetNextItem(self->m_searchResultsList, -1, LVNI_SELECTED);
                if (idx >= 0 && idx < (int)self->m_searchResults.size()) {
                    self->ExecuteApp(self->m_searchResults[idx]);
                    self->AddToRecentApps(self->m_searchResults[idx]);
                    self->Hide();
                }
            }
            return 0;
        }
        break;
    case WM_KILLFOCUS:
        // 子控件失去焦点不隐藏菜单
        break;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

// ──────────────────────────────────────────────
// 公共方法
// ──────────────────────────────────────────────
void StartMenuWindow::OnMouseMove(int x, int y) {
    // 更新悬停高亮
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void StartMenuWindow::OnLButtonDown(int x, int y) {
    SetFocus(m_hwnd);
}

void StartMenuWindow::OnLButtonUp(int x, int y) {
    // 点击空白处关闭
    RECT rc;
    GetClientRect(m_hwnd, &rc);
    if (x < 16 || x > rc.right - 16 || y < 72) {
        // 点击搜索框上方或边距区域关闭
    }
}

void StartMenuWindow::OnTimer(UINT_PTR id) {
    if (id == 1) {
        AnimationStep();
    } else if (id == 2) {
        KillTimer(m_hwnd, 2);
        HWND active = GetActiveWindow();
        if (active != m_hwnd && active != m_searchEdit && active != m_pinnedList && active != m_allAppsList && active != m_powerButton && active != m_userButton) {
            Hide();
        }
    }
}

void StartMenuWindow::OnDeactivate() {
    SetTimer(m_hwnd, 2, 200, nullptr);
}

void StartMenuWindow::OnDisplayChange() {
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfo(m_monitor, &mi);
    m_rcWork = mi.rcWork;
    CalculateLayout();
    SetWindowPos(m_hwnd, nullptr, m_x, m_y, m_width, m_height, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(m_hwnd, nullptr, TRUE);
}

void StartMenuWindow::UpdateSettings() {
    InvalidateRect(m_hwnd, nullptr, TRUE);
}

void StartMenuWindow::ReloadApps() {
    ListView_DeleteAllItems(m_pinnedList);
    ListView_DeleteAllItems(m_allAppsList);
    ListView_DeleteAllItems(m_searchResultsList);
    ImageList_Destroy(ListView_GetImageList(m_pinnedList, LVSIL_NORMAL));
    ImageList_Destroy(ListView_GetImageList(m_allAppsList, LVSIL_SMALL));
    ImageList_Destroy(ListView_GetImageList(m_searchResultsList, LVSIL_SMALL));
    LoadApps();
    InvalidateRect(m_hwnd, nullptr, TRUE);
}

void StartMenuWindow::OnAppLaunched(const AppItem& app) {
    AddToRecentApps(app);
    // 更新跳转列表
    // UpdateJumpList(app.path, tasks);
}