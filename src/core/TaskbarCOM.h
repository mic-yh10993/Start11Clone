#pragma once
#include <windows.h>
#include <shobjidl.h>
#include <propkey.h>
#include "PropVariantCompat.h"
#include <vector>
#include <string>
#include <memory>

namespace taskbar {

// ──────────────────────────────────────────────
// ITaskbarList3/4 封装
// ──────────────────────────────────────────────
class TaskbarList {
    ITaskbarList3* m_tbl3 = nullptr;
    ITaskbarList4* m_tbl4 = nullptr;
    bool m_init = false;

    HRESULT EnsureInit() {
        if (m_init) return S_OK;
        HRESULT hr = CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(&m_tbl3));
        if (SUCCEEDED(hr)) {
            hr = m_tbl3->HrInit();
            if (SUCCEEDED(hr)) {
                m_tbl3->QueryInterface(IID_PPV_ARGS(&m_tbl4));
            }
        }
        m_init = SUCCEEDED(hr);
        return hr;
    }

public:
    TaskbarList() = default;
    ~TaskbarList() {
        if (m_tbl4) m_tbl4->Release();
        if (m_tbl3) m_tbl3->Release();
    }

    // 进度条状态
    HRESULT SetProgressState(HWND hwnd, TBPFLAG flags) {
        HRESULT hr = EnsureInit();
        if (SUCCEEDED(hr) && m_tbl3) hr = m_tbl3->SetProgressState(hwnd, flags);
        return hr;
    }

    // 进度值 (0-100)
    HRESULT SetProgressValue(HWND hwnd, ULONGLONG completed, ULONGLONG total) {
        HRESULT hr = EnsureInit();
        if (SUCCEEDED(hr) && m_tbl3) hr = m_tbl3->SetProgressValue(hwnd, completed, total);
        return hr;
    }

    // 覆盖图标
    HRESULT SetOverlayIcon(HWND hwnd, HICON icon, LPCWSTR desc) {
        HRESULT hr = EnsureInit();
        if (SUCCEEDED(hr) && m_tbl3) hr = m_tbl3->SetOverlayIcon(hwnd, icon, desc);
        return hr;
    }

    // 缩略图工具栏 - 添加按钮 (ITaskbarList3::ThumbBarAddButtons)
    HRESULT ThumbBarAddButtons(HWND hwnd, UINT count, THUMBBUTTON* buttons) {
        HRESULT hr = EnsureInit();
        if (SUCCEEDED(hr) && m_tbl3) hr = m_tbl3->ThumbBarAddButtons(hwnd, count, buttons);
        return hr;
    }

    // 缩略图工具栏 - 更新按钮
    HRESULT ThumbBarUpdateButtons(HWND hwnd, UINT count, THUMBBUTTON* buttons) {
        HRESULT hr = EnsureInit();
        if (SUCCEEDED(hr) && m_tbl3) hr = m_tbl3->ThumbBarUpdateButtons(hwnd, count, buttons);
        return hr;
    }

    // 缩略图工具栏 - 设置图像列表
    HRESULT ThumbBarSetImageList(HWND hwnd, HIMAGELIST himl) {
        HRESULT hr = EnsureInit();
        if (SUCCEEDED(hr) && m_tbl3) hr = m_tbl3->ThumbBarSetImageList(hwnd, himl);
        return hr;
    }

    // 缩略图裁剪
    HRESULT SetThumbnailClip(HWND hwnd, RECT* clip) {
        HRESULT hr = EnsureInit();
        if (SUCCEEDED(hr) && m_tbl3) hr = m_tbl3->SetThumbnailClip(hwnd, clip);
        return hr;
    }

    // 缩略图工具提示
    HRESULT SetThumbnailTooltip(HWND hwnd, LPCWSTR tip) {
        HRESULT hr = EnsureInit();
        if (SUCCEEDED(hr) && m_tbl3) hr = m_tbl3->SetThumbnailTooltip(hwnd, tip);
        return hr;
    }

    // 标记为无缩略图 (ITaskbarList4::SetTabProperties)
    HRESULT SetTabProperties(HWND hwnd, STPFLAG flags) {
        HRESULT hr = EnsureInit();
        if (SUCCEEDED(hr) && m_tbl4) hr = m_tbl4->SetTabProperties(hwnd, flags);
        return hr;
    }

    bool IsAvailable() const { return m_init && m_tbl3 != nullptr; }
    bool HasTaskbarList4() const { return m_tbl4 != nullptr; }
};

// ──────────────────────────────────────────────
// Jump List (ICustomDestinationList) 封装
// ──────────────────────────────────────────────
struct JumpItem {
    enum Type { Link, Separator, Category } type = Link;
    std::wstring path;           // 目标路径 (exe/文档/URL)
    std::wstring args;           // 命令行参数
    std::wstring title;          // 显示标题
    std::wstring iconPath;       // 图标路径
    int iconIndex = 0;           // 图标索引
    std::wstring category;       // 自定义分类名 (空=Tasks)
};

class JumpList {
    ICustomDestinationList* m_cdl = nullptr;
    IObjectArray* m_removed = nullptr;
    UINT m_maxSlots = 0;
    bool m_init = false;
    std::wstring m_appUserModelID;

    HRESULT EnsureInit(const wchar_t* appUserModelID) {
        if (m_init && m_appUserModelID == appUserModelID) return S_OK;
        Release();
        m_appUserModelID = appUserModelID;

        HRESULT hr = CoCreateInstance(CLSID_DestinationList, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(&m_cdl));
        if (SUCCEEDED(hr)) {
            hr = m_cdl->BeginList(&m_maxSlots, IID_PPV_ARGS(&m_removed));
        }
        m_init = SUCCEEDED(hr);
        return hr;
    }

    void Release() {
        if (m_removed) { m_removed->Release(); m_removed = nullptr; }
        if (m_cdl) { m_cdl->Release(); m_cdl = nullptr; }
        m_init = false;
    }

public:
    JumpList() = default;
    ~JumpList() { Release(); }

    // 开始构建 Jump List
    HRESULT Begin(const wchar_t* appUserModelID) {
        return EnsureInit(appUserModelID);
    }

    // 添加自定义分类
    HRESULT AppendCategory(LPCWSTR category, const std::vector<JumpItem>& items) {
        if (!m_init) return E_UNEXPECTED;
        IObjectCollection* collection = nullptr;
        HRESULT hr = CoCreateInstance(CLSID_EnumerableObjectCollection, nullptr,
                                      CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&collection));
        if (FAILED(hr)) return hr;

        for (const auto& item : items) {
            IShellLinkW* link = nullptr;
            hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&link));
            if (FAILED(hr)) continue;

            if (!item.path.empty()) link->SetPath(item.path.c_str());
            if (!item.args.empty()) link->SetArguments(item.args.c_str());
            if (!item.title.empty()) {
                IPropertyStore* props = nullptr;
                if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&props)))) {
                    PROPVARIANT pv; InitPropVariantFromString(item.title.c_str(), &pv);
                    props->SetValue(PKEY_Title, pv);
                    PropVariantClear(&pv);
                    props->Release();
                }
            }
            if (!item.iconPath.empty()) link->SetIconLocation(item.iconPath.c_str(), item.iconIndex);

            collection->AddObject(link);
            link->Release();
        }

        hr = m_cdl->AppendCategory(category, collection);
        collection->Release();
        return hr;
    }

    // 添加 Tasks (默认分类)
    HRESULT AddTasks(const std::vector<JumpItem>& items) {
        return AppendCategory(L"Tasks", items);
    }

    // 添加分隔符
    HRESULT AddSeparator(LPCWSTR category) {
        if (!m_init) return E_UNEXPECTED;
        IObjectCollection* collection = nullptr;
        HRESULT hr = CoCreateInstance(CLSID_EnumerableObjectCollection, nullptr,
                                      CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&collection));
        if (FAILED(hr)) return hr;

        IShellLinkW* link = nullptr;
        hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&link));
        if (FAILED(hr)) {
            collection->Release();
            return hr;
        }

        IPropertyStore* props = nullptr;
        if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&props)))) {
            PROPVARIANT pv; InitPropVariantFromBoolean(TRUE, &pv);
            props->SetValue(PKEY_AppUserModel_IsDestListSeparator, pv);
            PropVariantClear(&pv);
            props->Release();
        }

        collection->AddObject(link);
        link->Release();

        hr = m_cdl->AppendCategory(category, collection);
        collection->Release();
        return hr;
    }

    // 提交
    HRESULT Commit() {
        if (!m_init) return E_UNEXPECTED;
        HRESULT hr = m_cdl->CommitList();
        Release();
        return hr;
    }

    // 放弃
    void Abort() { Release(); }

    UINT GetMaxSlots() const { return m_maxSlots; }
    IObjectArray* GetRemovedItems() const { return m_removed; }
    bool IsInitialized() const { return m_init; }
};

// ──────────────────────────────────────────────
// 便捷函数：为任务栏按钮创建缩略图工具栏按钮
// ────────────────────────────────────────────__
inline THUMBBUTTON MakeThumbButton(UINT id, UINT cmd, LPCWSTR tip, HICON icon,
                                   THUMBBUTTONFLAGS flags = THBF_ENABLED) {
    THUMBBUTTON btn = {};
    btn.dwMask = THB_BITMAP | THB_TOOLTIP | THB_FLAGS;
    btn.iId = id;
    btn.hIcon = icon;
    btn.dwFlags = flags;
    if (tip) {
        wcsncpy_s(btn.szTip, tip, ARRAYSIZE(btn.szTip) - 1);
    }
    return btn;
}

} // namespace taskbar