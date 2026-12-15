#pragma once
#include <windows.h>
#include <dwmapi.h>
#include <strsafe.h>
#include <vector>
#include <string>
#include <optional>
#include <shellscalingapi.h>

// MinGW 缺少的 DWM 常量定义
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

#ifndef DWMSBT_NONE
#define DWMSBT_NONE 0
#endif
#ifndef DWMSBT_MICA
#define DWMSBT_MICA 1
#endif
#ifndef DWMSBT_ACRYLIC
#define DWMSBT_ACRYLIC 2
#endif
#ifndef DWMSBT_MICA_ALT
#define DWMSBT_MICA_ALT 3
#endif
#ifndef DWMSBT_TRANSIENTWINDOW
#define DWMSBT_TRANSIENTWINDOW 4
#endif

#ifndef DWMWCP_DEFAULT
#define DWMWCP_DEFAULT 0
#endif
#ifndef DWMWCP_DONOTROUND
#define DWMWCP_DONOTROUND 1
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif
#ifndef DWMWCP_ROUNDSMALL
#define DWMWCP_ROUNDSMALL 3
#endif

// 版本助手宏 (MinGW 缺少 VersionHelpers.h)
#ifndef IsWindows10OrGreater
inline bool IsWindows10OrGreater() {
    OSVERSIONINFOEXW osvi = { sizeof(osvi) };
    osvi.dwMajorVersion = 10;
    osvi.dwMinorVersion = 0;
    DWORDLONG mask = VerSetConditionMask(0, VER_MAJORVERSION, VER_GREATER_EQUAL);
    mask = VerSetConditionMask(mask, VER_MINORVERSION, VER_GREATER_EQUAL);
    return VerifyVersionInfoW(&osvi, VER_MAJORVERSION | VER_MINORVERSION, mask);
}
#endif

namespace util {

// 宽/窄字符串转换
inline std::wstring ToWide(const char* utf8) {
    if (!utf8) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    std::wstring w(len, 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w.data(), len);
    if (!w.empty() && w.back() == 0) w.pop_back();
    return w;
}
inline std::string ToUtf8(const wchar_t* w) {
    if (!w) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(len, 0);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), len, nullptr, nullptr);
    if (!s.empty() && s.back() == 0) s.pop_back();
    return s;
}

// 安全字符串格式化
inline std::wstring Format(const wchar_t* fmt, ...) {
    va_list args, args2;
    va_start(args, fmt);
    va_copy(args2, args);
    int len = _vscwprintf(fmt, args);
    va_end(args);
    std::wstring buf(len + 1, 0);
    vswprintf_s(buf.data(), buf.size(), fmt, args2);
    va_end(args2);
    if (!buf.empty() && buf.back() == 0) buf.pop_back();
    return buf;
}

// 获取模块路径
inline std::wstring GetModulePath() {
    wchar_t buf[MAX_PATH * 4];
    GetModuleFileNameW(nullptr, buf, ARRAYSIZE(buf));
    return buf;
}
inline std::wstring GetModuleDir() {
    auto p = GetModulePath();
    auto pos = p.find_last_of(L'\\');
    return (pos != std::wstring::npos) ? p.substr(0, pos + 1) : L"";
}

// ──────────────────────────────────────────────
// DPI 感知 / 缩放
// ──────────────────────────────────────────────
inline int Scale(int px, UINT dpi) { return MulDiv(px, dpi, 96); }

// Runtime function pointers for DPI APIs (Windows 10+)
using PFN_GetDpiForWindow = UINT (WINAPI*)(HWND);
using PFN_GetDpiForMonitor = HRESULT (WINAPI*)(HMONITOR, MONITOR_DPI_TYPE, UINT*, UINT*);

static inline PFN_GetDpiForWindow GetGetDpiForWindowPtr() {
    static PFN_GetDpiForWindow fn = nullptr;
    if (!fn) {
        HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
        if (hUser32) {
            fn = reinterpret_cast<PFN_GetDpiForWindow>(GetProcAddress(hUser32, "GetDpiForWindow"));
        }
    }
    return fn;
}

static inline PFN_GetDpiForMonitor GetGetDpiForMonitorPtr() {
    static PFN_GetDpiForMonitor fn = nullptr;
    if (!fn) {
        HMODULE hShcore = LoadLibraryW(L"shcore.dll");
        if (hShcore) {
            fn = reinterpret_cast<PFN_GetDpiForMonitor>(GetProcAddress(hShcore, "GetDpiForMonitor"));
        }
    }
    return fn;
}

inline UINT GetWindowDpi(HWND hwnd) {
    auto fn = GetGetDpiForWindowPtr();
    return fn ? fn(hwnd) : 96;
}

inline int ScaleX(int px, HWND hwnd) { return Scale(px, GetWindowDpi(hwnd)); }
inline int ScaleY(int px, HWND hwnd) { return Scale(px, GetWindowDpi(hwnd)); }

inline UINT GetMonitorDpi(HMONITOR monitor) {
    auto fn = GetGetDpiForMonitorPtr();
    UINT dpiX = 96, dpiY = 96;
    if (fn) {
        fn(monitor, MDT_EFFECTIVE_DPI, &dpiX, &dpiY);
    }
    return dpiX;
}

// 设置进程 DPI 感知 (Per-Monitor DPI v2)
inline void SetProcessDpiAwareness() {
    // Windows 10 1703+ 支持 Per-Monitor DPI v2
    typedef HRESULT(WINAPI* PFN_SetProcessDpiAwarenessContext)(DPI_AWARENESS_CONTEXT);
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    if (hUser32) {
        auto fn = reinterpret_cast<PFN_SetProcessDpiAwarenessContext>(GetProcAddress(hUser32, "SetProcessDpiAwarenessContext"));
        if (fn) {
            fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
            return;
        }
    }
    // 回退：SetProcessDpiAwareness
    typedef HRESULT(WINAPI* PFN_SetProcessDpiAwareness)(PROCESS_DPI_AWARENESS);
    HMODULE hShcore = LoadLibraryW(L"shcore.dll");
    if (hShcore) {
        auto fn = reinterpret_cast<PFN_SetProcessDpiAwareness>(GetProcAddress(hShcore, "SetProcessDpiAwareness"));
        if (fn) fn(PROCESS_PER_MONITOR_DPI_AWARE);
        FreeLibrary(hShcore);
    }
}

// ──────────────────────────────────────────────
// 监视器枚举
// ──────────────────────────────────────────────
struct MonitorInfo { 
    HMONITOR h = nullptr; 
    RECT rc = {}; 
    RECT rcWork = {}; 
    bool primary = false;
    UINT dpi = 96;
    float scale = 1.0f;
};
// Helper struct for EnumMonitors callback
struct EnumMonitorsContext {
    std::vector<MonitorInfo>* vec;
    PFN_GetDpiForMonitor fnGetDpiForMonitor;
};

static BOOL CALLBACK EnumMonitorsCallback(HMONITOR h, HDC, LPRECT, LPARAM lParam) {
    auto* ctx = reinterpret_cast<EnumMonitorsContext*>(lParam);
    MONITORINFOEXW mi{ sizeof(mi) };
    GetMonitorInfoW(h, &mi);
    UINT dpiX = 96, dpiY = 96;
    if (ctx->fnGetDpiForMonitor) {
        ctx->fnGetDpiForMonitor(h, MDT_EFFECTIVE_DPI, &dpiX, &dpiY);
    }
    ctx->vec->push_back({ h, mi.rcMonitor, mi.rcWork, (mi.dwFlags & MONITORINFOF_PRIMARY) != 0, dpiX, (float)dpiX / 96.0f });
    return TRUE;
}

inline std::vector<MonitorInfo> EnumMonitors() {
    std::vector<MonitorInfo> vec;
    EnumMonitorsContext ctx{ &vec, GetGetDpiForMonitorPtr() };
    EnumDisplayMonitors(nullptr, nullptr, EnumMonitorsCallback, reinterpret_cast<LPARAM>(&ctx));
    return vec;
}

// 查找包含点的显示器
inline HMONITOR MonitorFromPt(int x, int y) {
    POINT pt = { x, y };
    return MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
}

// 查找包含矩形的显示器
inline HMONITOR MonitorFromRc(const RECT& rc) {
    return MonitorFromRect(&rc, MONITOR_DEFAULTTONEAREST);
}

// ──────────────────────────────────────────────
// Mica / 亚克力 / 圆角 / 强调色
// ──────────────────────────────────────────────
enum class BackdropType : int {
    None = 0,           // DWMSBT_NONE
    Mica = 1,           // DWMSBT_MICA
    Acrylic = 2,        // DWMSBT_ACRYLIC
    MicaAlt = 3,        // DWMSBT_MICA_ALT (Win11 22H2+)
    Transient = 4       // DWMSBT_TRANSIENTWINDOW
};

enum class WindowCorner : int {
    Default = 0,        // DWMWCP_DEFAULT
    DontRound = 1,      // DWMWCP_DONOTROUND
    Round = 2,          // DWMWCP_ROUND
    RoundSmall = 3      // DWMWCP_ROUNDSMALL
};

// 启用 Mica / 亚克力背景
inline bool EnableMica(HWND hwnd, BackdropType type = BackdropType::Mica) {
    if (!IsWindows10OrGreater()) return false; // Win10 2004+ Mica, Win11 Acrylic
    int val = static_cast<int>(type);
    return SUCCEEDED(DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &val, sizeof(val)));
}

// 禁用 Mica/亚克力
inline void DisableMica(HWND hwnd) {
    int val = static_cast<int>(BackdropType::None);
    DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &val, sizeof(val));
}

// 设置窗口圆角
inline bool SetWindowCorner(HWND hwnd, WindowCorner corner = WindowCorner::Round) {
    if (!IsWindows10OrGreater()) return false;
    int val = static_cast<int>(corner);
    return SUCCEEDED(DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &val, sizeof(val)));
}

// 设置非客户区颜色 (标题栏/边框)
inline bool SetNcColor(HWND hwnd, COLORREF color) {
    return SUCCEEDED(DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &color, sizeof(color)));
}

// 设置窗口边框颜色
inline bool SetBorderColor(HWND hwnd, COLORREF color) {
    return SUCCEEDED(DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &color, sizeof(color)));
}

// 启用沉浸式深色模式 (标题栏跟随)
inline bool EnableDarkMode(HWND hwnd, bool enable = true) {
    BOOL val = enable ? TRUE : FALSE;
    return SUCCEEDED(DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &val, sizeof(val)));
}

// 获取系统强调色
inline COLORREF GetSystemAccentColor() {
    DWORD color = 0;
    // Windows 10+ 从注册表读取
    HKEY hk;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", 0, KEY_READ, &hk) == ERROR_SUCCESS) {
        DWORD size = sizeof(color);
        RegGetValueW(hk, nullptr, L"ColorizationColor", RRF_RT_DWORD, nullptr, &color, &size);
        RegCloseKey(hk);
    }
    if (color == 0) color = 0xFF0078D7; // 默认蓝
    // 颜色格式: 0xAABBGGRR (Alpha + BGR)
    BYTE r = color & 0xFF;
    BYTE g = (color >> 8) & 0xFF;
    BYTE b = (color >> 16) & 0xFF;
    return RGB(r, g, b);
}

// 检测系统主题模式
inline int GetSystemThemeMode() { // 0=跟随系统, 1=浅色, 2=深色
    HKEY hk;
    DWORD val = 0, size = sizeof(val);
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_READ, &hk) == ERROR_SUCCESS) {
        RegGetValueW(hk, nullptr, L"AppsUseLightTheme", RRF_RT_DWORD, nullptr, &val, &size);
        RegCloseKey(hk);
    }
    return val ? 1 : 2; // 1=浅色, 0=深色
}

// ──────────────────────────────────────────────
// 简单单例互斥体
// ──────────────────────────────────────────────
class SingleInstance {
    HANDLE m_mutex = nullptr;
public:
    explicit SingleInstance(const wchar_t* name) {
        m_mutex = CreateMutexW(nullptr, TRUE, name);
    }
    ~SingleInstance() { if (m_mutex) CloseHandle(m_mutex); }
    bool AlreadyRunning() const { return GetLastError() == ERROR_ALREADY_EXISTS; }
};

} // namespace util