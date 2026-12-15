#pragma once
#include <windows.h>
#include <vector>
#include <string>
#include <functional>
#include "core/Settings.h"

namespace startmenu {

struct AppItem {
    std::wstring name;
    std::wstring path;           // 可执行文件路径或 .lnk 路径
    std::wstring args;
    std::wstring iconPath;       // 图标路径
    int iconIndex = 0;
    bool isPinned = false;
    bool isRunning = false;
    HWND hwnd = nullptr;         // 运行时窗口句柄
};

// 跳转列表任务项
struct JumpTask {
    std::wstring title;
    std::wstring path;
    std::wstring args;
    std::wstring iconPath;
    int iconIndex = 0;
};

class StartMenuWindow {
    HWND m_hwnd = nullptr;
    HMONITOR m_monitor = nullptr;
    settings::SettingsManager* m_settings = nullptr;
    
    // 布局尺寸
    RECT m_rcWork{};
    int m_width = 680;
    int m_height = 0;
    int m_x = 0;
    int m_y = 0;
    
    // 动画
    bool m_animating = false;
    bool m_visible = false;
    int m_animStart = 0;
    int m_animTarget = 0;
    UINT_PTR m_animTimer = 0;
    DWORD m_animStartTime = 0;
    static constexpr int ANIM_DURATION = 150;
    
    // 子控件
    HWND m_searchEdit = nullptr;
    HWND m_pinnedList = nullptr;
    HWND m_allAppsList = nullptr;
    HWND m_powerButton = nullptr;
    HWND m_userButton = nullptr;
    HWND m_recentList = nullptr;
    HWND m_searchResultsList = nullptr;  // 搜索结果列表
    
    // 数据
    std::vector<AppItem> m_pinnedApps;
    std::vector<AppItem> m_allApps;
    std::vector<AppItem> m_recentApps;
    std::vector<AppItem> m_searchResults;  // 搜索结果
    std::wstring m_searchQuery;
    int m_focusedIndex = -1;
    int m_focusSection = 0; // 0=pinned, 1=allapps, 2=recent, 3=power/user, 4=search
    bool m_showSearchResults = false;
    
    // 回调
    std::function<void()> m_onClose;
    
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK SubclassProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    
    void CalculateLayout();
    void CreateControls();
    void LoadApps();
    void LoadPinnedApps();
    void LoadAllApps();
    void LoadRecentApps();
    void SavePinnedApps();
    
    void StartAnimation(bool show);
    void AnimationStep();
    void UpdateLayeredAlpha(byte alpha);
    void UpdatePosition(int yOffset);
    
    void OnPaint(HDC hdc);
    void DrawBackground(HDC hdc, RECT& rc);
    void DrawSearchBox(HDC hdc, RECT& rc);
    void DrawPinnedSection(HDC hdc, RECT& rc);
    void DrawAllAppsSection(HDC hdc, RECT& rc);
    void DrawRecentSection(HDC hdc, RECT& rc);
    void DrawPowerUserSection(HDC hdc, RECT& rc);
    void DrawSearchResults(HDC hdc, RECT& rc);
    
    void OnKeyDown(WPARAM vk);
    void OnMouseMove(int x, int y);
    void OnLButtonDown(int x, int y);
    void OnLButtonUp(int x, int y);
    void OnTimer(UINT_PTR id);
    void OnDeactivate();
    void OnDisplayChange();
    
    void NavigateUp();
    void NavigateDown();
    void NavigateLeft();
    void NavigateRight();
    void ActivateFocused();
    
    void ShowPowerMenu();
    void ShowUserMenu();
    void ExecuteApp(const AppItem& app);
    void PinApp(const AppItem& app);
    void UnpinApp(const AppItem& app);
    
    // 搜索功能
    void OnSearchTextChanged();
    void PerformSearch(const std::wstring& query);
    void FilterApps(const std::wstring& query, std::vector<AppItem>& results);
    void SearchSettings(const std::wstring& lowerQuery, std::vector<AppItem>& results);
    void SearchFiles(const std::wstring& lowerQuery, std::vector<AppItem>& results);
    void ShowShellContextMenu(const AppItem& app, POINT pt);
    
    // 跳转列表
    void InitJumpList();
    void UpdateJumpList(const std::wstring& appPath, const std::vector<JumpTask>& tasks);
    void AddToRecentApps(const AppItem& app);
    
    HICON ExtractIcon(const wchar_t* path, int index, int size);

public:
    StartMenuWindow(HMONITOR monitor, settings::SettingsManager* settings);
    ~StartMenuWindow();
    
    HWND Handle() const { return m_hwnd; }
    HMONITOR Monitor() const { return m_monitor; }
    bool IsVisible() const { return m_visible; }
    void Show();
    void Hide();
    void Toggle() { if (m_visible) Hide(); else Show(); }
    void SetOnClose(std::function<void()> cb) { m_onClose = std::move(cb); }
    void UpdateSettings();
    void ReloadApps();
    void OnAppLaunched(const AppItem& app);  // 外部调用：应用启动时更新跳转列表
};

} // namespace startmenu