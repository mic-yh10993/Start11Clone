#include "SettingsUI.h"
#include "core/Util.h"
#include <shellapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>

using namespace settings;

// ──────────────────────────────────────────────
// 构造/析构
// ──────────────────────────────────────────────
SettingsUI::SettingsUI(HWND parent, SettingsManager* settings)
    : m_hwndParent(parent), m_settings(settings) {
    
    // 创建页面
    PROPSHEETPAGEW psp = { sizeof(psp) };
    psp.dwFlags = PSP_USETITLE | PSP_DEFAULT;
    psp.hInstance = GetModuleHandle(nullptr);
    psp.lParam = reinterpret_cast<LPARAM>(this);
    
    // Page 1: Appearance
    psp.pszTemplate = MAKEINTRESOURCEW(IDD_APPEARANCE);
    psp.pszTitle = L"外观";
    psp.pfnDlgProc = AppearanceDlgProc;
    m_pages[0] = CreatePropertySheetPageW(&psp);
    
    // Page 2: Behavior
    psp.pszTemplate = MAKEINTRESOURCEW(IDD_BEHAVIOR);
    psp.pszTitle = L"行为";
    psp.pfnDlgProc = BehaviorDlgProc;
    m_pages[1] = CreatePropertySheetPageW(&psp);
    
    // Page 3: Hotkeys
    psp.pszTemplate = MAKEINTRESOURCEW(IDD_HOTKEYS);
    psp.pszTitle = L"快捷键";
    psp.pfnDlgProc = HotkeysDlgProc;
    m_pages[2] = CreatePropertySheetPageW(&psp);
    
    // Page 4: Advanced
    psp.pszTemplate = MAKEINTRESOURCEW(IDD_ADVANCED);
    psp.pszTitle = L"高级";
    psp.pfnDlgProc = AdvancedDlgProc;
    m_pages[3] = CreatePropertySheetPageW(&psp);
    
    // Page 5: About
    psp.pszTemplate = MAKEINTRESOURCEW(IDD_ABOUT);
    psp.pszTitle = L"关于";
    psp.pfnDlgProc = AboutDlgProc;
    m_pages[4] = CreatePropertySheetPageW(&psp);
    
    // PropertySheetHeader
    m_psh.dwFlags = PSH_PROPSHEETPAGE | PSH_NOAPPLYNOW | PSH_NOCONTEXTHELP | PSH_USEICONID;
    m_psh.hwndParent = m_hwndParent;
    m_psh.hInstance = GetModuleHandle(nullptr);
    m_psh.pszCaption = L"Start11Clone 设置";
    m_psh.nPages = 5;
    m_psh.phpage = m_pages;
    m_psh.pszIcon = MAKEINTRESOURCEW(101);
}

SettingsUI::~SettingsUI() {
    for (int i = 0; i < 5; ++i) {
        if (m_pages[i]) DestroyPropertySheetPage(m_pages[i]);
    }
}

// ──────────────────────────────────────────────
// 显示对话框
// ──────────────────────────────────────────────
void SettingsUI::Show() {
    PropertySheetW(&m_psh);
}

INT_PTR SettingsUI::DoModal() {
    return PropertySheetW(&m_psh);
}

// ──────────────────────────────────────────────
// 外观页面
// ──────────────────────────────────────────────
INT_PTR CALLBACK SettingsUI::AppearanceDlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = GetThis(hwnd);
    if (!self && msg != WM_INITDIALOG) return FALSE;
    
    switch (msg) {
    case WM_INITDIALOG: {
        auto* p = reinterpret_cast<SettingsUI*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(p));
        self = p;
        self->InitAppearancePage(hwnd);
        return TRUE;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        
        if (id == IDC_THEME_MODE && code == CBN_SELCHANGE) {
            self->ApplyAppearanceSettings(hwnd);
        } else if (id == IDC_ACCENT_COLOR && code == BN_CLICKED) {
            self->OnColorPicker(hwnd, nullptr);
        } else if (id == IDC_CORNER_RADIUS && code == EN_CHANGE) {
            self->ApplyAppearanceSettings(hwnd);
        } else if ((id == IDC_USE_MICA || id == IDC_USE_ACRYLIC) && code == BN_CLICKED) {
            self->ApplyAppearanceSettings(hwnd);
        }
        break;
    }
    case WM_HSCROLL: {
        if ((HWND)lp == GetDlgItem(hwnd, IDC_CORNER_RADIUS)) {
            self->ApplyAppearanceSettings(hwnd);
        }
        break;
    }
    case WM_NOTIFY: {
        LPNMHDR nmhdr = (LPNMHDR)lp;
        if (nmhdr->code == PSN_APPLY) {
            self->ApplyAppearanceSettings(hwnd);
            SetWindowLongPtrW(hwnd, DWLP_MSGRESULT, PSNRET_NOERROR);
            return TRUE;
        }
        break;
    }
    }
    return FALSE;
}

void SettingsUI::InitAppearancePage(HWND hwnd) {
    auto s = m_settings->Get();
    
    // 主题模式
    HWND hTheme = GetDlgItem(hwnd, IDC_THEME_MODE);
    SendMessageW(hTheme, CB_ADDSTRING, 0, (LPARAM)L"跟随系统");
    SendMessageW(hTheme, CB_ADDSTRING, 0, (LPARAM)L"浅色");
    SendMessageW(hTheme, CB_ADDSTRING, 0, (LPARAM)L"深色");
    SendMessageW(hTheme, CB_SETCURSEL, s.themeMode, 0);
    
    // 强调色按钮
    HWND hColor = GetDlgItem(hwnd, IDC_ACCENT_COLOR);
    // 设置背景色显示当前强调色
    // 这里简化：使用自绘按钮
    
    // 圆角半径滑块
    HWND hRadius = GetDlgItem(hwnd, IDC_CORNER_RADIUS);
    SendMessage(hRadius, TBM_SETRANGE, TRUE, MAKELONG(0, 20));
    SendMessage(hRadius, TBM_SETPOS, TRUE, s.cornerRadius);
    
    // Mica / Acrylic
    CheckDlgButton(hwnd, IDC_USE_MICA, s.useMica ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_USE_ACRYLIC, s.useAcrylic ? BST_CHECKED : BST_UNCHECKED);
    
    // 预览区域
    UpdatePreview(hwnd);
}

void SettingsUI::ApplyAppearanceSettings(HWND hwnd) {
    Settings s = m_settings->Get();
    
    s.themeMode = SendMessage(GetDlgItem(hwnd, IDC_THEME_MODE), CB_GETCURSEL, 0, 0);
    s.cornerRadius = SendMessage(GetDlgItem(hwnd, IDC_CORNER_RADIUS), TBM_GETPOS, 0, 0);
    s.useMica = IsDlgButtonChecked(hwnd, IDC_USE_MICA) == BST_CHECKED;
    s.useAcrylic = IsDlgButtonChecked(hwnd, IDC_USE_ACRYLIC) == BST_CHECKED;
    // 强调色从颜色选择器获取
    
    m_settings->Set(s);
    UpdatePreview(hwnd);
}

void SettingsUI::UpdatePreview(HWND hwnd) {
    HWND hPreview = GetDlgItem(hwnd, IDC_PREVIEW_AREA);
    if (!hPreview) return;
    
    // 触发重绘
    InvalidateRect(hPreview, nullptr, TRUE);
}

COLORREF SettingsUI::GetAccentColor() const {
    return m_settings->Get().accentColor;
}

void SettingsUI::SetAccentColor(COLORREF color) {
    Settings s = m_settings->Get();
    s.accentColor = color;
    m_settings->Set(s);
}

// ──────────────────────────────────────────────
// 行为页面
// ──────────────────────────────────────────────
INT_PTR CALLBACK SettingsUI::BehaviorDlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = GetThis(hwnd);
    if (!self && msg != WM_INITDIALOG) return FALSE;
    
    switch (msg) {
    case WM_INITDIALOG: {
        auto* p = reinterpret_cast<SettingsUI*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(p));
        self = p;
        self->InitBehaviorPage(hwnd);
        return TRUE;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        
        if ((id == IDC_AUTO_HIDE || id == IDC_SHOW_LABELS) && code == BN_CLICKED) {
            self->ApplyBehaviorSettings(hwnd);
        } else if (id == IDC_ANIMATION_SPEED && code == EN_CHANGE) {
            self->ApplyBehaviorSettings(hwnd);
        } else if (id == IDC_TASKBAR_POSITION && code == CBN_SELCHANGE) {
            self->ApplyBehaviorSettings(hwnd);
        }
        break;
    }
    case WM_HSCROLL: {
        if ((HWND)lp == GetDlgItem(hwnd, IDC_ANIMATION_SPEED)) {
            self->ApplyBehaviorSettings(hwnd);
        }
        break;
    }
    case WM_NOTIFY: {
        LPNMHDR nmhdr = (LPNMHDR)lp;
        if (nmhdr->code == PSN_APPLY) {
            self->ApplyBehaviorSettings(hwnd);
            SetWindowLongPtrW(hwnd, DWLP_MSGRESULT, PSNRET_NOERROR);
            return TRUE;
        }
        break;
    }
    }
    return FALSE;
}

void SettingsUI::InitBehaviorPage(HWND hwnd) {
    auto s = m_settings->Get();
    
    // 自动隐藏
    CheckDlgButton(hwnd, IDC_AUTO_HIDE, s.autoHide ? BST_CHECKED : BST_UNCHECKED);
    
    // 动画速度滑块
    HWND hAnim = GetDlgItem(hwnd, IDC_ANIMATION_SPEED);
    SendMessage(hAnim, TBM_SETRANGE, TRUE, MAKELONG(0, 500));
    SendMessage(hAnim, TBM_SETPOS, TRUE, s.animationSpeed);
    
    // 显示标签
    CheckDlgButton(hwnd, IDC_SHOW_LABELS, s.showLabels ? BST_CHECKED : BST_UNCHECKED);
    
    // 任务栏位置
    HWND hPos = GetDlgItem(hwnd, IDC_TASKBAR_POSITION);
    SendMessage(hPos, CB_ADDSTRING, 0, (LPARAM)L"底部");
    SendMessage(hPos, CB_ADDSTRING, 0, (LPARAM)L"顶部");
    SendMessage(hPos, CB_ADDSTRING, 0, (LPARAM)L"左侧");
    SendMessage(hPos, CB_ADDSTRING, 0, (LPARAM)L"右侧");
    SendMessage(hPos, CB_SETCURSEL, 0, 0); // 默认底部
}

void SettingsUI::ApplyBehaviorSettings(HWND hwnd) {
    Settings s = m_settings->Get();
    
    s.autoHide = IsDlgButtonChecked(hwnd, IDC_AUTO_HIDE) == BST_CHECKED;
    s.animationSpeed = SendMessage(GetDlgItem(hwnd, IDC_ANIMATION_SPEED), TBM_GETPOS, 0, 0);
    s.showLabels = IsDlgButtonChecked(hwnd, IDC_SHOW_LABELS) == BST_CHECKED;
    // 任务栏位置
    
    m_settings->Set(s);
}

// ──────────────────────────────────────────────
// 快捷键页面
// ──────────────────────────────────────────────
INT_PTR CALLBACK SettingsUI::HotkeysDlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = GetThis(hwnd);
    if (!self && msg != WM_INITDIALOG) return FALSE;
    
    switch (msg) {
    case WM_INITDIALOG: {
        auto* p = reinterpret_cast<SettingsUI*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(p));
        self = p;
        self->InitHotkeysPage(hwnd);
        return TRUE;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        
        if (id == IDC_HOTKEY_COMBO && code == CBN_SELCHANGE) {
            // 从预设组合中选择
        } else if (id == IDC_HOTKEY_MOD && code == CBN_SELCHANGE) {
            self->ApplyHotkeysSettings(hwnd);
        } else if (id == IDC_HOTKEY_VK && code == CBN_SELCHANGE) {
            self->ApplyHotkeysSettings(hwnd);
        }
        break;
    }
    case WM_NOTIFY: {
        LPNMHDR nmhdr = (LPNMHDR)lp;
        if (nmhdr->code == PSN_APPLY) {
            self->ApplyHotkeysSettings(hwnd);
            SetWindowLongPtrW(hwnd, DWLP_MSGRESULT, PSNRET_NOERROR);
            return TRUE;
        }
        break;
    }
    }
    return FALSE;
}

void SettingsUI::InitHotkeysPage(HWND hwnd) {
    auto s = m_settings->Get();
    
    // 修饰键组合框
    HWND hMod = GetDlgItem(hwnd, IDC_HOTKEY_MOD);
    SendMessage(hMod, CB_ADDSTRING, 0, (LPARAM)L"Win");
    SendMessage(hMod, CB_ADDSTRING, 0, (LPARAM)L"Ctrl");
    SendMessage(hMod, CB_ADDSTRING, 0, (LPARAM)L"Alt");
    SendMessage(hMod, CB_ADDSTRING, 0, (LPARAM)L"Shift");
    SendMessage(hMod, CB_ADDSTRING, 0, (LPARAM)L"Win + Ctrl");
    SendMessage(hMod, CB_ADDSTRING, 0, (LPARAM)L"Win + Alt");
    SendMessage(hMod, CB_ADDSTRING, 0, (LPARAM)L"Win + Shift");
    SendMessage(hMod, CB_ADDSTRING, 0, (LPARAM)L"Ctrl + Alt");
    SendMessage(hMod, CB_ADDSTRING, 0, (LPARAM)L"Ctrl + Shift");
    SendMessage(hMod, CB_ADDSTRING, 0, (LPARAM)L"Alt + Shift");
    
    // 根据当前设置选择
    int modIndex = 0;
    if (s.hotkeyMod == MOD_WIN) modIndex = 0;
    else if (s.hotkeyMod == MOD_CONTROL) modIndex = 1;
    else if (s.hotkeyMod == MOD_ALT) modIndex = 2;
    else if (s.hotkeyMod == MOD_SHIFT) modIndex = 3;
    else if (s.hotkeyMod == (MOD_WIN | MOD_CONTROL)) modIndex = 4;
    else if (s.hotkeyMod == (MOD_WIN | MOD_ALT)) modIndex = 5;
    else if (s.hotkeyMod == (MOD_WIN | MOD_SHIFT)) modIndex = 6;
    else if (s.hotkeyMod == (MOD_CONTROL | MOD_ALT)) modIndex = 7;
    else if (s.hotkeyMod == (MOD_CONTROL | MOD_SHIFT)) modIndex = 8;
    else if (s.hotkeyMod == (MOD_ALT | MOD_SHIFT)) modIndex = 9;
    SendMessage(hMod, CB_SETCURSEL, modIndex, 0);
    
    // 虚拟键组合框
    HWND hVk = GetDlgItem(hwnd, IDC_HOTKEY_VK);
    const wchar_t* vkNames[] = {
        L"LWin", L"RWin", L"Space", L"Tab", L"Escape",
        L"F1", L"F2", L"F3", L"F4", L"F5", L"F6", L"F7", L"F8", L"F9", L"F10", L"F11", L"F12",
        L"A", L"B", L"C", L"D", L"E", L"F", L"G", L"H", L"I", L"J", L"K", L"L", L"M",
        L"N", L"O", L"P", L"Q", L"R", L"S", L"T", L"U", L"V", L"W", L"X", L"Y", L"Z",
        L"0", L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9"
    };
    int vkValues[] = {
        VK_LWIN, VK_RWIN, VK_SPACE, VK_TAB, VK_ESCAPE,
        VK_F1, VK_F2, VK_F3, VK_F4, VK_F5, VK_F6, VK_F7, VK_F8, VK_F9, VK_F10, VK_F11, VK_F12,
        'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M',
        'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
        '0', '1', '2', '3', '4', '5', '6', '7', '8', '9'
    };
    for (size_t i = 0; i < _countof(vkNames); ++i) {
        int idx = SendMessage(hVk, CB_ADDSTRING, 0, (LPARAM)vkNames[i]);
        SendMessage(hVk, CB_SETITEMDATA, idx, vkValues[i]);
    }
    // 选择当前值
    for (size_t i = 0; i < _countof(vkValues); ++i) {
        if (vkValues[i] == s.hotkeyVk) {
            SendMessage(hVk, CB_SETCURSEL, i, 0);
            break;
        }
    }
    
    // 预设组合
    HWND hCombo = GetDlgItem(hwnd, IDC_HOTKEY_COMBO);
    SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)L"Win (默认)");
    SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)L"Ctrl + Esc");
    SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)L"Win + S");
    SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)L"Win + Q");
    SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)L"Alt + Space");
    SendMessage(hCombo, CB_SETCURSEL, 0, 0);
}

void SettingsUI::ApplyHotkeysSettings(HWND hwnd) {
    Settings s = m_settings->Get();
    
    int modSel = SendMessage(GetDlgItem(hwnd, IDC_HOTKEY_MOD), CB_GETCURSEL, 0, 0);
    int modMap[] = { MOD_WIN, MOD_CONTROL, MOD_ALT, MOD_SHIFT,
                     MOD_WIN | MOD_CONTROL, MOD_WIN | MOD_ALT, MOD_WIN | MOD_SHIFT,
                     MOD_CONTROL | MOD_ALT, MOD_CONTROL | MOD_SHIFT, MOD_ALT | MOD_SHIFT };
    if (modSel >= 0 && modSel < 10) s.hotkeyMod = modMap[modSel];
    
    int vkSel = SendMessage(GetDlgItem(hwnd, IDC_HOTKEY_VK), CB_GETCURSEL, 0, 0);
    if (vkSel >= 0) {
        s.hotkeyVk = (int)SendMessage(GetDlgItem(hwnd, IDC_HOTKEY_VK), CB_GETITEMDATA, vkSel, 0);
    }
    
    m_settings->Set(s);
}

std::wstring SettingsUI::GetHotkeyString(int mod, int vk) const {
    std::wstring str;
    if (mod & MOD_WIN) str += L"Win + ";
    if (mod & MOD_CONTROL) str += L"Ctrl + ";
    if (mod & MOD_ALT) str += L"Alt + ";
    if (mod & MOD_SHIFT) str += L"Shift + ";
    
    // VK 名称
    if (vk >= 'A' && vk <= 'Z') {
        str += (wchar_t)vk;
    } else if (vk >= '0' && vk <= '9') {
        str += (wchar_t)vk;
    } else if (vk >= VK_F1 && vk <= VK_F12) {
        str += L"F" + std::to_wstring(vk - VK_F1 + 1);
    } else {
        switch (vk) {
        case VK_LWIN: str += L"LWin"; break;
        case VK_RWIN: str += L"RWin"; break;
        case VK_SPACE: str += L"Space"; break;
        case VK_TAB: str += L"Tab"; break;
        case VK_ESCAPE: str += L"Esc"; break;
        default: str += L"Key(" + std::to_wstring(vk) + L")"; break;
        }
    }
    return str;
}

void SettingsUI::ParseHotkeyString(const std::wstring& str, int& mod, int& vk) const {
    // 简化解析
    mod = 0; vk = 0;
}

// ──────────────────────────────────────────────
// 高级页面
// ──────────────────────────────────────────────
INT_PTR CALLBACK SettingsUI::AdvancedDlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = GetThis(hwnd);
    if (!self && msg != WM_INITDIALOG) return FALSE;
    
    switch (msg) {
    case WM_INITDIALOG: {
        auto* p = reinterpret_cast<SettingsUI*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(p));
        self = p;
        self->InitAdvancedPage(hwnd);
        return TRUE;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        
        if ((id == IDC_REPLACE_TASKBAR || id == IDC_DEBUG_LOG || id == IDC_START_AT_LOGIN) && code == BN_CLICKED) {
            self->ApplyAdvancedSettings(hwnd);
        } else if (id == IDC_RESET_DEFAULTS) {
            self->ResetToDefaults();
        } else if (id == IDC_EXPORT_SETTINGS) {
            self->ExportSettings();
        } else if (id == IDC_IMPORT_SETTINGS) {
            self->ImportSettings();
        }
        break;
    }
    case WM_NOTIFY: {
        LPNMHDR nmhdr = (LPNMHDR)lp;
        if (nmhdr->code == PSN_APPLY) {
            self->ApplyAdvancedSettings(hwnd);
            SetWindowLongPtrW(hwnd, DWLP_MSGRESULT, PSNRET_NOERROR);
            return TRUE;
        }
        break;
    }
    }
    return FALSE;
}

void SettingsUI::InitAdvancedPage(HWND hwnd) {
    auto s = m_settings->Get();
    
    CheckDlgButton(hwnd, IDC_REPLACE_TASKBAR, s.replaceTaskbar ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_DEBUG_LOG, s.debugLog ? BST_CHECKED : BST_UNCHECKED);
    
    // 开机自启 - 检查注册表
    HKEY hk;
    bool autoStart = false;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &hk) == ERROR_SUCCESS) {
        wchar_t buf[MAX_PATH];
        DWORD size = sizeof(buf);
        autoStart = (RegGetValueW(hk, nullptr, L"Start11Clone", RRF_RT_REG_SZ, nullptr, buf, &size) == ERROR_SUCCESS);
        RegCloseKey(hk);
    }
    CheckDlgButton(hwnd, IDC_START_AT_LOGIN, autoStart ? BST_CHECKED : BST_UNCHECKED);
}

void SettingsUI::ApplyAdvancedSettings(HWND hwnd) {
    Settings s = m_settings->Get();
    
    s.replaceTaskbar = IsDlgButtonChecked(hwnd, IDC_REPLACE_TASKBAR) == BST_CHECKED;
    s.debugLog = IsDlgButtonChecked(hwnd, IDC_DEBUG_LOG) == BST_CHECKED;
    
    m_settings->Set(s);
    
    // 开机自启
    bool autoStart = IsDlgButtonChecked(hwnd, IDC_START_AT_LOGIN) == BST_CHECKED;
    HKEY hk;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_WRITE, &hk) == ERROR_SUCCESS) {
        if (autoStart) {
            wchar_t path[MAX_PATH];
            GetModuleFileNameW(nullptr, path, MAX_PATH);
            RegSetKeyValueW(hk, nullptr, L"Start11Clone", REG_SZ, path, (DWORD)(wcslen(path) + 1) * sizeof(wchar_t));
        } else {
            RegDeleteKeyValueW(hk, nullptr, L"Start11Clone");
        }
        RegCloseKey(hk);
    }
}

void SettingsUI::ResetToDefaults() {
    m_settings->Update([](Settings& s) { s = Settings{}; });
    // 重新初始化所有页面控件
    // 这里简化：需要遍历所有页面 HWND
}

void SettingsUI::ExportSettings() {
    OPENFILENAMEW ofn = { sizeof(ofn) };
    wchar_t file[MAX_PATH] = L"Start11Clone_Settings.ini";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"INI Files\0*.ini\0All Files\0*.*\0";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    
    if (GetSaveFileNameW(&ofn)) {
        Settings s = m_settings->Get();
        // 导出到文件
        std::wofstream ofs(file);
        if (ofs) {
            ofs << L"[Appearance]\n";
            ofs << L"ThemeMode=" << s.themeMode << L"\n";
            ofs << L"AccentColor=" << std::hex << s.accentColor << L"\n";
            ofs << L"CornerRadius=" << s.cornerRadius << L"\n";
            ofs << L"UseMica=" << (s.useMica ? 1 : 0) << L"\n";
            ofs << L"UseAcrylic=" << (s.useAcrylic ? 1 : 0) << L"\n";
            ofs << L"\n[Behavior]\n";
            ofs << L"AutoHide=" << (s.autoHide ? 1 : 0) << L"\n";
            ofs << L"AnimationSpeed=" << s.animationSpeed << L"\n";
            ofs << L"ShowLabels=" << (s.showLabels ? 1 : 0) << L"\n";
            ofs << L"\n[Hotkeys]\n";
            ofs << L"Mod=" << s.hotkeyMod << L"\n";
            ofs << L"Vk=" << s.hotkeyVk << L"\n";
            ofs << L"\n[Advanced]\n";
            ofs << L"ReplaceTaskbar=" << (s.replaceTaskbar ? 1 : 0) << L"\n";
            ofs << L"DebugLog=" << (s.debugLog ? 1 : 0) << L"\n";
        }
    }
}

void SettingsUI::ImportSettings() {
    OPENFILENAMEW ofn = { sizeof(ofn) };
    wchar_t file[MAX_PATH] = L"";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"INI Files\0*.ini\0All Files\0*.*\0";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    
    if (GetOpenFileNameW(&ofn)) {
        // 从文件加载
        m_settings->LoadFromIni(); // 简化：直接重新加载
    }
}

// ──────────────────────────────────────────────
// 关于页面
// ──────────────────────────────────────────────
INT_PTR CALLBACK SettingsUI::AboutDlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = GetThis(hwnd);
    if (!self && msg != WM_INITDIALOG) return FALSE;
    
    switch (msg) {
    case WM_INITDIALOG: {
        auto* p = reinterpret_cast<SettingsUI*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(p));
        self = p;
        self->InitAboutPage(hwnd);
        return TRUE;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDC_GITHUB_LINK) {
            ShellExecuteW(nullptr, L"open", L"https://github.com", nullptr, nullptr, SW_SHOWNORMAL);
        }
        break;
    }
    case WM_NOTIFY: {
        LPNMHDR nmhdr = (LPNMHDR)lp;
        if (nmhdr->code == NM_CLICK && nmhdr->idFrom == IDC_GITHUB_LINK) {
            ShellExecuteW(nullptr, L"open", L"https://github.com", nullptr, nullptr, SW_SHOWNORMAL);
        }
        break;
    }
    }
    return FALSE;
}

void SettingsUI::InitAboutPage(HWND hwnd) {
    SetDlgItemTextW(hwnd, IDC_VERSION_TEXT, L"Start11Clone v3.0.0\n\n纯原生 C++17 + Win32 API 实现\n无 .NET / 无 WinUI 3 / 无额外运行时依赖");
    SetDlgItemTextW(hwnd, IDC_COPYRIGHT_TEXT, L"Copyright © 2024\n基于 Windows 11 风格的开始菜单和任务栏复刻");
    
    // GitHub 链接 (SysLink 控件)
    HWND hLink = GetDlgItem(hwnd, IDC_GITHUB_LINK);
    if (hLink) {
        SendMessage(hLink, WM_SETFONT, (WPARAM)CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, TRUE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"), TRUE);
    }
}

// ──────────────────────────────────────────────
// 颜色选择器
// ──────────────────────────────────────────────
void SettingsUI::OnColorPicker(HWND hwnd, COLORREF* color) {
    CHOOSECOLORW cc = { sizeof(cc) };
    cc.hwndOwner = hwnd;
    cc.rgbResult = color ? *color : GetAccentColor();
    cc.Flags = CC_RGBINIT | CC_FULLOPEN | CC_ANYCOLOR;
    static COLORREF customColors[16] = { 0 };
    cc.lpCustColors = customColors;
    
    if (ChooseColorW(&cc)) {
        if (color) *color = cc.rgbResult;
        else SetAccentColor(cc.rgbResult);
    }
}

// ──────────────────────────────────────────────
// 字体选择器
// ──────────────────────────────────────────────
void SettingsUI::OnFontPicker(HWND hwnd, LOGFONTW* lf) {
    CHOOSEFONTW cf = { sizeof(cf) };
    cf.hwndOwner = hwnd;
    cf.lpLogFont = lf;
    cf.Flags = CF_SCREENFONTS | CF_EFFECTS;
    
    ChooseFontW(&cf);
}