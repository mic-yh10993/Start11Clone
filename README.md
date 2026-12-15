# Start11Clone

Windows 11 风格的开始菜单和任务栏复刻 — 纯原生 C++17 + Win32 API，无 .NET / WinUI 3 / 任何额外运行时依赖。

![Start11Clone Preview](docs/preview.png)

## ✨ 特性

### 开始菜单
- 🎯 **Win11 居中风格** - 圆角、Mica/亚克力材质、系统强调色
- 📌 **固定应用** - 拖拽排序、右键卸载/固定到任务栏
- 📱 **所有应用** - 字母分组导航、搜索过滤
- 🕒 **最近/推荐** - 自动追踪最近使用、系统推荐
- 🔍 **实时搜索** - 应用/设置/文件/网络搜索
- 🌙 **深/浅色主题** - 跟随系统或手动切换

### 任务栏
- 📍 **居中对齐** - 经典 Win11 布局
- 📌 **固定/运行中指示器** - 清晰的视觉反馈
- 🖼️ **缩略图预览** - 悬停显示窗口预览
- 🔔 **系统托盘** - 时钟、音量、网络、电池、溢出菜单
- 🔧 **AppBar 标准注册** - 不遮挡全屏窗口、多显示器独立任务栏
- ⚡ **自动隐藏** - 可配置动画速度

### 设置中心
- 🎨 **外观** - 主题模式、强调色、圆角半径、Mica/亚克力开关
- ⚙️ **行为** - 自动隐藏、动画速度、标签显示、任务栏位置
- ⌨️ **热键** - 自定义开始菜单/搜索/运行热键
- 🔧 **高级** - 替换系统任务栏、调试日志、开机自启、配置导入导出

## 🏗️ 构建

### 依赖
- CMake 3.20+
- MinGW-w64 (Linux 交叉编译) 或 Visual Studio 2022 (Windows 原生)
- Windows 10 SDK (19041+)

### Linux 交叉编译 (MinGW)
```bash
sudo apt-get install g++-mingw-w64-x86-64 cmake make
cmake -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc \
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ \
  -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres \
  -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_FIND_ROOT_PATH=/usr/x86_64-w64-mingw32
cmake --build build --config Release --parallel
```

### Windows 原生 (MSVC)
```cmd
cmake -B build -DCMAKE_BUILD_TYPE=Release -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
```

### GitHub Actions
推送到 main/master 分支或创建 tag (v*) 自动触发构建，产物上传为 Artifact，tag 时自动创建 Release。

## 📁 项目结构
```
Start11Clone/
├── src/
│   ├── core/           # 核心工具、设置、IPC、DPI/多显示器/Mica/圆角
│   ├── startmenu/      # 开始菜单窗口、应用枚举、搜索、上下文菜单
│   ├── taskbar/        # 任务栏宿主、按钮工具栏、系统托盘
│   └── settings/       # 设置对话框 (PropertySheet)
├── resources/          # 图标、清单、版本资源、RC 文件
├── cmake/              # MinGW 工具链
├── .github/workflows/  # CI/CD
└── CMakeLists.txt
```

## 🛠️ 技术栈
- **语言**: C++17
- **API**: Win32 (user32, shell32, comctl32, dwmapi, uxtheme, shcore)
- **构建**: CMake + MinGW-w64 / MSVC
- **链接**: 静态链接 (-static-libgcc -static-libstdc++ / /MT)
- **DPI**: Per-Monitor DPI v2 (SetProcessDpiAwarenessContext)
- **视觉**: Mica (DWMSBT_MICA)、亚克力 (DWMSBT_ACRYLIC)、圆角 (DWMWCP_ROUND)
- **配置**: 注册表 + INI 双模式，观察者模式热重载

## 📋 系统要求
- Windows 10 2004+ (Build 19041+) - Mica 支持
- Windows 11 21H2+ - 完整亚克力/圆角/原生任务栏替换体验
- x64 处理器

## 📄 许可证
MIT License - 仅供学习研究使用

## 🤝 贡献
欢迎 Issue 和 PR！

---

**免责声明**: 本项目为开源学习项目，非 Stardock Start11 官方产品，不包含任何专有代码。所有实现均为原生 Win32 API 逆向参考与独立重写。