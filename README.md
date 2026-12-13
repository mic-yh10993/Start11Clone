# Start11 Clone - Win11 Style Start Menu & Taskbar

A faithful recreation of **Stardock Start11 v3.0**'s Win11-style Start Menu and Taskbar, built with **WinUI 3** and **Windows App SDK 1.6**.

## ✨ Features

### Start Menu (Win11 Style)
- **Centered/Left-aligned** layout options
- **Search bar** with real-time filtering (apps, settings, files)
- **Pinned Apps** grid (18 slots, 6×3) with drag-to-reorder
- **All Apps** alphabetical list with grouping
- **Recommended/Recent Files** section
- **Power Menu** (Sleep, Shutdown, Restart)
- **User Account** menu (Lock, Sign out, Settings)
- **Mica/Acrylic** backdrop materials
- **Smooth animations** (fade + slide)
- **Keyboard navigation** (Win key, Esc, Arrow keys)

### Taskbar (Win11 Style)
- **Centered icons** by default (configurable to left)
- **Start Button** (Win11 centered style)
- **Search Button** (opens Start Menu search)
- **Task View** (Win+Tab)
- **Widgets** (Win+W)
- **Pinned Apps** with running indicators
- **Running Apps** with active window highlight
- **System Tray** (Network, Volume, Battery, IME)
- **Clock & Date** with calendar flyout
- **Notification Center** (Win+N)
- **Show Desktop** (far right, Win+D)
- **Mica backdrop** with subtle border

## 🏗 Architecture

```
Start11Clone/
├── src/
│   └── Start11Clone/
│       ├── Program.cs              # App entry point, single-instance, hotkeys
│       ├── StartMenuWindow.cs      # Win11 Start Menu implementation
│       ├── TaskbarWindow.cs        # Win11 Taskbar implementation
│       ├── app.manifest            # DPI awareness, admin, Common Controls v6
│       └── Start11Clone.csproj     # Project file (net8.0-windows10.0.19041)
├── .github/workflows/
│   └── build.yml                   # CI/CD pipeline (Windows build)
├── Directory.Build.props           # Shared build configuration
└── README.md
```

## 🚀 Getting Started

### Prerequisites
- **Windows 10 2004+** (Build 19041) or **Windows 11**
- **.NET 8.0 SDK** (8.0.100+)
- **Visual Studio 2022 17.8+** with "Desktop development with C++" and ".NET desktop development" workloads
- **Windows App SDK 1.6** (installed via NuGet)

### Build Locally

```bash
# Clone
git clone https://github.com/Start11Clone/Start11Clone.git
cd Start11Clone

# Restore dependencies
dotnet restore src/Start11Clone/Start11Clone.csproj

# Build (Release, self-contained, single-file)
dotnet build src/Start11Clone/Start11Clone.csproj -c Release -r win10-x64 --self-contained true

# Publish (trimmed, compressed, single .exe ~40-60MB)
dotnet publish src/Start11Clone/Start11Clone.csproj -c Release -r win10-x64 --self-contained true \
  -p:PublishSingleFile=true -p:PublishTrimmed=true -p:TrimMode=partial \
  -o ./publish
```

### Run
```bash
# Requires Administrator for shell integration
./publish/Start11Clone.exe
```

## 🔧 Configuration

### Window Behavior
The app creates two borderless windows:
1. **TaskbarWindow** - Always visible, bottom of screen, `HWND_NOTOPMOST`
2. **StartMenuWindow** - Hidden by default, slides up from bottom on Win key

### Hotkeys
| Key | Action |
|-----|--------|
| `Win` | Toggle Start Menu |
| `Win+S` | Open Start Menu Search |
| `Win+Tab` | Task View |
| `Win+W` | Widgets |
| `Win+N` | Notification Center |
| `Win+D` | Show Desktop |
| `Esc` | Close Start Menu |

### Customization (Planned)
- `appsettings.json` for:
  - Taskbar alignment (Center/Left)
  - Start Menu size
  - Pinned apps persistence
  - Theme (Light/Dark/System)
  - Animation speed

## 📦 CI/CD Pipeline

GitHub Actions workflow (`.github/workflows/build.yml`):

1. **Build** - Windows latest, self-contained, trimmed, single-file
2. **Static Analysis** - Format check, Roslyn analyzers, StyleCop
3. **Tests** - Unit tests with coverage (Windows)
4. **CodeQL** - Security scanning
5. **Dependency Check** - OWASP vulnerability scan
6. **Release** - Auto-create release on version tag (`v*`)

### Build Outputs
- `Start11Clone.exe` (~40-60 MB, single file, no dependencies)
- Runs on any Windows 10/11 without .NET runtime installed

## 🛡 Security & Permissions

- **Manifest**: `requireAdministrator` for shell integration
- **DPI Awareness**: Per-Monitor V2
- **Common Controls**: v6 for modern UI
- **Windows Compatibility**: Declared for Win10/Win11
- **Single Instance**: Global mutex prevents multiple copies

## 🎨 Design References

Based on reverse engineering of **Stardock Start11 v3.0** (PE32, NSIS installer):
- Resource extraction: Icons (6 sizes: 16→128px), Dialogs (10), Version info, Manifest
- NSIS payload analysis: LZMA2 compressed, ~39 MB
- Import table: SHELL32, USER32, COMCTL32, ADVAPI32, ole32, KERNEL32, GDI32
- Win11 Mica/Acrylic materials, rounded corners (12px), centered layout

## 📋 Roadmap

- [ ] Settings persistence (JSON/AppData)
- [ ] Drag & drop pinning from Start Menu to Taskbar
- [ ] Jump Lists (right-click running apps)
- [ ] Virtual Desktops in Task View
- [ ] Widgets board implementation
- [ ] Notification Center with toast history
- [ ] Search indexing (Everything-style)
- [ ] Theme engine (Custom accent colors)
- [ ] Multi-monitor taskbar support
- [ ] Explorer.exe replacement mode (optional)

## 🤝 Contributing

1. Fork the repository
2. Create feature branch (`git checkout -b feature/amazing-feature`)
3. Commit changes (`git commit -m 'Add amazing feature'`)
4. Push to branch (`git push origin feature/amazing-feature`)
5. Open Pull Request

## 📄 License

MIT License - see [LICENSE](LICENSE) for details.

## ⚠️ Disclaimer

This is an **independent recreation** for educational purposes. Not affiliated with Stardock Corporation. Start11® is a trademark of Stardock Corporation.

## 🙏 Acknowledgments

- **Microsoft** - WinUI 3, Windows App SDK, Win32 APIs
- **Stardock** - Start11 design inspiration
- **CommunityToolkit** - WinUI helpers
- **Reverse Engineering** - PE/NSIS analysis techniques