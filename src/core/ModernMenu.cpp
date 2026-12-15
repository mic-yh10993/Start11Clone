#include "ModernMenu.h"
#include <dwmapi.h>
#include <uxtheme.h>
#include <vsstyle.h>
#include <vssym32.h>
#include <algorithm>
#include <windowsx.h>  // for GET_X_LPARAM, GET_Y_LPARAM

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")

// DWM constants for MinGW compatibility
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMSBT_MICA
#define DWMSBT_MICA 2
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif
#ifndef DWM_SYSTEMBACKDROP_TYPE
#define DWM_SYSTEMBACKDROP_TYPE int
#endif
#ifndef DWM_WINDOW_CORNER_PREFERENCE
#define DWM_WINDOW_CORNER_PREFERENCE int
#endif

using namespace core;

// ──────────────────────────────────────────────
// ModernMenu 实现
// ──────────────────────────────────────────────

struct MenuItemData {
    std::vector<MenuItem> items;
    int hoveredIndex = -1;
    int openSubmenuIndex = -1;
    int cornerRadius = 8;
    bool useMica = true;
    int accentColor = 0x0078D4;
    bool darkMode = true;
    HWND owner = nullptr;
    int itemHeight = 32;
    int iconSize = 16;
    int padding = 12;
    int shortcutOffset = 150;
};

static std::unique_ptr<MenuItemData> g_menuData;

ModernMenu::ModernMenu(HWND owner, int x, int y, bool darkMode)
    : m_owner(owner), m_x(x), m_y(y), m_darkMode(darkMode) {
    g_menuData = std::make_unique<MenuItemData>();
    g_menuData->owner = owner;
    g_menuData->darkMode = darkMode;
}

ModernMenu::~ModernMenu() {
    if (m_hSubmenuWnd) DestroyWindow(m_hSubmenuWnd);
    if (m_hSubmenu) DestroyMenu(m_hSubmenu);
    g_menuData.reset();
}

void ModernMenu::CreateMenuWindow() {
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DROPSHADOW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr; // 透明背景，自己绘制
    wc.lpszClassName = L"Start11Clone_ModernMenu";
    wc.hIcon = nullptr;
    wc.hIconSm = nullptr;
    RegisterClassExW(&wc);

    // 先计算大致大小
    CalculateLayout();

    m_hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        wc.lpszClassName, L"", WS_POPUP,
        m_x, m_y, m_width, m_height,
        nullptr, nullptr, wc.hInstance, this);

    SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    
    // 设置圆角
    ApplyRoundedCorners(m_hwnd);
    
    // 应用 Mica
    if (m_useMica) ApplyMica(m_hwnd);
    
    // 分层窗口用于淡入动画
    SetLayeredWindowAttributes(m_hwnd, 0, 0, LWA_ALPHA);
}

void ModernMenu::CalculateLayout() {
    if (!g_menuData) return;
    
    HDC hdc = GetDC(nullptr);
    HFONT font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HFONT oldFont = (HFONT)SelectObject(hdc, font);
    
    int maxWidth = 200;
    for (const auto& item : g_menuData->items) {
        if (item.type == MenuItem::Separator) continue;
        
        SIZE textSize;
        GetTextExtentPoint32W(hdc, item.text.c_str(), (int)item.text.length(), &textSize);
        int itemWidth = g_menuData->padding * 2 + g_menuData->iconSize + 8 + textSize.cx;
        if (!item.shortcut.empty()) {
            SIZE scSize;
            GetTextExtentPoint32W(hdc, item.shortcut.c_str(), (int)item.shortcut.length(), &scSize);
            itemWidth += 16 + scSize.cx;
        }
        maxWidth = std::max(maxWidth, itemWidth);
    }
    
    int itemCount = 0;
    for (const auto& item : g_menuData->items) {
        if (item.type != MenuItem::Separator) itemCount++;
    }
    
    int height = itemCount * g_menuData->itemHeight + 
                 std::count_if(g_menuData->items.begin(), g_menuData->items.end(),
                     [](const MenuItem& i) { return i.type == MenuItem::Separator; }) * 8;
    height += 8; // 上下边距
    
    m_width = maxWidth + 16;
    m_height = height;
    
    SelectObject(hdc, oldFont);
    DeleteObject(font);
    ReleaseDC(nullptr, hdc);
}

int ModernMenu::TrackPopup() {
    CreateMenuWindow();
    ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);
    
    // 淡入动画
    for (int a = 0; a <= 255; a += 17) {
        SetLayeredWindowAttributes(m_hwnd, 0, (BYTE)a, LWA_ALPHA);
        Sleep(1);
    }
    SetLayeredWindowAttributes(m_hwnd, 0, 255, LWA_ALPHA);
    
    // 模态消息循环
    MSG msg;
    int result = 0;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            result = 0;
            break;
        }
        if (msg.message == WM_USER + 100) { // 自定义消息：菜单项选中
            result = (int)msg.wParam;
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    
    // 淡出
    for (int a = 255; a >= 0; a -= 17) {
        SetLayeredWindowAttributes(m_hwnd, 0, (BYTE)a, LWA_ALPHA);
        Sleep(1);
    }
    
    DestroyWindow(m_hwnd);
    m_hwnd = nullptr;
    return result;
}

LRESULT CALLBACK ModernMenu::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = reinterpret_cast<ModernMenu*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self && msg != WM_NCCREATE) return DefWindowProcW(hwnd, msg, wp, lp);
    
    switch (msg) {
    case WM_NCCREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        if (self) self->DrawMenu(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp);
        int y = GET_Y_LPARAM(lp);
        int idx = self->HitTest(x, y);
        if (idx != self->m_hoveredIndex) {
            self->m_hoveredIndex = idx;
            self->HideSubmenu();
            if (idx >= 0 && idx < (int)g_menuData->items.size() && 
                g_menuData->items[idx].type == MenuItem::Submenu) {
                self->ShowSubmenu(idx);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE: {
        self->m_hoveredIndex = -1;
        self->HideSubmenu();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONUP: {
        int x = GET_X_LPARAM(lp);
        int y = GET_Y_LPARAM(lp);
        int idx = self->HitTest(x, y);
        if (idx >= 0 && idx < (int)g_menuData->items.size()) {
            auto& item = g_menuData->items[idx];
            if (item.enabled && item.type != MenuItem::Separator && item.type != MenuItem::Submenu) {
                PostMessageW(hwnd, WM_USER + 100, item.id, 0);
            }
        }
        return 0;
    }
    case WM_KEYDOWN: {
        if (wp == VK_DOWN || wp == VK_UP) {
            int dir = (wp == VK_DOWN) ? 1 : -1;
            int newIdx = self->m_hoveredIndex + dir;
            while (newIdx >= 0 && newIdx < (int)g_menuData->items.size()) {
                if (g_menuData->items[newIdx].type != MenuItem::Separator && 
                    g_menuData->items[newIdx].enabled) {
                    self->m_hoveredIndex = newIdx;
                    self->HideSubmenu();
                    if (g_menuData->items[newIdx].type == MenuItem::Submenu) {
                        self->ShowSubmenu(newIdx);
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                    break;
                }
                newIdx += dir;
            }
        } else if (wp == VK_RETURN && self->m_hoveredIndex >= 0) {
            auto& item = g_menuData->items[self->m_hoveredIndex];
            if (item.enabled && item.type != MenuItem::Separator && item.type != MenuItem::Submenu) {
                PostMessageW(hwnd, WM_USER + 100, item.id, 0);
            }
        } else if (wp == VK_ESCAPE) {
            PostMessageW(hwnd, WM_USER + 100, 0, 0);
        } else if (wp == VK_RIGHT && self->m_hoveredIndex >= 0) {
            if (g_menuData->items[self->m_hoveredIndex].type == MenuItem::Submenu) {
                self->ShowSubmenu(self->m_hoveredIndex);
            }
        } else if (wp == VK_LEFT) {
            self->HideSubmenu();
        }
        return 0;
    }
    case WM_DESTROY: {
        self->HideSubmenu();
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void ModernMenu::DrawMenu(HDC hdc) {
    if (!g_menuData) return;
    
    RECT rc;
    GetClientRect(m_hwnd, &rc);
    
    // 背景
    COLORREF bgColor = m_darkMode ? RGB(32, 32, 32) : RGB(245, 245, 245);
    HBRUSH bgBrush = CreateSolidBrush(bgColor);
    FillRect(hdc, &rc, bgBrush);
    DeleteObject(bgBrush);
    
    // 绘制边框
    COLORREF borderColor = m_darkMode ? RGB(60, 60, 60) : RGB(200, 200, 200);
    HPEN borderPen = CreatePen(PS_SOLID, 1, borderColor);
    HPEN oldPen = (HPEN)SelectObject(hdc, borderPen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    
    // 手动绘制圆角矩形
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, m_cornerRadius, m_cornerRadius);
    
    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBrush);
    DeleteObject(borderPen);
    
    // 绘制菜单项
    int y = 4;
    HFONT font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HFONT oldFont = (HFONT)SelectObject(hdc, font);
    
    SetBkMode(hdc, TRANSPARENT);
    
    for (size_t i = 0; i < g_menuData->items.size(); ++i) {
        const auto& item = g_menuData->items[i];
        RECT itemRc = { 4, y, rc.right - 4, y + g_menuData->itemHeight };
        
        if (item.type == MenuItem::Separator) {
            DrawSeparator(hdc, itemRc);
            y += 8;
            continue;
        }
        
        bool hovered = (int)i == m_hoveredIndex;
        DrawItem(hdc, (int)i, itemRc, hovered);
        y += g_menuData->itemHeight;
    }
    
    SelectObject(hdc, oldFont);
    DeleteObject(font);
}

void ModernMenu::DrawItem(HDC hdc, int index, RECT& rc, bool hovered) {
    if (!g_menuData) return;
    const auto& item = g_menuData->items[index];
    
    // 悬停/选中背景
    if (hovered) {
        COLORREF hoverColor = m_darkMode ? RGB(60, 60, 60) : RGB(220, 220, 220);
        HBRUSH hoverBrush = CreateSolidBrush(hoverColor);
        HPEN oldPen = (HPEN)SelectObject(hdc, GetStockObject(NULL_PEN));
        HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, hoverBrush);
        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 4, 4);
        SelectObject(hdc, oldPen);
        SelectObject(hdc, oldBrush);
        DeleteObject(hoverBrush);
    }
    
    // 图标
    int iconX = rc.left + g_menuData->padding;
    int iconY = rc.top + (rc.bottom - rc.top - g_menuData->iconSize) / 2;
    if (item.icon) {
        DrawIconEx(hdc, iconX, iconY, item.icon, g_menuData->iconSize, g_menuData->iconSize, 
                   0, nullptr, DI_NORMAL);
    }
    
    // 文本
    COLORREF textColor = m_darkMode ? RGB(255, 255, 255) : RGB(0, 0, 0);
    if (!item.enabled) textColor = m_darkMode ? RGB(128, 128, 128) : RGB(160, 160, 160);
    SetTextColor(hdc, textColor);
    
    RECT textRc = rc;
    textRc.left = iconX + g_menuData->iconSize + 8;
    textRc.right -= 4;
    DrawTextW(hdc, item.text.c_str(), -1, &textRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    
    // 快捷键提示
    if (!item.shortcut.empty()) {
        COLORREF scColor = m_darkMode ? RGB(180, 180, 180) : RGB(100, 100, 100);
        SetTextColor(hdc, scColor);
        
        RECT scRc = rc;
        scRc.right -= g_menuData->padding;
        scRc.left = scRc.right - g_menuData->shortcutOffset;
        DrawTextW(hdc, item.shortcut.c_str(), -1, &scRc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
    
    // 复选标记 / 默认指示
    if (item.checked) {
        // 简单绘制一个勾号
        HPEN checkPen = CreatePen(PS_SOLID, 2, m_accentColor);
        HPEN oldPen = (HPEN)SelectObject(hdc, checkPen);
        int cx = iconX + g_menuData->iconSize / 2;
        int cy = iconY + g_menuData->iconSize / 2;
        MoveToEx(hdc, cx - 3, cy, nullptr);
        LineTo(hdc, cx - 1, cy + 2);
        LineTo(hdc, cx + 3, cy - 2);
        SelectObject(hdc, oldPen);
        DeleteObject(checkPen);
    } else if (item.isDefault) {
        // 默认项加粗（已经通过字体处理）
    }
    
    // 子菜单指示箭头
    if (item.type == MenuItem::Submenu) {
        COLORREF arrowColor = m_darkMode ? RGB(200, 200, 200) : RGB(80, 80, 80);
        HPEN arrowPen = CreatePen(PS_SOLID, 2, arrowColor);
        HPEN oldPen = (HPEN)SelectObject(hdc, arrowPen);
        int ax = rc.right - 16;
        int ay = rc.top + (rc.bottom - rc.top) / 2;
        MoveToEx(hdc, ax - 4, ay - 4, nullptr);
        LineTo(hdc, ax, ay);
        LineTo(hdc, ax - 4, ay + 4);
        SelectObject(hdc, oldPen);
        DeleteObject(arrowPen);
    }
}

void ModernMenu::DrawSeparator(HDC hdc, RECT& rc) {
    COLORREF sepColor = m_darkMode ? RGB(60, 60, 60) : RGB(200, 200, 200);
    HPEN sepPen = CreatePen(PS_SOLID, 1, sepColor);
    HPEN oldPen = (HPEN)SelectObject(hdc, sepPen);
    int y = rc.top + rc.bottom / 2;
    MoveToEx(hdc, rc.left + 16, y, nullptr);
    LineTo(hdc, rc.right - 16, y);
    SelectObject(hdc, oldPen);
    DeleteObject(sepPen);
}

int ModernMenu::HitTest(int x, int y) {
    if (!g_menuData) return -1;
    
    int itemY = 4;
    for (size_t i = 0; i < g_menuData->items.size(); ++i) {
        const auto& item = g_menuData->items[i];
        int h = (item.type == MenuItem::Separator) ? 8 : g_menuData->itemHeight;
        if (y >= itemY && y < itemY + h) {
            if (item.type == MenuItem::Separator || !item.enabled) return -1;
            return (int)i;
        }
        itemY += h;
    }
    return -1;
}

void ModernMenu::ShowSubmenu(int index) {
    if (index < 0 || index >= (int)g_menuData->items.size()) return;
    auto& item = g_menuData->items[index];
    if (item.type != MenuItem::Submenu || item.subItems.empty()) return;
    
    HideSubmenu();
    
    RECT rc;
    GetWindowRect(m_hwnd, &rc);
    int x = rc.right;
    int y = rc.top + 4 + index * g_menuData->itemHeight;
    
    // 创建子菜单窗口（简化：用标准菜单）
    m_hSubmenu = CreatePopupMenu();
    for (const auto& sub : item.subItems) {
        if (sub.type == MenuItem::Separator) {
            AppendMenuW(m_hSubmenu, MF_SEPARATOR, 0, nullptr);
        } else {
            AppendMenuW(m_hSubmenu, MF_STRING | (sub.enabled ? 0 : MF_GRAYED), sub.id, sub.text.c_str());
        }
    }
    
    TrackPopupMenu(m_hSubmenu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON,
        x, y, 0, m_owner, nullptr);
    
    m_openSubmenuIndex = index;
}

void ModernMenu::HideSubmenu() {
    if (m_hSubmenu) {
        DestroyMenu(m_hSubmenu);
        m_hSubmenu = nullptr;
    }
    m_openSubmenuIndex = -1;
}

void ModernMenu::ApplyMica(HWND hwnd) {
    // Mica 效果
    DWM_SYSTEMBACKDROP_TYPE backdrop = DWMSBT_MICA;
    DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));
}

void ModernMenu::ApplyRoundedCorners(HWND hwnd) {
    DWM_WINDOW_CORNER_PREFERENCE pref = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &pref, sizeof(pref));
}

// ──────────────────────────────────────────────
// DragVisualHelper 实现
// ──────────────────────────────────────────────

bool DragVisualHelper::CreateFromIcon(HWND hwnd, HICON icon, POINT cursorPos) {
    m_hwnd = hwnd;
    
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"Start11Clone_DragImage";
    RegisterClassExW(&wc);
    
    ICONINFO ii;
    GetIconInfo(icon, &ii);
    
    BITMAP bm;
    GetObject(ii.hbmColor ? ii.hbmColor : ii.hbmMask, sizeof(bm), &bm);
    
    m_dragImage = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
        wc.lpszClassName, L"", WS_POPUP,
        cursorPos.x - m_offset.x, cursorPos.y - m_offset.y,
        bm.bmWidth, bm.bmHeight,
        nullptr, nullptr, wc.hInstance, nullptr);
    
    if (ii.hbmColor) {
        HDC hdc = GetDC(m_dragImage);
        HDC hdcMem = CreateCompatibleDC(hdc);
        SelectObject(hdcMem, ii.hbmColor);
        BitBlt(hdc, 0, 0, bm.bmWidth, bm.bmHeight, hdcMem, 0, 0, SRCCOPY);
        DeleteDC(hdcMem);
        ReleaseDC(m_dragImage, hdc);
    }
    
    SetLayeredWindowAttributes(m_dragImage, 0, 200, LWA_ALPHA);
    
    if (ii.hbmColor) DeleteObject(ii.hbmColor);
    if (ii.hbmMask) DeleteObject(ii.hbmMask);
    
    m_offset = { bm.bmWidth / 2, bm.bmHeight / 2 };
    return true;
}

bool DragVisualHelper::CreateFromBitmap(HWND hwnd, HBITMAP bmp, POINT cursorPos) {
    m_hwnd = hwnd;
    
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"Start11Clone_DragImage";
    RegisterClassExW(&wc);
    
    BITMAP bm;
    GetObject(bmp, sizeof(bm), &bm);
    
    m_dragImage = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
        wc.lpszClassName, L"", WS_POPUP,
        cursorPos.x - m_offset.x, cursorPos.y - m_offset.y,
        bm.bmWidth, bm.bmHeight,
        nullptr, nullptr, wc.hInstance, nullptr);
    
    HDC hdc = GetDC(m_dragImage);
    HDC hdcMem = CreateCompatibleDC(hdc);
    SelectObject(hdcMem, bmp);
    BitBlt(hdc, 0, 0, bm.bmWidth, bm.bmHeight, hdcMem, 0, 0, SRCCOPY);
    DeleteDC(hdcMem);
    ReleaseDC(m_dragImage, hdc);
    
    SetLayeredWindowAttributes(m_dragImage, 0, 200, LWA_ALPHA);
    
    m_offset = { bm.bmWidth / 2, bm.bmHeight / 2 };
    return true;
}

void DragVisualHelper::Show(POINT cursorPos) {
    if (m_dragImage) {
        SetWindowPos(m_dragImage, HWND_TOPMOST, 
            cursorPos.x - m_offset.x, cursorPos.y - m_offset.y,
            0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        m_visible = true;
    }
}

void DragVisualHelper::Hide() {
    if (m_dragImage) {
        DestroyWindow(m_dragImage);
        m_dragImage = nullptr;
    }
    m_visible = false;
}

void DragVisualHelper::Move(POINT cursorPos) {
    if (m_dragImage && m_visible) {
        SetWindowPos(m_dragImage, HWND_TOPMOST, 
            cursorPos.x - m_offset.x, cursorPos.y - m_offset.y,
            0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

void DragVisualHelper::SetOpacity(byte alpha) {
    if (m_dragImage) {
        SetLayeredWindowAttributes(m_dragImage, 0, alpha, LWA_ALPHA);
    }
}

// ──────────────────────────────────────────────
// DropIndicator 实现
// ──────────────────────────────────────────────

DropIndicator::DropIndicator(HWND parentToolbar) {
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"Start11Clone_DropIndicator";
    RegisterClassExW(&wc);
    
    m_hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
        wc.lpszClassName, L"", WS_POPUP,
        0, 0, 4, 40,
        parentToolbar, nullptr, wc.hInstance, nullptr);
    
    // 绘制插入指示器（垂直线 + 顶部/底部三角形）
    HDC hdc = GetDC(m_hwnd);
    RECT rc;
    GetClientRect(m_hwnd, &rc);
    
    // 创建位图
    HDC hdcMem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HBITMAP oldBmp = (HBITMAP)SelectObject(hdcMem, bmp);
    
    // 清除背景（透明）
    HBRUSH transBrush = CreateSolidBrush(RGB(0, 0, 0));
    FillRect(hdcMem, &rc, transBrush);
    DeleteObject(transBrush);
    SetBkMode(hdcMem, TRANSPARENT);
    
    // 绘制垂直线
    HPEN linePen = CreatePen(PS_SOLID, 3, RGB(0, 120, 212));
    HPEN oldPen = (HPEN)SelectObject(hdcMem, linePen);
    int cx = rc.right / 2;
    MoveToEx(hdcMem, cx, 0, nullptr);
    LineTo(hdcMem, cx, rc.bottom);
    SelectObject(hdcMem, oldPen);
    DeleteObject(linePen);
    
    // 绘制顶部三角形（插入之前）
    POINT triBefore[] = { {cx - 6, 6}, {cx, 0}, {cx + 6, 6} };
    HBRUSH triBrush = CreateSolidBrush(RGB(0, 120, 212));
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdcMem, triBrush);
    Polygon(hdcMem, triBefore, 3);
    SelectObject(hdcMem, oldBrush);
    DeleteObject(triBrush);
    
    // 绘制底部三角形（插入之后）
    POINT triAfter[] = { {cx - 6, rc.bottom - 6}, {cx, rc.bottom}, {cx + 6, rc.bottom - 6} };
    triBrush = CreateSolidBrush(RGB(0, 120, 212));
    oldBrush = (HBRUSH)SelectObject(hdcMem, triBrush);
    Polygon(hdcMem, triAfter, 3);
    SelectObject(hdcMem, oldBrush);
    DeleteObject(triBrush);
    
    // 设置到分层窗口
    SetLayeredWindowAttributes(m_hwnd, 0, 230, LWA_ALPHA);
    
    SelectObject(hdcMem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(hdcMem);
    ReleaseDC(m_hwnd, hdc);
}

DropIndicator::~DropIndicator() {
    if (m_hwnd) DestroyWindow(m_hwnd);
}

void DropIndicator::Show(int index, bool before, RECT toolbarRect) {
    m_targetIndex = index;
    m_before = before;
    m_visible = true;
    UpdatePosition(index, before, toolbarRect);
    ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);
}

void DropIndicator::Hide() {
    if (m_hwnd) ShowWindow(m_hwnd, SW_HIDE);
    m_visible = false;
    m_targetIndex = -1;
}

void DropIndicator::UpdatePosition(int index, bool before, RECT toolbarRect) {
    m_targetIndex = index;
    m_before = before;
    
    if (m_hwnd) {
        // 计算按钮位置（简化：平均分布）
        int btnCount = (toolbarRect.right - toolbarRect.left) / 44; // 大致按钮宽度
        if (btnCount <= 0) btnCount = 1;
        
        int btnWidth = (toolbarRect.right - toolbarRect.left) / btnCount;
        int x = toolbarRect.left + index * btnWidth;
        if (!before && index >= 0) x += btnWidth;
        
        // 转换为屏幕坐标
        POINT pt = { x, toolbarRect.top };
        ClientToScreen(GetParent(m_hwnd), &pt);
        
        SetWindowPos(m_hwnd, HWND_TOPMOST, pt.x - 2, pt.y, 4, toolbarRect.bottom - toolbarRect.top,
                    SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
}