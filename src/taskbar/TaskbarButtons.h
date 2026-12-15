#pragma once
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <propkey.h>
#include <propsys.h>
#include <dwmapi.h>
#include <psapi.h>
#include <vector>
#include <string>
#include <memory>
#include <unordered_map>
#include "core/Settings.h"
#include "core/TaskbarCOM.h"

namespace taskbar {

struct TaskButton {
    HWND hwnd = nullptr;           // 对应的顶层窗口
    std::wstring appId;            // AppUserModelID
    std::wstring name;             // 显示名称
    std::wstring exePath;          // 可执行文件路径
    HICON hIcon = nullptr;         // 图标
    bool isPinned = false;         // 是否固定
    bool isRunning = false;        // 是否正在运行
    bool isActive = false;         // 是否激活
    int groupId = -1;              // 分组ID（用于窗口合并）
    std::vector<HWND> groupedHwnds; // 同组的其他窗口
    HMONITOR monitor = nullptr;    // 窗口所在显示器
};

class TaskbarButtons {
    HWND m_hwnd = nullptr;                    // 父任务栏窗口
    HWND m_toolbar = nullptr;                 // 工具栏控件
    settings::SettingsManager* m_settings = nullptr;
    HMONITOR m_monitor = nullptr;             // 任务栏所在显示器
    
    std::vector<TaskButton> m_buttons;
    std::unordered_map<HWND, size_t> m_hwndToIndex;
    std::unordered_map<std::wstring, size_t> m_appIdToPinnedIndex;
    
    HIMAGELIST m_hImageList = nullptr;
    int m_buttonWidth = 44;
    int m_buttonHeight = 40;
    
    // 缩略图预览
    HWND m_thumbWnd = nullptr;
    HWND m_thumbTarget = nullptr;
    HTHUMBNAIL m_thumbHandle = nullptr;
    UINT_PTR m_thumbTimer = 0;
    static constexpr int THUMB_DELAY = 300;   // 悬停延迟(ms)
    static constexpr int THUMB_SIZE = 200;
    
    // 跳转列表
    IContextMenu* m_jumpMenu = nullptr;
    HWND m_jumpTargetHwnd = nullptr;

    // 新增：Taskbar COM 功能
    TaskbarList m_taskbarList;
    JumpList m_jumpList;
    bool m_useJumpLists = true;
    
    static LRESULT CALLBACK ToolbarSubclassProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    static LRESULT CALLBACK ThumbWndProc(HWND, UINT, WPARAM, LPARAM);
    
    void CreateToolbar();
    void LoadPinnedApps();
    void SavePinnedApps();
    void UpdateButtons();
    void RebuildToolbar();
    
    size_t FindButtonByHwnd(HWND hwnd);
    size_t FindButtonByAppId(const std::wstring& appId);
    size_t AddButton(const TaskButton& btn);
    void RemoveButton(size_t index);
    void UpdateButtonState(size_t index);
    
    void OnToolbarClick(int idx);
    void OnToolbarRightClick(int idx, POINT pt);
    void OnToolbarMouseMove(int idx);
    void OnToolbarMouseLeave();
    
    void ShowThumbnail(HWND targetHwnd, int buttonIdx);
    void HideThumbnail();
    void UpdateThumbnail();
    
    void ShowJumpList(HWND targetHwnd, POINT pt);
    void BuildJumpList(HWND hwnd);

    // 进度条 / 覆盖图标 / 缩略图工具栏
    void SetButtonProgress(HWND hwnd, double progress, bool error = false);
    void ClearButtonProgress(HWND hwnd);
    void SetButtonOverlayIcon(HWND hwnd, HICON icon, LPCWSTR desc);
    void SetButtonThumbnailButtons(HWND hwnd, const std::vector<THUMBBUTTON>& buttons);
    void UpdateButtonThumbnailButtons(HWND hwnd, const std::vector<THUMBBUTTON>& buttons);
    void SetButtonThumbnailImageList(HWND hwnd, HIMAGELIST himl);
    void SetButtonThumbnailTooltip(HWND hwnd, LPCWSTR tip);
    void SetButtonTabProperties(HWND hwnd, STPFLAG flags);
    
    HICON GetWindowIcon(HWND hwnd);
    std::wstring GetAppUserModelId(HWND hwnd);
    std::wstring GetAppUserModelIdFromPath(const wchar_t* path);
    std::wstring GetWindowTitle(HWND hwnd);
    std::wstring GetExePath(HWND hwnd);
    void GroupButtons();
    
    // 窗口枚举回调
    static BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam);
    static BOOL CALLBACK EnumThreadWindowsProc(HWND hwnd, LPARAM lParam);
    
    void RefreshRunningWindows();

public:
    TaskbarButtons(HWND parentHwnd, settings::SettingsManager* settings);
    ~TaskbarButtons();
    
    HWND GetToolbar() const { return m_toolbar; }
    void OnSettingsChanged();
    void OnDisplayChange();
    void OnWindowCreated(HWND hwnd);
    void OnWindowDestroyed(HWND hwnd);
    void OnWindowActivated(HWND hwnd);
    void OnTaskbarButtonCreated(HWND hwnd);  // TaskbarButtonCreated 消息
    void SetButtonWidth(int w) { m_buttonWidth = w; RebuildToolbar(); }
};

} // namespace taskbar