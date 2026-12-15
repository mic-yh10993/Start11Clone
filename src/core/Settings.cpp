#include "Settings.h"
#include "Util.h"

namespace settings {

SettingsManager::SettingsManager() {
    m_iniPath = util::GetModuleDir() + L"Start11Clone.ini";
    ApplyDefaults();
    if (GetFileAttributesW(m_regPath.c_str()) != INVALID_FILE_ATTRIBUTES) LoadFromRegistry();
    else LoadFromIni();
}
SettingsManager::~SettingsManager() { Save(); }

void SettingsManager::ApplyDefaults() { m_current = Settings{}; }

void SettingsManager::LoadFromRegistry() {
    HKEY hk;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, m_regPath.c_str(), 0, KEY_READ, &hk) == ERROR_SUCCESS) {
        DWORD type, size;
        size = sizeof(DWORD);
        if (RegGetValueW(hk, nullptr, L"themeMode", RRF_RT_DWORD, &type, &m_current.themeMode, &size) != ERROR_SUCCESS) m_current.themeMode = 0;
        size = sizeof(DWORD);
        if (RegGetValueW(hk, nullptr, L"accentColor", RRF_RT_DWORD, &type, &m_current.accentColor, &size) != ERROR_SUCCESS) m_current.accentColor = 0x0078D4;
        size = sizeof(DWORD);
        if (RegGetValueW(hk, nullptr, L"cornerRadius", RRF_RT_DWORD, &type, &m_current.cornerRadius, &size) != ERROR_SUCCESS) m_current.cornerRadius = 8;
        size = sizeof(DWORD);
        { DWORD v = 1; if (RegGetValueW(hk, nullptr, L"useMica", RRF_RT_DWORD, &type, &v, &size) != ERROR_SUCCESS) v = 1; m_current.useMica = !!v; }
        size = sizeof(DWORD);
        { DWORD v = 0; if (RegGetValueW(hk, nullptr, L"useAcrylic", RRF_RT_DWORD, &type, &v, &size) != ERROR_SUCCESS) v = 0; m_current.useAcrylic = !!v; }
        size = sizeof(DWORD);
        { DWORD v = 0; if (RegGetValueW(hk, nullptr, L"autoHide", RRF_RT_DWORD, &type, &v, &size) != ERROR_SUCCESS) v = 0; m_current.autoHide = !!v; }
        size = sizeof(DWORD);
        if (RegGetValueW(hk, nullptr, L"animationSpeed", RRF_RT_DWORD, &type, &m_current.animationSpeed, &size) != ERROR_SUCCESS) m_current.animationSpeed = 150;
        size = sizeof(DWORD);
        { DWORD v = 1; if (RegGetValueW(hk, nullptr, L"showLabels", RRF_RT_DWORD, &type, &v, &size) != ERROR_SUCCESS) v = 1; m_current.showLabels = !!v; }
        size = sizeof(DWORD);
        if (RegGetValueW(hk, nullptr, L"hotkeyMod", RRF_RT_DWORD, &type, &m_current.hotkeyMod, &size) != ERROR_SUCCESS) m_current.hotkeyMod = MOD_WIN;
        size = sizeof(DWORD);
        if (RegGetValueW(hk, nullptr, L"hotkeyVk", RRF_RT_DWORD, &type, &m_current.hotkeyVk, &size) != ERROR_SUCCESS) m_current.hotkeyVk = VK_LWIN;
        size = sizeof(DWORD);
        { DWORD v = 1; if (RegGetValueW(hk, nullptr, L"replaceTaskbar", RRF_RT_DWORD, &type, &v, &size) != ERROR_SUCCESS) v = 1; m_current.replaceTaskbar = !!v; }
        size = sizeof(DWORD);
        { DWORD v = 0; if (RegGetValueW(hk, nullptr, L"debugLog", RRF_RT_DWORD, &type, &v, &size) != ERROR_SUCCESS) v = 0; m_current.debugLog = !!v; }
        RegCloseKey(hk);
    }
}
void SettingsManager::LoadFromIni() {
    auto getInt = [&](const wchar_t* sec, const wchar_t* key, int def) {
        return GetPrivateProfileIntW(sec, key, def, m_iniPath.c_str());
    };
    auto getBool = [&](const wchar_t* sec, const wchar_t* key, bool def) {
        return GetPrivateProfileIntW(sec, key, def, m_iniPath.c_str()) != 0;
    };
    m_current.themeMode = getInt(L"Appearance", L"ThemeMode", 0);
    m_current.accentColor = getInt(L"Appearance", L"AccentColor", 0x0078D4);
    m_current.cornerRadius = getInt(L"Appearance", L"CornerRadius", 8);
    m_current.useMica = getBool(L"Appearance", L"UseMica", true);
    m_current.useAcrylic = getBool(L"Appearance", L"UseAcrylic", false);
    m_current.autoHide = getBool(L"Behavior", L"AutoHide", false);
    m_current.animationSpeed = getInt(L"Behavior", L"AnimationSpeed", 150);
    m_current.showLabels = getBool(L"Behavior", L"ShowLabels", true);
    m_current.hotkeyMod = getInt(L"Hotkeys", L"Mod", MOD_WIN);
    m_current.hotkeyVk = getInt(L"Hotkeys", L"Vk", VK_LWIN);
    m_current.replaceTaskbar = getBool(L"Advanced", L"ReplaceTaskbar", true);
    m_current.debugLog = getBool(L"Advanced", L"DebugLog", false);
}
void SettingsManager::SaveToRegistry() const {
    HKEY hk;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, m_regPath.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &hk, nullptr) == ERROR_SUCCESS) {
        RegSetKeyValueW(hk, nullptr, L"themeMode", REG_DWORD, &m_current.themeMode, sizeof(DWORD));
        RegSetKeyValueW(hk, nullptr, L"accentColor", REG_DWORD, &m_current.accentColor, sizeof(DWORD));
        RegSetKeyValueW(hk, nullptr, L"cornerRadius", REG_DWORD, &m_current.cornerRadius, sizeof(DWORD));
        { DWORD v = m_current.useMica; RegSetKeyValueW(hk, nullptr, L"useMica", REG_DWORD, &v, sizeof(DWORD)); }
        { DWORD v = m_current.useAcrylic; RegSetKeyValueW(hk, nullptr, L"useAcrylic", REG_DWORD, &v, sizeof(DWORD)); }
        { DWORD v = m_current.autoHide; RegSetKeyValueW(hk, nullptr, L"autoHide", REG_DWORD, &v, sizeof(DWORD)); }
        RegSetKeyValueW(hk, nullptr, L"animationSpeed", REG_DWORD, &m_current.animationSpeed, sizeof(DWORD));
        { DWORD v = m_current.showLabels; RegSetKeyValueW(hk, nullptr, L"showLabels", REG_DWORD, &v, sizeof(DWORD)); }
        RegSetKeyValueW(hk, nullptr, L"hotkeyMod", REG_DWORD, &m_current.hotkeyMod, sizeof(DWORD));
        RegSetKeyValueW(hk, nullptr, L"hotkeyVk", REG_DWORD, &m_current.hotkeyVk, sizeof(DWORD));
        { DWORD v = m_current.replaceTaskbar; RegSetKeyValueW(hk, nullptr, L"replaceTaskbar", REG_DWORD, &v, sizeof(DWORD)); }
        { DWORD v = m_current.debugLog; RegSetKeyValueW(hk, nullptr, L"debugLog", REG_DWORD, &v, sizeof(DWORD)); }
        RegCloseKey(hk);
    }
}
void SettingsManager::SaveToIni() const {
    auto wInt = [&](const wchar_t* sec, const wchar_t* key, int v) {
        wchar_t buf[32]; swprintf_s(buf, L"%d", v);
        WritePrivateProfileStringW(sec, key, buf, m_iniPath.c_str());
    };
    auto wBool = [&](const wchar_t* sec, const wchar_t* key, bool v) {
        WritePrivateProfileStringW(sec, key, v ? L"1" : L"0", m_iniPath.c_str());
    };
    wInt(L"Appearance", L"ThemeMode", m_current.themeMode);
    wInt(L"Appearance", L"AccentColor", m_current.accentColor);
    wInt(L"Appearance", L"CornerRadius", m_current.cornerRadius);
    wBool(L"Appearance", L"UseMica", m_current.useMica);
    wBool(L"Appearance", L"UseAcrylic", m_current.useAcrylic);
    wBool(L"Behavior", L"AutoHide", m_current.autoHide);
    wInt(L"Behavior", L"AnimationSpeed", m_current.animationSpeed);
    wBool(L"Behavior", L"ShowLabels", m_current.showLabels);
    wInt(L"Hotkeys", L"Mod", m_current.hotkeyMod);
    wInt(L"Hotkeys", L"Vk", m_current.hotkeyVk);
    wBool(L"Advanced", L"ReplaceTaskbar", m_current.replaceTaskbar);
    wBool(L"Advanced", L"DebugLog", m_current.debugLog);
}
void SettingsManager::Save() {
    SaveToRegistry();
    SaveToIni();
}
void SettingsManager::Notify() {
    for (auto& [_, cb] : m_observers) cb(m_current);
}
size_t SettingsManager::Subscribe(std::function<void(const Settings&)> cb) {
    static size_t nextId = 1;
    size_t id = nextId++;
    m_observers[std::to_wstring(id)] = std::move(cb);
    return id;
}
void SettingsManager::Unsubscribe(size_t id) {
    m_observers.erase(std::to_wstring(id));
}

} // namespace settings