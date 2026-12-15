#pragma once
#include <windows.h>
#include <string>
#include <functional>
#include <map>

namespace settings {

struct Settings {
    // 外观
    int  themeMode = 0;            // 0=跟随系统 1=浅色 2=深色
    int  accentColor = 0x0078D4;   // 强调色
    int  cornerRadius = 8;         // 圆角半径
    bool useMica = true;           // Mica 材质
    bool useAcrylic = false;       // 亚克力
    // 行为
    bool autoHide = false;
    int  animationSpeed = 150;     // ms
    bool showLabels = true;
    int  taskbarAlignment = 0;     // 0=居中 1=左对齐
    // 快捷键
    UINT hotkeyMod = MOD_WIN;      // MOD_CONTROL|MOD_ALT|MOD_WIN|MOD_SHIFT
    UINT hotkeyVk  = VK_LWIN;      // 默认 Win 键
    // 高级
    bool replaceTaskbar = true;    // 替代系统任务栏
    bool debugLog = false;
    bool autoStart = false;        // 开机自启
    // 多显示器任务栏
    int  multiMonitorMode = 0;     // 0=仅主屏 1=所有屏幕显示相同 2=每屏独立
    bool showTaskbarOnAllMonitors = true;
};

class SettingsManager {
    Settings m_current{};
    std::map<std::wstring, std::function<void(const Settings&)>> m_observers;
    std::wstring m_regPath = L"Software\\Start11Clone";
    std::wstring m_iniPath;

    void LoadFromRegistry();
    void SaveToRegistry() const;
    void SaveToIni() const;
    void ApplyDefaults();

public:
    void LoadFromIni();
    SettingsManager();
    ~SettingsManager();

    const Settings& Get() const { return m_current; }
    void Set(const Settings& s) { m_current = s; Notify(); Save(); }
    template<typename F> void Update(F&& fn) { fn(m_current); Notify(); Save(); }

    // 观察者
    size_t Subscribe(std::function<void(const Settings&)> cb);
    void Unsubscribe(size_t id);

private:
    void Notify();
    void Save();
};

} // namespace settings