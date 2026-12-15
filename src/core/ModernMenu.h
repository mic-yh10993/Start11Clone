#pragma once
#include <windows.h>
#include <vector>
#include <string>
#include <functional>
#include <memory>

namespace core {

// ──────────────────────────────────────────────
// 现代 OwnerDraw 右键菜单
// 支持：圆角、Mica/亚克力、图标、分隔符、快捷键提示
// ──────────────────────────────────────────────

struct MenuItem {
    enum Type { Normal, Separator, Submenu, Checkable, Radio } type = Normal;
    UINT id = 0;
    std::wstring text;
    std::wstring shortcut;       // 如 "Ctrl+S"
    HICON icon = nullptr;        // 16x16 图标
    bool checked = false;
    bool enabled = true;
    bool isDefault = false;
    std::vector<MenuItem> subItems; // 子菜单
    
    MenuItem() = default;
    MenuItem(UINT id_, const wchar_t* text_, HICON icon_ = nullptr)
        : id(id_), text(text_), icon(icon_) {}
    MenuItem(UINT id_, const wchar_t* text_, const wchar_t* shortcut_, HICON icon_ = nullptr)
        : id(id_), text(text_), shortcut(shortcut_), icon(icon_) {}
    
    // 分隔符构造函数
    MenuItem(Type t) : type(t) {}
};

class ModernMenu {
    std::vector<MenuItem> m_items;
    HWND m_owner = nullptr;
    HWND m_hwnd = nullptr;
    int m_x = 0, m_y = 0;
    int m_width = 200, m_height = 200;
    bool m_rtl = false;
    
    // 视觉设置
    int m_cornerRadius = 8;
    bool m_useMica = true;
    int m_accentColor = 0x0078D4;
    bool m_darkMode = true;
    
    // 内部状态
    int m_hoveredIndex = -1;
    int m_openSubmenuIndex = -1;
    HMENU m_hSubmenu = nullptr;
    HWND m_hSubmenuWnd = nullptr;
    
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK SubclassProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    
    void CreateMenuWindow();
    void CalculateLayout();
    void DrawMenu(HDC hdc);
    void DrawItem(HDC hdc, int index, RECT& rc, bool hovered);
    void DrawSeparator(HDC hdc, RECT& rc);
    int HitTest(int x, int y);
    void ShowSubmenu(int index);
    void HideSubmenu();
    void ApplyMica(HWND hwnd);
    void ApplyRoundedCorners(HWND hwnd);

public:
    ModernMenu(HWND owner, int x, int y, bool darkMode = true);
    ~ModernMenu();
    
    void AddItem(const MenuItem& item) { m_items.push_back(item); }
    void AddSeparator() { m_items.push_back({MenuItem::Separator}); }
    
    // 显示并运行模态循环，返回选中的命令 ID (0=取消)
    int TrackPopup();
    
    // 设置视觉
    void SetCornerRadius(int r) { m_cornerRadius = r; }
    void SetMica(bool use) { m_useMica = use; }
    void SetAccentColor(int c) { m_accentColor = c; }
    void SetDarkMode(bool dark) { m_darkMode = dark; }
};

// ──────────────────────────────────────────────
// 拖拽视觉反馈辅助
// ──────────────────────────────────────────────
class DragVisualHelper {
    HWND m_dragImage = nullptr;
    HWND m_hwnd = nullptr;
    POINT m_offset = {0, 0};
    bool m_visible = false;
    
public:
    DragVisualHelper() = default;
    ~DragVisualHelper() { Hide(); }
    
    // 创建拖拽图像（从图标/位图）
    bool CreateFromIcon(HWND hwnd, HICON icon, POINT cursorPos);
    bool CreateFromBitmap(HWND hwnd, HBITMAP bmp, POINT cursorPos);
    
    // 显示/隐藏/移动
    void Show(POINT cursorPos);
    void Hide();
    void Move(POINT cursorPos);
    void SetOpacity(byte alpha);
    
    bool IsVisible() const { return m_visible; }
};

// ──────────────────────────────────────────────
// 任务栏按钮拖拽插入指示器
// ──────────────────────────────────────────────
class DropIndicator {
    HWND m_hwnd = nullptr;
    bool m_visible = false;
    int m_targetIndex = -1;  // 插入位置
    bool m_before = true;    // true=之前 false=之后
    
public:
    DropIndicator(HWND parentToolbar);
    ~DropIndicator();
    
    void Show(int index, bool before, RECT toolbarRect);
    void Hide();
    void UpdatePosition(int index, bool before, RECT toolbarRect);
    
    bool IsVisible() const { return m_visible; }
    int GetTargetIndex() const { return m_targetIndex; }
    bool IsBefore() const { return m_before; }
};

} // namespace core