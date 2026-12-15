#pragma once
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <vector>
#include <string>
#include <memory>
#include <unordered_map>
#include "core/Settings.h"
#include "core/ModernFlyout.h"

namespace taskbar {

// 托盘图标项
struct TrayIcon {
    HWND hwnd = nullptr;              // 所有者窗口
    UINT id = 0;                      // 图标ID
    HICON hIcon = nullptr;            // 图标句柄
    std::wstring tip;                 // 提示文本
    GUID guid;                        // GUID 标识 (Vista+)
    bool isHidden = false;            // 是否隐藏在溢出区域
    DWORD message = 0;                // 回调消息
    std::wstring exePath;             // 进程路径
};

// DeskBand 项
struct DeskBand {
    CLSID clsid;                      // Band CLSID
    void* pBand = nullptr;            // IDeskBand* 接口
    void* pSite = nullptr;            // IObjectWithSite* 站点接口
    HWND hwnd = nullptr;              // Band 窗口
    std::wstring name;                // 名称
    bool isVisible = true;            // 是否可见
    DWORD dwMode = 0;                 // 显示模式
    DWORD dwBandID = 0;               // Band ID
};

class TrayToolbar {
    HWND m_hwnd = nullptr;                    // 父任务栏窗口
    HWND m_trayToolbar = nullptr;             // 托盘工具栏
    HWND m_clockButton = nullptr;             // 时钟按钮
    HWND m_overflowButton = nullptr;          // 溢出按钮 (▲)
    HWND m_overflowWnd = nullptr;             // 溢出弹出窗口
    settings::SettingsManager* m_settings = nullptr;
    
    std::vector<TrayIcon> m_trayIcons;
    std::vector<DeskBand> m_deskBands;
    HIMAGELIST m_hImageList = nullptr;
    int m_iconSize = 20;
    int m_trayHeight = 40;
    
    // 时钟定时器
    UINT_PTR m_clockTimer = 0;
    std::wstring m_timeFormat = L"HH:mm";
    std::wstring m_dateFormat = L"yyyy/M/d dddd";
    
    // Shell_NotifyIcon 回调消息
    static constexpr UINT TRAY_CALLBACK_MSG = WM_USER + 100;
    static constexpr UINT OVERFLOW_SHOW_TIMER = 1;
    static constexpr UINT OVERFLOW_HIDE_TIMER = 2;
    
    // 现代飞出面板
    std::unique_ptr<core::ModernFlyout> m_flyout;
    
    static LRESULT CALLBACK TraySubclassProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    static LRESULT CALLBACK ClockSubclassProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    static LRESULT CALLBACK OverflowWndProc(HWND, UINT, WPARAM, LPARAM);
    
    void CreateTrayToolbar();
    void CreateClock();
    void CreateOverflowButton();
    void CreateOverflowWindow();
    void RegisterTrayIcons();
    void LoadDeskBands();
    void RebuildTrayToolbar();
    void UpdateClock();
    std::wstring GetCurrentTime();
    std::wstring GetCurrentDate();
    
    // 托盘图标管理
    size_t FindTrayIcon(HWND hwnd, UINT id);
    void AddTrayIcon(const NOTIFYICONDATAW* nid);
    void ModifyTrayIcon(const NOTIFYICONDATAW* nid);
    void RemoveTrayIcon(HWND hwnd, UINT id);
    void OnTrayIconCallback(HWND hwnd, UINT id, UINT msg, WPARAM wp, LPARAM lp);
    
    // 溢出菜单
    void ShowOverflowMenu();
    void HideOverflowMenu();
    void RebuildOverflowMenu();
    void OnOverflowItemClick(int idx);
    
    // DeskBand 管理
    void CreateDeskBand(const CLSID& clsid);
    void DestroyDeskBands();
    void LayoutDeskBands();
    
    // 系统托盘监听 (通过 Shell_NotifyIcon 回调)
    static LRESULT CALLBACK TrayMsgWndProc(HWND, UINT, WPARAM, LPARAM);
    HWND m_trayMsgWnd = nullptr;

public:
    TrayToolbar(HWND parentHwnd, settings::SettingsManager* settings);
    ~TrayToolbar();
    
    HWND GetTrayToolbar() const { return m_trayToolbar; }
    int GetTrayWidth() const;
    void OnSettingsChanged();
    void OnDisplayChange();
    void OnTrayNotify(HWND hwnd, UINT id, UINT msg);
    void SetTimeFormat(const wchar_t* timeFmt, const wchar_t* dateFmt);
    
    // 供 TaskbarWindow 调用的布局方法
    void Layout(int x, int y, int width, int height);
    
    // 托盘图标点击处理
    void OnTrayIconClick(HWND hwnd, UINT id, bool leftClick);
    bool IsSystemTrayIcon(const TrayIcon& icon, core::FlyoutType& outType);
};

} // namespace taskbar
