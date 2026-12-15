#pragma once
#include <windows.h>
#include <prsht.h>
#include <commctrl.h>
#include <vector>
#include <string>
#include "core/Settings.h"

namespace settings {

class SettingsUI {
    HWND m_hwndParent = nullptr;
    SettingsManager* m_settings = nullptr;
    HPROPSHEETPAGE m_pages[5] = { nullptr };
    PROPSHEETHEADERW m_psh = { sizeof(PROPSHEETHEADERW) };
    
    // 页面对话框模板 ID
    static constexpr int IDD_APPEARANCE = 200;
    static constexpr int IDD_BEHAVIOR = 201;
    static constexpr int IDD_HOTKEYS = 202;
    static constexpr int IDD_ADVANCED = 203;
    static constexpr int IDD_ABOUT = 204;
    
    // 控件 ID
    enum ControlIds {
        // Appearance
        IDC_THEME_MODE = 200,
        IDC_ACCENT_COLOR = 201,
        IDC_CORNER_RADIUS = 202,
        IDC_USE_MICA = 203,
        IDC_USE_ACRYLIC = 204,
        IDC_PREVIEW_AREA = 205,
        
        // Behavior
        IDC_AUTO_HIDE = 300,
        IDC_ANIMATION_SPEED = 301,
        IDC_SHOW_LABELS = 302,
        IDC_TASKBAR_POSITION = 303,
        
        // Hotkeys
        IDC_HOTKEY_MOD = 400,
        IDC_HOTKEY_VK = 401,
        IDC_HOTKEY_COMBO = 402,
        
        // Advanced
        IDC_REPLACE_TASKBAR = 500,
        IDC_DEBUG_LOG = 501,
        IDC_START_AT_LOGIN = 502,
        IDC_RESET_DEFAULTS = 503,
        IDC_EXPORT_SETTINGS = 504,
        IDC_IMPORT_SETTINGS = 505,
        
        // About
        IDC_VERSION_TEXT = 600,
        IDC_COPYRIGHT_TEXT = 601,
        IDC_GITHUB_LINK = 602,
    };
    
    static INT_PTR CALLBACK AppearanceDlgProc(HWND, UINT, WPARAM, LPARAM);
    static INT_PTR CALLBACK BehaviorDlgProc(HWND, UINT, WPARAM, LPARAM);
    static INT_PTR CALLBACK HotkeysDlgProc(HWND, UINT, WPARAM, LPARAM);
    static INT_PTR CALLBACK AdvancedDlgProc(HWND, UINT, WPARAM, LPARAM);
    static INT_PTR CALLBACK AboutDlgProc(HWND, UINT, WPARAM, LPARAM);
    
    static SettingsUI* GetThis(HWND hwnd) {
        return reinterpret_cast<SettingsUI*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    
    void InitAppearancePage(HWND hwnd);
    void InitBehaviorPage(HWND hwnd);
    void InitHotkeysPage(HWND hwnd);
    void InitAdvancedPage(HWND hwnd);
    void InitAboutPage(HWND hwnd);
    
    void ApplyAppearanceSettings(HWND hwnd);
    void ApplyBehaviorSettings(HWND hwnd);
    void ApplyHotkeysSettings(HWND hwnd);
    void ApplyAdvancedSettings(HWND hwnd);
    
    void UpdatePreview(HWND hwnd);
    COLORREF GetAccentColor() const;
    void SetAccentColor(COLORREF color);
    
    std::wstring GetHotkeyString(int mod, int vk) const;
    void ParseHotkeyString(const std::wstring& str, int& mod, int& vk) const;
    
    void ResetToDefaults();
    void ExportSettings();
    void ImportSettings();
    
    void OnColorPicker(HWND hwnd, COLORREF* color);
    void OnFontPicker(HWND hwnd, LOGFONTW* lf);

public:
    SettingsUI(HWND parent, SettingsManager* settings);
    ~SettingsUI();
    
    void Show();
    INT_PTR DoModal();
};

} // namespace settings