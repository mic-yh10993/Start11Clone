#pragma once
#include <windows.h>
#include <vector>
#include <memory>
#include "core/Settings.h"
#include "startmenu/StartMenu.h"
#include "TaskbarButtons.h"
#include "TrayToolbar.h"

namespace taskbar {

class TaskbarWindow {
    HWND m_hwnd = nullptr;
    HMONITOR m_monitor = nullptr;
    int m_edge = ABE_BOTTOM;          // 默认底部
    RECT m_rcMonitor{};               // 显示器工作区
    APPBARDATA m_abd{ sizeof(APPBARDATA) };
    settings::SettingsManager* m_settings = nullptr;
    std::unique_ptr<startmenu::StartMenuWindow> m_startMenu;
    std::unique_ptr<TaskbarButtons> m_buttons;
    std::unique_ptr<TrayToolbar> m_tray;

    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    void RegisterAppBar(bool registerIt);
    void SetPos();
    void Layout();

public:
    TaskbarWindow(HMONITOR monitor, settings::SettingsManager* settings);
    ~TaskbarWindow();

    HWND Handle() const { return m_hwnd; }
    HMONITOR Monitor() const { return m_monitor; }
    void UpdateSettings();
    void ToggleStartMenu();
    TaskbarButtons* GetButtons() { return m_buttons.get(); }
    TrayToolbar* GetTray() { return m_tray.get(); }
    startmenu::StartMenuWindow* GetStartMenu() { return m_startMenu.get(); }
};

class TaskbarHost {
    settings::SettingsManager* m_settings = nullptr;
    std::vector<std::unique_ptr<TaskbarWindow>> m_bars;
    size_t m_settingsSub = 0;

    void CreateAllBars();
    void DestroyAllBars();

public:
    explicit TaskbarHost(settings::SettingsManager* settings);
    ~TaskbarHost();

    void OnSettingsChanged(const settings::Settings&);
    void OnDisplayChange();
    void ToggleStartMenu(HMONITOR monitor);
    void OnWindowCreated(HWND hwnd);
    void OnWindowDestroyed(HWND hwnd);
    void OnWindowActivated(HWND hwnd);
};

} // namespace taskbar