#pragma once
#include <windows.h>
#include <string>
#include <functional>

namespace core {

// ──────────────────────────────────────────────
// 现代飞出面板 - 网络、音量、电池、通知中心
// 模拟 Win11 系统面板风格：圆角、Mica、滑块控制
// ──────────────────────────────────────────────

// 飞出面板类型
enum class FlyoutType { Network, Volume, Battery, Notifications };

class ModernFlyout {
    HWND m_hwnd = nullptr;
    HWND m_owner = nullptr;
    POINT m_anchorPt = {0, 0};  // 锚点位置（托盘图标位置）
    int m_width = 360;
    int m_height = 400;
    int m_cornerRadius = 12;
    bool m_darkMode = true;
    bool m_useMica = true;
    int m_accentColor = 0x0078D4;
    
    FlyoutType m_type = FlyoutType::Volume;
    
    // 控件
    HWND m_slider = nullptr;
    HWND m_btnMute = nullptr;
    HWND m_btnNetwork = nullptr;
    HWND m_btnSettings = nullptr;
    HWND m_listView = nullptr;
    HWND m_emptyText = nullptr;
    
    // 状态
    bool m_visible = false;
    bool m_showing = true;
    UINT_PTR m_animTimer = 0;
    DWORD m_animStartTime = 0;
    int m_animStartY = 0;
    int m_animTargetY = 0;
    static constexpr int ANIM_DURATION = 120;
    
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    void CreateFlyoutWindow();
    void CalculateLayout();
    void CreateControls();
    void StartAnimation(bool show);
    void AnimationStep();
    void ApplyMica(HWND hwnd);
    void ApplyRoundedCorners(HWND hwnd);
    
    // 网络面板
    void BuildNetworkPanel();
    void RefreshNetworkList();
    void OnNetworkItemClick(int idx);
    
    // 音量面板
    void BuildVolumePanel();
    void UpdateVolumeSlider();
    void OnVolumeChange(int volume);
    void OnMuteToggle();
    
    // 电池面板
    void BuildBatteryPanel();
    
    // 通知中心
    void BuildNotificationPanel();
    
public:
    ModernFlyout(HWND owner, bool darkMode = true);
    ~ModernFlyout();
    
    // 显示/隐藏
    void Show(FlyoutType type, POINT anchorPt);
    void Hide();
    bool IsVisible() const { return m_visible; }
    
    // 设置
    void SetCornerRadius(int r) { m_cornerRadius = r; }
    void SetMica(bool use) { m_useMica = use; }
    void SetAccentColor(int c) { m_accentColor = c; }
    void SetDarkMode(bool dark) { m_darkMode = dark; }
};

// ──────────────────────────────────────────────
// 便捷函数：调用系统现代面板
// ──────────────────────────────────────────────

namespace flyout {
// 尝试调用系统原生现代面板 (Windows 11 22H2+)
bool ShowSystemFlyout(int type); // 0=网络, 1=音量, 2=电池, 3=通知中心

// 备选：模拟点击系统托盘图标
bool ClickSystemTrayIcon(const wchar_t* className, const wchar_t* title);
}

} // namespace core