using Microsoft.UI.Composition;
using Microsoft.UI.Windowing;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Primitives;
using Microsoft.UI.Xaml.Hosting;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Media.Animation;
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Diagnostics;
using System.Linq;
using System.Runtime.InteropServices;
using Windows.Foundation;
using Windows.System;
using Windows.UI;
using WinRT.Interop;

namespace Start11Clone
{
    /// <summary>
    /// Win11-style Taskbar Window
    /// Features: Centered icons, Start button, Search, Task View, Widgets, Pinned apps, Running apps, System tray, Clock/Date, Notification center
    /// </summary>
    public sealed partial class TaskbarWindow : Window
    {
        private IntPtr _hwnd;
        private AppWindow _appWindow;
        private OverlappedPresenter _presenter;
        
        // UI Elements
        private Grid _rootGrid;
        private Border _taskbarBorder;
        private Button _startButton;
        private Button _searchButton;
        private Button _taskViewButton;
        private Button _widgetsButton;
        private ItemsControl _pinnedAppsPanel;
        private ItemsControl _runningAppsPanel;
        private Border _systemTrayBorder;
        private TextBlock _clockText;
        private TextBlock _dateText;
        private Button _notificationButton;
        private Button _showDesktopButton;
        
        // State
        private ObservableCollection<TaskbarItem> _pinnedItems = new();
        private ObservableCollection<RunningApp> _runningApps = new();
        private DispatcherTimer _clockTimer;
        private bool _isStartMenuOpen = false;

        public TaskbarWindow()
        {
            InitializeWindow();
            InitializeUI();
            SetupWindowBehavior();
            LoadPinnedApps();
            StartClockTimer();
            RegisterForTaskbarMessages();
        }

        private void InitializeWindow()
        {
            _hwnd = WindowNative.GetWindowHandle(this);
            var windowId = WinRT.Interop.Win32Interop.GetWindowIdFromWindow(_hwnd);
            _appWindow = AppWindow.GetFromWindowId(windowId);
            _presenter = _appWindow.Presenter as OverlappedPresenter;

            this.Title = "Taskbar";
            this.SystemBackdrop = new Microsoft.UI.Xaml.Media.MicaBackdrop { Kind = Microsoft.UI.Xaml.Media.MicaKind.Base };
            
            // Position at bottom of screen
            var screenWidth = GetScreenWidth();
            var screenHeight = GetScreenHeight();
            var taskbarHeight = 48;
            
            _appWindow.MoveAndResize(new Windows.Graphics.RectInt32(
                0, screenHeight - taskbarHeight, screenWidth, taskbarHeight));
            
            // Window behavior - taskbar style
            _presenter.IsResizable = false;
            _presenter.IsMaximizable = false;
            _presenter.IsMinimizable = false;
            _presenter.SetBorderAndTitleBar(false, false);
            _presenter.IsAlwaysOnTop = true;
            
            // Set window to be behind other windows but above desktop
            SetWindowPos(_hwnd, new IntPtr(-2), 0, 0, 0, 0, 0x0001 | 0x0002 | 0x0010); // HWND_NOTOPMOST, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE
            
            this.Closed += OnClosed;
        }

        private void InitializeUI()
        {
            _rootGrid = new Grid
            {
                Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent),
                Height = 48
            };

            _taskbarBorder = new Border
            {
                Background = new SolidColorBrush(ColorFromArgb(200, 20, 20, 20)),
                BorderBrush = new SolidColorBrush(ColorFromArgb(60, 255, 255, 255)),
                BorderThickness = new Thickness(0, 1, 0, 0),
                Height = 48,
                VerticalAlignment = VerticalAlignment.Bottom
            };

            var mainGrid = new Grid
            {
                Margin = new Thickness(8, 0, 8, 0)
            };
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // Start button
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // Search
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // Task View
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // Widgets
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) }); // Center spacer (for centered icons)
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // Pinned apps
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // Running apps
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) }); // Center spacer
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // System tray
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // Clock/Date
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // Notification
            mainGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // Show Desktop

            // Start Button (Win11 style - centered by default)
            _startButton = CreateIconButton("\uE70F", "开始", 40, 40, OnStartClick);
            _startButton.Width = 48;
            _startButton.Height = 40;
            _startButton.Margin = new Thickness(4, 4, 4, 4);
            Grid.SetColumn(_startButton, 0);
            mainGrid.Children.Add(_startButton);

            // Search Button
            _searchButton = CreateIconButton("\uE721", "搜索", 40, 40, OnSearchClick);
            _searchButton.Width = 40;
            _searchButton.Height = 40;
            _searchButton.Margin = new Thickness(0, 4, 8, 4);
            Grid.SetColumn(_searchButton, 1);
            mainGrid.Children.Add(_searchButton);

            // Task View Button
            _taskViewButton = CreateIconButton("\uE8EB", "任务视图", 40, 40, OnTaskViewClick);
            _taskViewButton.Width = 40;
            _taskViewButton.Height = 40;
            _taskViewButton.Margin = new Thickness(0, 4, 8, 4);
            Grid.SetColumn(_taskViewButton, 2);
            mainGrid.Children.Add(_taskViewButton);

            // Widgets Button
            _widgetsButton = CreateIconButton("\uE71E", "小组件", 40, 40, OnWidgetsClick);
            _widgetsButton.Width = 40;
            _widgetsButton.Height = 40;
            _widgetsButton.Margin = new Thickness(0, 4, 8, 4);
            Grid.SetColumn(_widgetsButton, 3);
            mainGrid.Children.Add(_widgetsButton);

            // Center Spacer (left) - for centered alignment
            var leftSpacer = new Border { Width = 0 };
            Grid.SetColumn(leftSpacer, 4);
            mainGrid.Children.Add(leftSpacer);

            // Pinned Apps Panel
            _pinnedAppsPanel = new ItemsControl
            {
                ItemsSource = _pinnedItems,
                Margin = new Thickness(4, 4, 4, 4),
                HorizontalAlignment = HorizontalAlignment.Center
            };
            _pinnedAppsPanel.ItemsPanel = new ItemsPanelTemplate(
                (DataTemplate)XamlReader.Load(@"
                    <ItemsPanelTemplate xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation'>
                        <StackPanel Orientation='Horizontal' Spacing='4'/>
                    </ItemsPanelTemplate>"));
            _pinnedAppsPanel.ItemTemplate = (DataTemplate)XamlReader.Load(@"
                <DataTemplate xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation'
                              xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml'>
                    <Button Width='40' Height='40' 
                            Background='Transparent' BorderThickness='0' Padding='0'
                            ToolTipService.ToolTip='{Binding Name}'
                            Command='{Binding LaunchCommand}'
                            Style='{StaticResource TaskbarButtonStyle}'>
                        <Grid>
                            <Border x:Name='RunningIndicator' Height='3' VerticalAlignment='Bottom' 
                                    Background='#0078D4' CornerRadius='0,0,4,4' Opacity='0'/>
                            <FontIcon Glyph='{Binding Icon}' FontSize='18' Foreground='White' 
                                      HorizontalAlignment='Center' VerticalAlignment='Center'/>
                        </Grid>
                    </Button>
                </DataTemplate>");
            Grid.SetColumn(_pinnedAppsPanel, 5);
            mainGrid.Children.Add(_pinnedAppsPanel);

            // Running Apps Panel
            _runningAppsPanel = new ItemsControl
            {
                ItemsSource = _runningApps,
                Margin = new Thickness(4, 4, 4, 4),
                HorizontalAlignment = HorizontalAlignment.Center
            };
            _runningAppsPanel.ItemsPanel = new ItemsPanelTemplate(
                (DataTemplate)XamlReader.Load(@"
                    <ItemsPanelTemplate xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation'>
                        <StackPanel Orientation='Horizontal' Spacing='4'/>
                    </ItemsPanelTemplate>"));
            _runningAppsPanel.ItemTemplate = (DataTemplate)XamlReader.Load(@"
                <DataTemplate xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation'
                              xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml'>
                    <Button Width='40' Height='40' 
                            Background='Transparent' BorderThickness='0' Padding='0'
                            ToolTipService.ToolTip='{Binding Title}'
                            Command='{Binding ActivateCommand}'
                            Style='{StaticResource TaskbarButtonStyle}'>
                        <Grid>
                            <Border x:Name='RunningIndicator' Height='3' VerticalAlignment='Bottom' 
                                    Background='#0078D4' CornerRadius='0,0,4,4' Opacity='1'/>
                            <Border x:Name='ActiveIndicator' Height='3' VerticalAlignment='Bottom' 
                                    Background='White' CornerRadius='0,0,4,4' Opacity='0'/>
                            <FontIcon Glyph='{Binding Icon}' FontSize='18' Foreground='White' 
                                      HorizontalAlignment='Center' VerticalAlignment='Center'/>
                        </Grid>
                    </Button>
                </DataTemplate>");
            Grid.SetColumn(_runningAppsPanel, 6);
            mainGrid.Children.Add(_runningAppsPanel);

            // Center Spacer (right)
            var rightSpacer = new Border { Width = 0 };
            Grid.SetColumn(rightSpacer, 7);
            mainGrid.Children.Add(rightSpacer);

            // System Tray
            _systemTrayBorder = CreateSystemTray();
            Grid.SetColumn(_systemTrayBorder, 8);
            mainGrid.Children.Add(_systemTrayBorder);

            // Clock & Date
            var clockGrid = CreateClockSection();
            Grid.SetColumn(clockGrid, 9);
            mainGrid.Children.Add(clockGrid);

            // Notification Center Button
            _notificationButton = CreateIconButton("\uE7B3", "通知中心", 40, 40, OnNotificationClick);
            _notificationButton.Width = 44;
            _notificationButton.Height = 40;
            _notificationButton.Margin = new Thickness(4, 4, 4, 4);
            Grid.SetColumn(_notificationButton, 10);
            mainGrid.Children.Add(_notificationButton);

            // Show Desktop Button (far right)
            _showDesktopButton = new Button
            {
                Width = 8,
                Height = 40,
                Background = new SolidColorBrush(ColorFromArgb(0, 255, 255, 255)),
                BorderThickness = new Thickness(0),
                Padding = new Thickness(0),
                HorizontalAlignment = HorizontalAlignment.Right,
                VerticalAlignment = VerticalAlignment.Stretch
            };
            _showDesktopButton.PointerEntered += (s, e) => 
            {
                _showDesktopButton.Background = new SolidColorBrush(ColorFromArgb(100, 255, 255, 255));
            };
            _showDesktopButton.PointerExited += (s, e) => 
            {
                _showDesktopButton.Background = new SolidColorBrush(ColorFromArgb(0, 255, 255, 255));
            };
            _showDesktopButton.Click += OnShowDesktopClick;
            Grid.SetColumn(_showDesktopButton, 11);
            mainGrid.Children.Add(_showDesktopButton);

            // Add taskbar button style to resources
            var style = new Style(typeof(Button));
            style.Setters.Add(new Setter(Button.BackgroundProperty, new SolidColorBrush(Microsoft.UI.Colors.Transparent)));
            style.Setters.Add(new Setter(Button.BorderThicknessProperty, new Thickness(0)));
            style.Setters.Add(new Setter(Button.PaddingProperty, new Thickness(0)));
            style.Setters.Add(new Setter(Button.HorizontalAlignmentProperty, HorizontalAlignment.Center));
            style.Setters.Add(new Setter(Button.VerticalAlignmentProperty, VerticalAlignment.Center));
            style.Setters.Add(new Setter(Button.WidthProperty, 40.0));
            style.Setters.Add(new Setter(Button.HeightProperty, 40.0));
            style.Setters.Add(new Setter(Button.CornerRadiusProperty, new CornerRadius(8)));
            style.Setters.Add(new Setter(Button.TemplateProperty, (ControlTemplate)XamlReader.Load(@"
                <ControlTemplate TargetType='Button' xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation'>
                    <Border x:Name='Root' Background='{TemplateBinding Background}' 
                            CornerRadius='8' BorderBrush='Transparent' BorderThickness='0'>
                        <VisualStateManager.VisualStateGroups>
                            <VisualStateGroup x:Name='CommonStates'>
                                <VisualState x:Name='Normal'/>
                                <VisualState x:Name='PointerOver'>
                                    <VisualState.Setters>
                                        <Setter Target='Root.Background' Value='#22FFFFFF'/>
                                    </VisualState.Setters>
                                </VisualState>
                                <VisualState x:Name='Pressed'>
                                    <VisualState.Setters>
                                        <Setter Target='Root.Background' Value='#33FFFFFF'/>
                                    </VisualState.Setters>
                                </VisualState>
                            </VisualStateGroup>
                        </VisualStateManager.VisualStateGroups>
                        <ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center'/>
                    </Border>
                </ControlTemplate>")));
            this.Resources["TaskbarButtonStyle"] = style;

            _taskbarBorder.Child = mainGrid;
            _rootGrid.Children.Add(_taskbarBorder);
            this.Content = _rootGrid;
        }

        private Button CreateIconButton(string glyph, string tooltip, double width, double height, RoutedEventHandler clickHandler)
        {
            var button = new Button
            {
                Width = width,
                Height = height,
                Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent),
                BorderThickness = new Thickness(0),
                Padding = new Thickness(0),
                HorizontalAlignment = HorizontalAlignment.Center,
                VerticalAlignment = VerticalAlignment.Center,
                CornerRadius = new CornerRadius(8),
                Content = new FontIcon { Glyph = glyph, FontSize = 18, Foreground = Microsoft.UI.Colors.White },
                ToolTipService.ToolTip = tooltip
            };
            button.Click += clickHandler;
            return button;
        }

        private Border CreateSystemTray()
        {
            var border = new Border
            {
                Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent),
                Height = 40,
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(8, 4, 8, 4),
                Padding = new Thickness(8, 0, 8, 0),
                CornerRadius = new CornerRadius(8)
            };

            var panel = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 4 };
            
            // Common system tray icons
            var trayIcons = new[]
            {
                ("\uE770", "网络"),      // Network
                ("\uE7E7", "音量"),      // Volume
                ("\uE7E8", "电池"),      // Battery
                ("\uE713", "设置"),      // Settings
                ("\uE77D", "输入法"),    // IME
            };

            foreach (var (glyph, tooltip) in trayIcons)
            {
                var btn = CreateIconButton(glyph, tooltip, 32, 32, OnTrayIconClick);
                btn.Width = 32;
                btn.Height = 32;
                panel.Children.Add(btn);
            }

            border.Child = panel;
            return border;
        }

        private Grid CreateClockSection()
        {
            var grid = new Grid
            {
                Margin = new Thickness(8, 4, 12, 4),
                HorizontalAlignment = HorizontalAlignment.Center,
                VerticalAlignment = VerticalAlignment.Center
            };
            grid.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            grid.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            _clockText = new TextBlock
            {
                Text = DateTime.Now.ToString("HH:mm"),
                FontSize = 14,
                FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                Foreground = Microsoft.UI.Colors.White,
                HorizontalAlignment = HorizontalAlignment.Center
            };
            Grid.SetRow(_clockText, 0);
            grid.Children.Add(_clockText);

            _dateText = new TextBlock
            {
                Text = DateTime.Now.ToString("M月d日 dddd"),
                FontSize = 10,
                Foreground = new SolidColorBrush(ColorFromArgb(180, 255, 255, 255)),
                HorizontalAlignment = HorizontalAlignment.Center
            };
            Grid.SetRow(_dateText, 1);
            grid.Children.Add(_dateText);

            // Click to open calendar
            var clickArea = new Button
            {
                Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent),
                BorderThickness = new Thickness(0),
                Padding = new Thickness(8, 4, 8, 4),
                CornerRadius = new CornerRadius(6),
                HorizontalAlignment = HorizontalAlignment.Stretch,
                VerticalAlignment = VerticalAlignment.Stretch
            };
            clickArea.Click += OnClockClick;
            Grid.SetRowSpan(clickArea, 2);
            grid.Children.Add(clickArea);

            return grid;
        }

        private void LoadPinnedApps()
        {
            _pinnedItems.Clear();
            _pinnedItems.Add(new TaskbarItem 
            { 
                Name = "Microsoft Edge", 
                Icon = "\uE774", 
                Path = @"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
                LaunchCommand = new RelayCommand(() => LaunchApp(@"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"))
            });
            _pinnedItems.Add(new TaskbarItem 
            { 
                Name = "文件资源管理器", 
                Icon = "\uE8A5", 
                Path = "explorer.exe",
                LaunchCommand = new RelayCommand(() => LaunchApp("explorer.exe"))
            });
            _pinnedItems.Add(new TaskbarItem 
            { 
                Name = "Microsoft Store", 
                Icon = "\uE719", 
                Path = "ms-windows-store:",
                LaunchCommand = new RelayCommand(() => LaunchApp("ms-windows-store:"))
            });
            _pinnedItems.Add(new TaskbarItem 
            { 
                Name = "设置", 
                Icon = "\uE713", 
                Path = "ms-settings:",
                LaunchCommand = new RelayCommand(() => LaunchApp("ms-settings:"))
            });
            _pinnedItems.Add(new TaskbarItem 
            { 
                Name = "终端", 
                Icon = "\uE756", 
                Path = "wt.exe",
                LaunchCommand = new RelayCommand(() => LaunchApp("wt.exe"))
            });
        }

        private void StartClockTimer()
        {
            _clockTimer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1) };
            _clockTimer.Tick += (s, e) => UpdateClock();
            _clockTimer.Start();
            UpdateClock();
        }

        private void UpdateClock()
        {
            _clockText.Text = DateTime.Now.ToString("HH:mm");
            _dateText.Text = DateTime.Now.ToString("M月d日 dddd");
        }

        private void RegisterForTaskbarMessages()
        {
            // In a real implementation, this would register for:
            // - TaskbarCreated message (explorer restart)
            // - Shell hook notifications for window create/destroy/activate
            // - AppUserModelId changes
        }

        private void SetupWindowBehavior()
        {
            // Handle Win key press (from StartMenuWindow or global hook)
            // This would be connected via a global hotkey or IPC
        }

        public void PinApp(TaskbarItem item)
        {
            if (!_pinnedItems.Any(i => i.Path == item.Path))
            {
                _pinnedItems.Add(item);
            }
        }

        public void UnpinApp(string path)
        {
            var item = _pinnedItems.FirstOrDefault(i => i.Path == path);
            if (item != null) _pinnedItems.Remove(item);
        }

        public void UpdateRunningApps()
        {
            // In a real implementation, this would enumerate top-level windows
            // and update _runningApps collection
            // For now, simulate with some common apps
        }

        private void LaunchApp(string path)
        {
            try
            {
                Process.Start(new ProcessStartInfo(path) { UseShellExecute = true });
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Failed to launch {path}: {ex.Message}");
            }
        }

        // Event Handlers
        private void OnStartClick(object sender, RoutedEventArgs e)
        {
            App.Current.ToggleStartMenu();
        }

        private void OnSearchClick(object sender, RoutedEventArgs e)
        {
            App.Current.StartMenuWindow?.Show();
            App.Current.StartMenuWindow?._searchBox.Focus(FocusState.Programmatic);
        }

        private void OnTaskViewClick(object sender, RoutedEventArgs e)
        {
            // Win + Tab - Task View
            SendKeys("^{TAB}"); // Ctrl+Win+Tab for Task View (simplified)
        }

        private void OnWidgetsClick(object sender, RoutedEventArgs e)
        {
            // Win + W - Widgets
            SendKeys("#w");
        }

        private void OnTrayIconClick(object sender, RoutedEventArgs e)
        {
            // Handle system tray icon clicks
        }

        private void OnClockClick(object sender, RoutedEventArgs e)
        {
            // Open Calendar flyout (Win + Alt + D)
            SendKeys("%{d}");
        }

        private void OnNotificationClick(object sender, RoutedEventArgs e)
        {
            // Win + N - Notification Center
            SendKeys("#n");
        }

        private void OnShowDesktopClick(object sender, RoutedEventArgs e)
        {
            // Win + D - Show Desktop
            SendKeys("#d");
        }

        private void OnClosed(object sender, WindowEventArgs e)
        {
            _clockTimer?.Stop();
        }

        // Win32 P/Invokes
        [DllImport("user32.dll", SetLastError = true)]
        private static extern bool SetWindowPos(IntPtr hWnd, IntPtr hWndInsertAfter, int X, int Y, int cx, int cy, uint uFlags);

        [DllImport("user32.dll")]
        private static extern void keybd_event(byte bVk, byte bScan, uint dwFlags, UIntPtr dwExtraInfo);

        private void SendKeys(string keys)
        {
            // Simplified - in real implementation would use SendInput
            // For Win+Key combinations:
            // keybd_event(0x5B, 0, 0, UIntPtr.Zero); // Win down
            // keybd_event(key, 0, 0, UIntPtr.Zero);  // Key down
            // keybd_event(key, 0, 2, UIntPtr.Zero);  // Key up
            // keybd_event(0x5B, 0, 2, UIntPtr.Zero); // Win up
        }

        private int GetScreenWidth() => GetSystemMetrics(0);
        private int GetScreenHeight() => GetSystemMetrics(1);

        [DllImport("user32.dll")]
        private static extern int GetSystemMetrics(int nIndex);

        private Windows.UI.Color ColorFromArgb(byte a, byte r, byte g, byte b)
        {
            return Windows.UI.Color.FromArgb(a, r, g, b);
        }
    }

    // Data Models
    public class TaskbarItem
    {
        public string Name { get; set; } = "";
        public string Icon { get; set; } = "\uE774";
        public string Path { get; set; } = "";
        public RelayCommand LaunchCommand { get; set; } = new(() => { });
        public bool IsRunning { get; set; }
        public bool IsActive { get; set; }
    }

    public class RunningApp
    {
        public string Title { get; set; } = "";
        public string Icon { get; set; } = "\uE774";
        public IntPtr Hwnd { get; set; }
        public RelayCommand ActivateCommand { get; set; } = new(() => { });
        public bool IsActive { get; set; }
    }

    // Simple RelayCommand implementation
    public class RelayCommand : System.Windows.Input.ICommand
    {
        private readonly Action _execute;
        private readonly Func<bool>? _canExecute;

        public RelayCommand(Action execute, Func<bool>? canExecute = null)
        {
            _execute = execute;
            _canExecute = canExecute;
        }

        public event EventHandler? CanExecuteChanged;

        public bool CanExecute(object? parameter) => _canExecute?.Invoke() ?? true;

        public void Execute(object? parameter) => _execute();
    }
}