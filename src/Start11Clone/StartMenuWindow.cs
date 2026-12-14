using Microsoft.UI.Composition;
using Microsoft.UI.Windowing;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Primitives;
using Microsoft.UI.Xaml.Data;
using Microsoft.UI.Xaml.Hosting;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI.Xaml.Markup;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Media.Animation;
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading.Tasks;

using Windows.ApplicationModel;
using Windows.Foundation;
using Windows.Storage;
using Windows.System;
using Windows.UI;
using WinRT.Interop;

namespace Start11Clone
{
    /// <summary>
    /// Win11-style Start Menu Window
    /// Features: Pinned apps, All apps list, Search, Power button, User account, Recommended files
    /// </summary>
    public sealed partial class StartMenuWindow : Window
    {
        private const int WM_HOTKEY = 0x0312;
        private const int VK_LWIN = 0x5B;
        private const int MOD_NONE = 0x0000;
        
        private IntPtr _hwnd;
        private AppWindow _appWindow;
        private OverlappedPresenter _presenter;
        private bool _isAnimating = false;
        
        // UI Elements
        private Grid _rootGrid;
        private Border _menuBorder;
        private TextBox _searchBox;
        private ListView _pinnedAppsList;
        private ListView _allAppsList;
        private ListView _recommendedFilesList;
        private Button _powerButton;
        private Button _userButton;
        private Button _settingsButton;
        private TextBlock _userNameText;
        private Grid _pinnedSection;
        private Grid _allAppsSection;
        private Grid _recommendedSection;
        private Pivot _mainPivot;

        public bool IsVisible => base.Visible;
        public TextBox SearchBox => _searchBox;

        public StartMenuWindow()
        {
            InitializeWindow();
            InitializeUI();
            SetupWindowBehavior();
            LoadPinnedApps();
            LoadAllApps();
            LoadRecommendedFiles();
        }

        private void InitializeWindow()
        {
            // Get window handle
            _hwnd = WindowNative.GetWindowHandle(this);
            var windowId = WinRT.Interop.Win32Interop.GetWindowIdFromWindow(_hwnd);
            _appWindow = AppWindow.GetFromWindowId(windowId);
            _presenter = _appWindow.Presenter as OverlappedPresenter;

            // Window properties
            this.Title = "Start Menu";
            this.SystemBackdrop = new Microsoft.UI.Xaml.Media.MicaBackdrop();
            
            // Size and position (Win11 start menu dimensions)
            var screenWidth = GetScreenWidth();
            var screenHeight = GetScreenHeight();
            var menuWidth = 680;
            var menuHeight = (int)(screenHeight * 0.75);
            
            _appWindow.MoveAndResize(new Windows.Graphics.RectInt32(
                0, screenHeight - menuHeight, menuWidth, menuHeight));
            
            // Window behavior
            _presenter.IsResizable = false;
            _presenter.IsMaximizable = false;
            _presenter.IsMinimizable = false;
            _presenter.SetBorderAndTitleBar(false, false);
            
            // Hide from taskbar and alt-tab
            _presenter.IsAlwaysOnTop = true;
            
            this.Closed += OnClosed;
            this.Activated += OnActivated;
        }

        private void InitializeUI()
        {
            // Root grid with rounded corners and shadow
            _rootGrid = new Grid
            {
                Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent),
                CornerRadius = new CornerRadius(12),
                Margin = new Thickness(8, 0, 8, 8)
            };

            // Main menu border with acrylic/mica backdrop
            _menuBorder = new Border
            {
                Background = new SolidColorBrush(ColorFromArgb(240, 32, 32, 32)), // Dark theme base
                CornerRadius = new CornerRadius(12),
                BorderBrush = new SolidColorBrush(ColorFromArgb(60, 255, 255, 255)),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(0)
            };

            // Apply system backdrop to border
            _menuBorder.Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent);

            // Main layout
            var mainGrid = new Grid();
            mainGrid.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); // Search
            mainGrid.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) }); // Content
            mainGrid.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); // Bottom (power/user)

            // Search Box
            _searchBox = new TextBox
            {
                PlaceholderText = "搜索应用、设置、文件...",
                FontSize = 15,
                Padding = new Thickness(48, 12, 16, 12),
                Margin = new Thickness(16, 16, 16, 8),
                Background = new SolidColorBrush(ColorFromArgb(180, 45, 45, 48)),
                BorderBrush = new SolidColorBrush(ColorFromArgb(80, 255, 255, 255)),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(8),
                Foreground = new SolidColorBrush(Microsoft.UI.Colors.White),
                VerticalAlignment = VerticalAlignment.Center
            };
            _searchBox.GotFocus += (s, e) => _searchBox.SelectAll();
            _searchBox.TextChanged += OnSearchTextChanged;
            _searchBox.KeyDown += OnSearchKeyDown;
            
            // Search icon
            var searchIcon = new FontIcon
            {
                Glyph = "\uE721", // Search glyph
                FontSize = 16,
                Foreground = new SolidColorBrush(ColorFromArgb(150, 255, 255, 255)),
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(24, 0, 0, 0)
            };
            
            var searchGrid = new Grid();
            searchGrid.Children.Add(_searchBox);
            searchGrid.Children.Add(searchIcon);
            Grid.SetRow(searchGrid, 0);
            mainGrid.Children.Add(searchGrid);

            // Main Content Pivot (Pinned / All Apps)
            _mainPivot = new Pivot
            {
                Margin = new Thickness(0, 0, 0, 8),
                Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent),
                Foreground = new SolidColorBrush(Microsoft.UI.Colors.White)
            };

            // Pinned Apps Section
            _pinnedSection = CreatePinnedSection();
            var pinnedItem = new PivotItem
            {
                Header = "已固定",
                Content = _pinnedSection,
                Margin = new Thickness(0, -4, 0, 0)
            };
            _mainPivot.Items.Add(pinnedItem);

            // All Apps Section
            _allAppsSection = CreateAllAppsSection();
            var allAppsItem = new PivotItem
            {
                Header = "所有应用",
                Content = _allAppsSection,
                Margin = new Thickness(0, -4, 0, 0)
            };
            _mainPivot.Items.Add(allAppsItem);

            Grid.SetRow(_mainPivot, 1);
            mainGrid.Children.Add(_mainPivot);

            // Bottom Section (User + Power)
            var bottomGrid = CreateBottomSection();
            Grid.SetRow(bottomGrid, 2);
            mainGrid.Children.Add(bottomGrid);

            _menuBorder.Child = mainGrid;
            _rootGrid.Children.Add(_menuBorder);
            this.Content = _rootGrid;
        }

        private Grid CreatePinnedSection()
        {
            var grid = new Grid
            {
                Margin = new Thickness(16, 0, 16, 0)
            };
            grid.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); // Header
            grid.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) }); // List
            grid.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); // Recommended

            // Header with "Pinned" label and "All apps" button
            var headerGrid = new Grid
            {
                Margin = new Thickness(0, 8, 0, 8)
            };
            headerGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            headerGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            var pinnedLabel = new TextBlock
            {
                Text = "已固定",
                FontSize = 18,
                FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                Foreground = new SolidColorBrush(Microsoft.UI.Colors.White),
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(8, 0, 0, 0)
            };
            Grid.SetColumn(pinnedLabel, 0);
            headerGrid.Children.Add(pinnedLabel);

            var allAppsButton = new Button
            {
                Content = "所有应用",
                FontSize = 13,
                Padding = new Thickness(16, 6, 16, 6),
                Background = new SolidColorBrush(ColorFromArgb(100, 255, 255, 255)),
                Foreground = new SolidColorBrush(Microsoft.UI.Colors.White),
                BorderBrush = new SolidColorBrush(ColorFromArgb(60, 255, 255, 255)),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(6),
                HorizontalAlignment = HorizontalAlignment.Right
            };
            allAppsButton.Click += (s, e) => _mainPivot.SelectedIndex = 1;
            Grid.SetColumn(allAppsButton, 1);
            headerGrid.Children.Add(allAppsButton);

            Grid.SetRow(headerGrid, 0);
            grid.Children.Add(headerGrid);

            // Pinned Apps GridView (18 items, 6 columns x 3 rows)
            _pinnedAppsList = new ListView
            {
                SelectionMode = ListViewSelectionMode.None,
                IsItemClickEnabled = true,
                ItemsPanel = (ItemsPanelTemplate)XamlReader.Load(@"
                    <ItemsPanelTemplate xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation'>
                        <WrapGrid Orientation='Horizontal' MaximumRowsOrColumns='3' ItemWidth='100' ItemHeight='100' HorizontalChildrenAlignment='Center'/>
                    </ItemsPanelTemplate>"),
                ItemTemplate = (DataTemplate)XamlReader.Load(@"
                    <DataTemplate xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation'
                                  xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml'>
                        <Grid Width='90' Height='90' Margin='4'>
                            <Border Background='{ThemeResource SystemControlAcrylicElementBrush}' 
                                    CornerRadius='8' BorderBrush='#33FFFFFF' BorderThickness='1'>
                                <StackPanel VerticalAlignment='Center' HorizontalAlignment='Center'>
                                    <FontIcon Glyph='&#xE710;' FontSize='28' Foreground='White' HorizontalAlignment='Center'/>
                                    <TextBlock Text='{Binding Name}' FontSize='11' Foreground='White' 
                                               TextAlignment='Center' TextWrapping='Wrap' MaxWidth='80' 
                                               Margin='0,6,0,0' HorizontalAlignment='Center'/>
                                </StackPanel>
                            </Border>
                        </Grid>
                    </DataTemplate>"),
                ItemContainerStyle = (Style)XamlReader.Load(@"
                    <Style TargetType='ListViewItem'>
                        <Setter Property='Padding' Value='0'/>
                        <Setter Property='Margin' Value='0'/>
                        <Setter Property='HorizontalContentAlignment' Value='Stretch'/>
                        <Setter Property='VerticalContentAlignment' Value='Stretch'/>
                        <Setter Property='Template'>
                            <Setter.Value>
                                <ControlTemplate TargetType='ListViewItem'>
                                    <Border x:Name='Root' Background='Transparent' CornerRadius='8'>
                                        <VisualStateManager.VisualStateGroups>
                                            <VisualStateGroup x:Name='CommonStates'>
                                                <VisualState x:Name='Normal'/>
                                                <VisualState x:Name='PointerOver'>
                                                    <VisualState.Setters>
                                                        <Setter Target='Root.Background' Value='#33FFFFFF'/>
                                                    </VisualState.Setters>
                                                </VisualState>
                                                <VisualState x:Name='Pressed'>
                                                    <VisualState.Setters>
                                                        <Setter Target='Root.Background' Value='#44FFFFFF'/>
                                                    </VisualState.Setters>
                                                </VisualState>
                                            </VisualStateGroup>
                                        </VisualStateManager.VisualStateGroups>
                                        <ContentPresenter/>
                                    </Border>
                                </ControlTemplate>
                            </Setter.Value>
                        </Setter>
                    </Style>")
            };
            _pinnedAppsList.ItemClick += OnPinnedAppClick;
            
            // Context menu for pinned items
            _pinnedAppsList.ContextFlyout = CreateAppContextMenu();

            Grid.SetRow(_pinnedAppsList, 1);
            grid.Children.Add(_pinnedAppsList);

            // Recommended Files Section
            var recommendedHeader = new TextBlock
            {
                Text = "推荐",
                FontSize = 16,
                FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                Foreground = new SolidColorBrush(Microsoft.UI.Colors.White),
                Margin = new Thickness(8, 16, 0, 8)
            };
            Grid.SetRow(recommendedHeader, 2);
            grid.Children.Add(recommendedHeader);

            _recommendedFilesList = new ListView
            {
                SelectionMode = ListViewSelectionMode.None,
                IsItemClickEnabled = true,
                MaxHeight = 180,
                ItemsPanel = (ItemsPanelTemplate)XamlReader.Load(@"
                    <ItemsPanelTemplate xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation'>
                        <StackPanel Orientation='Horizontal'/>
                    </ItemsPanelTemplate>"),
                ItemTemplate = (DataTemplate)XamlReader.Load(@"
                    <DataTemplate xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation'
                                  xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml'>
                        <Grid Width='120' Margin='8,0,0,0'>
                            <StackPanel>
                                <Border Height='80' CornerRadius='6' Background='#2D2D2D' BorderBrush='#33FFFFFF' BorderThickness='1'>
                                    <FontIcon Glyph='&#xE8A5;' FontSize='24' Foreground='White' HorizontalAlignment='Center' VerticalAlignment='Center'/>
                                </Border>
                                <TextBlock Text='{Binding Name}' FontSize='11' Foreground='White' 
                                           TextAlignment='Center' TextWrapping='Wrap' Margin='0,4,0,0'/>
                                <TextBlock Text='{Binding Path}' FontSize='10' Foreground='#AAFFFFFF' 
                                           TextAlignment='Center' TextWrapping='Wrap' MaxWidth='110'/>
                            </StackPanel>
                        </Grid>
                    </DataTemplate>")
            };
            _recommendedFilesList.ItemClick += OnRecommendedFileClick;

            var recommendedScroll = new ScrollViewer
            {
                HorizontalScrollMode = ScrollMode.Auto,
                HorizontalScrollBarVisibility = ScrollBarVisibility.Hidden,
                VerticalScrollMode = ScrollMode.Disabled,
                Content = _recommendedFilesList,
                Margin = new Thickness(0, 0, 8, 0)
            };
            Grid.SetRow(recommendedScroll, 2);
            grid.Children.Add(recommendedScroll);

            return grid;
        }

        private Grid CreateAllAppsSection()
        {
            var grid = new Grid
            {
                Margin = new Thickness(16, 0, 16, 0)
            };
            grid.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });

            // All apps list (alphabetical groups)
            _allAppsList = new ListView
            {
                SelectionMode = ListViewSelectionMode.None,
                IsItemClickEnabled = true,
                ItemTemplate = (DataTemplate)XamlReader.Load(@"
                    <DataTemplate xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation'
                                  xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml'>
                        <Grid Height='44' Margin='8,2'>
                            <Border Background='Transparent' CornerRadius='6'>
                                <Grid ColumnDefinitions='Auto,*,Auto'>
                                    <FontIcon Glyph='{Binding Icon}' FontSize='18' Foreground='White' 
                                              VerticalAlignment='Center' Margin='12,0' Width='20'/>
                                    <TextBlock Text='{Binding Name}' FontSize='14' Foreground='White' 
                                               VerticalAlignment='Center' TextTrimming='CharacterEllipsis'/>
                                    <FontIcon Glyph='&#xE76C;' FontSize='12' Foreground='#88FFFFFF' 
                                              VerticalAlignment='Center' Margin='0,0,12,0' 
                                              Visibility='{Binding HasSubmenu, Converter={StaticResource BoolToVisibilityConverter}}'/>
                                </Grid>
                            </Border>
                        </Grid>
                    </DataTemplate>"),
                ItemContainerStyle = (Style)XamlReader.Load(@"
                    <Style TargetType='ListViewItem'>
                        <Setter Property='Padding' Value='0'/>
                        <Setter Property='Margin' Value='0'/>
                        <Setter Property='HorizontalContentAlignment' Value='Stretch'/>
                        <Setter Property='VerticalContentAlignment' Value='Stretch'/>
                        <Setter Property='Template'>
                            <Setter.Value>
                                <ControlTemplate TargetType='ListViewItem'>
                                    <Border x:Name='Root' Background='Transparent' CornerRadius='6'>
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
                                        <ContentPresenter/>
                                    </Border>
                                </ControlTemplate>
                            </Setter.Value>
                        </Setter>
                    </Style>")
            };
            _allAppsList.ItemClick += OnAllAppClick;
            _allAppsList.ContextFlyout = CreateAppContextMenu();

            // Group style for alphabetical grouping
            _allAppsList.GroupStyle.Add(new GroupStyle
            {
                HeaderTemplate = (DataTemplate)XamlReader.Load(@"
                    <DataTemplate xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation'
                                  xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml'>
                        <TextBlock Text='{Binding Key}' FontSize='12' FontWeight='SemiBold' 
                                   Foreground='#88FFFFFF' Margin='16,8,0,4'/>
                    </DataTemplate>")
            });

            Grid.SetRow(_allAppsList, 0);
            grid.Children.Add(_allAppsList);

            return grid;
        }

        private Grid CreateBottomSection()
        {
            var grid = new Grid
            {
                Margin = new Thickness(16, 8, 16, 12),
                Height = 56
            };
            grid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // User
            grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) }); // Spacer
            grid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // Settings
            grid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); // Power

            // User Account Button
            var userButton = new Button
            {
                Padding = new Thickness(12, 8, 12, 8),
                Background = new SolidColorBrush(ColorFromArgb(80, 255, 255, 255)),
                BorderBrush = new SolidColorBrush(ColorFromArgb(40, 255, 255, 255)),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(28),
                HorizontalAlignment = HorizontalAlignment.Left,
                VerticalAlignment = VerticalAlignment.Center
            };
            var userStack = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 10 };
            var userAvatar = new Border
            {
                Width = 36, Height = 36, CornerRadius = new CornerRadius(18),
                Background = new SolidColorBrush(ColorFromArgb(200, 0, 120, 215)),
                Child = new TextBlock { Text = "用", FontSize = 14, FontWeight = Microsoft.UI.Text.FontWeights.Bold, 
                    Foreground = new SolidColorBrush(Microsoft.UI.Colors.White), HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }
            };
            var userInfo = new StackPanel { VerticalAlignment = VerticalAlignment.Center, Spacing = 1 };
            _userNameText = new TextBlock { Text = GetUserName(), FontSize = 13, FontWeight = Microsoft.UI.Text.FontWeights.Medium, Foreground = new SolidColorBrush(Microsoft.UI.Colors.White) };
            var userEmail = new TextBlock { Text = GetUserEmail(), FontSize = 11, Foreground = new SolidColorBrush(ColorFromArgb(180, 255, 255, 255)) };
            userInfo.Children.Add(_userNameText);
            userInfo.Children.Add(userEmail);
            userStack.Children.Add(userAvatar);
            userStack.Children.Add(userInfo);
            userButton.Content = userStack;
            userButton.Click += OnUserClick;
            Grid.SetColumn(userButton, 0);
            grid.Children.Add(userButton);

            // Settings Button
            _settingsButton = new Button
            {
                Content = new FontIcon { Glyph = "\uE713", FontSize = 18, Foreground = new SolidColorBrush(Microsoft.UI.Colors.White) },
                Width = 44, Height = 44,
                Background = new SolidColorBrush(ColorFromArgb(80, 255, 255, 255)),
                BorderBrush = new SolidColorBrush(ColorFromArgb(40, 255, 255, 255)),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(22),
                HorizontalAlignment = HorizontalAlignment.Center,
                VerticalAlignment = VerticalAlignment.Center,
            };
            ToolTipService.SetToolTip(_settingsButton, "设置");
            _settingsButton.Click += OnSettingsClick;
            Grid.SetColumn(_settingsButton, 2);
            grid.Children.Add(_settingsButton);

            // Power Button
            _powerButton = new Button
            {
                Content = new FontIcon { Glyph = "\uE7E7", FontSize = 18, Foreground = new SolidColorBrush(Microsoft.UI.Colors.White) },
                Width = 44, Height = 44,
                Background = new SolidColorBrush(ColorFromArgb(80, 255, 255, 255)),
                BorderBrush = new SolidColorBrush(ColorFromArgb(40, 255, 255, 255)),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(22),
                HorizontalAlignment = HorizontalAlignment.Right,
                VerticalAlignment = VerticalAlignment.Center,
            };
            ToolTipService.SetToolTip(_powerButton, "电源");
            _powerButton.Click += OnPowerClick;
            Grid.SetColumn(_powerButton, 3);
            grid.Children.Add(_powerButton);

            return grid;
        }

        private MenuFlyout CreateAppContextMenu()
        {
            var flyout = new MenuFlyout();
            
            var pinItem = new MenuFlyoutItem { Text = "从“开始”取消固定", Icon = new FontIcon { Glyph = "\uE77A" } };
            pinItem.Click += OnUnpinClick;
            flyout.Items.Add(pinItem);
            
            var uninstallItem = new MenuFlyoutItem { Text = "卸载", Icon = new FontIcon { Glyph = "\uE74D" } };
            uninstallItem.Click += OnUninstallClick;
            flyout.Items.Add(uninstallItem);
            
            flyout.Items.Add(new MenuFlyoutSeparator());
            
            var runAdminItem = new MenuFlyoutItem { Text = "以管理员身份运行", Icon = new FontIcon { Glyph = "\uE7EF" } };
            runAdminItem.Click += OnRunAsAdminClick;
            flyout.Items.Add(runAdminItem);
            
            var openFileLocationItem = new MenuFlyoutItem { Text = "打开文件位置", Icon = new FontIcon { Glyph = "\uE8A5" } };
            openFileLocationItem.Click += OnOpenFileLocationClick;
            flyout.Items.Add(openFileLocationItem);
            
            var pinToTaskbarItem = new MenuFlyoutItem { Text = "固定到任务栏", Icon = new FontIcon { Glyph = "\uE958" } };
            pinToTaskbarItem.Click += OnPinToTaskbarClick;
            flyout.Items.Add(pinToTaskbarItem);

            return flyout;
        }

        private void SetupWindowBehavior()
        {
            // Handle focus loss to auto-hide
            this.Activated += (s, e) =>
            {
                if (e.WindowActivationState == WindowActivationState.Deactivated)
                {
                    // Delay to allow clicking on menu items
                    _ = Task.Delay(150).ContinueWith(_ =>
                    {
                        DispatcherQueue.TryEnqueue(() =>
                        {
                            if (!IsPointerOverMenu())
                            {
                                Hide();
                            }
                        });
                    });
                }
            };

            // ESC key to close - handle via keyboard accelerator on content
            var escAccelerator = new KeyboardAccelerator { Key = Windows.System.VirtualKey.Escape };
            escAccelerator.Invoked += (s, e) => Hide();
            this.Content.KeyboardAccelerators.Add(escAccelerator);
        }

        private bool IsPointerOverMenu()
        {
            // Check if mouse is over the menu window
            GetCursorPos(out POINT pt);
            ScreenToClient(_hwnd, ref pt);
            GetWindowRect(_hwnd, out RECT rect);
            return pt.X >= 0 && pt.X < rect.Width && pt.Y >= 0 && pt.Y < rect.Height;
        }

        public void Show()
        {
            if (_isAnimating) return;
            _isAnimating = true;

            this.Activate();
            
            // Animate in using Composition API
            var visual = ElementCompositionPreview.GetElementVisual(_menuBorder);
            var compositor = visual.Compositor;
            
            // Fade in animation
            var fadeAnimation = compositor.CreateScalarKeyFrameAnimation();
            fadeAnimation.InsertKeyFrame(0f, 0f);
            fadeAnimation.InsertKeyFrame(1f, 1f);
            fadeAnimation.Duration = TimeSpan.FromMilliseconds(150);
            visual.StartAnimation("Opacity", fadeAnimation);
            
            // Slide up animation
            var transform = _menuBorder.RenderTransform as TranslateTransform ?? new TranslateTransform();
            _menuBorder.RenderTransform = transform;
            transform.Y = 20;
            
            var slideAnimation = compositor.CreateScalarKeyFrameAnimation();
            slideAnimation.InsertKeyFrame(0f, 20f);
            slideAnimation.InsertKeyFrame(1f, 0f, compositor.CreateLinearEasingFunction());
            slideAnimation.Duration = TimeSpan.FromMilliseconds(200);
            
            // Animate the transform on the border's visual
            var borderVisual = ElementCompositionPreview.GetElementVisual(_menuBorder);
            borderVisual.StartAnimation("Translation.Y", slideAnimation);
            
            // Reset animation flag after animations complete
            _ = Task.Delay(200).ContinueWith(_ =>
            {
                DispatcherQueue.TryEnqueue(() => _isAnimating = false);
            });
            
            _searchBox.Focus(FocusState.Programmatic);
        }

        public void Hide()
        {
            if (_isAnimating) return;
            _isAnimating = true;

            var visual = ElementCompositionPreview.GetElementVisual(_menuBorder);
            var compositor = visual.Compositor;
            
            // Fade out animation
            var fadeAnimation = compositor.CreateScalarKeyFrameAnimation();
            fadeAnimation.InsertKeyFrame(0f, 1f);
            fadeAnimation.InsertKeyFrame(1f, 0f);
            fadeAnimation.Duration = TimeSpan.FromMilliseconds(120);
            
            var transform = _menuBorder.RenderTransform as TranslateTransform;
            if (transform != null)
            {
                var slideAnimation = compositor.CreateScalarKeyFrameAnimation();
                slideAnimation.InsertKeyFrame(0f, 0f);
                slideAnimation.InsertKeyFrame(1f, 20f, compositor.CreateLinearEasingFunction());
                slideAnimation.Duration = TimeSpan.FromMilliseconds(150);
                
                // Animate the transform on the border's visual
                var borderVisual = ElementCompositionPreview.GetElementVisual(_menuBorder);
                borderVisual.StartAnimation("Translation.Y", slideAnimation);
            }
            
            visual.StartAnimation("Opacity", fadeAnimation);
            
            // Wait for animation to complete then close
            _ = Task.Delay(120).ContinueWith(_ =>
            {
                DispatcherQueue.TryEnqueue(() =>
                {
                    _isAnimating = false;
                    this.Close(); // Close the window instead of setting Visible
                });
            });
        }

        private CompositionAnimation CreateFadeInAnimation()
        {
            var compositor = ElementCompositionPreview.GetElementVisual(_menuBorder).Compositor;
            var animation = compositor.CreateScalarKeyFrameAnimation();
            animation.InsertKeyFrame(0f, 0f);
            animation.InsertKeyFrame(1f, 1f);
            animation.Duration = TimeSpan.FromMilliseconds(150);
            animation.Target = "Opacity";
            return animation;
        }

        private CompositionAnimation CreateFadeOutAnimation()
        {
            var compositor = ElementCompositionPreview.GetElementVisual(_menuBorder).Compositor;
            var animation = compositor.CreateScalarKeyFrameAnimation();
            animation.InsertKeyFrame(0f, 1f);
            animation.InsertKeyFrame(1f, 0f);
            animation.Duration = TimeSpan.FromMilliseconds(120);
            animation.Target = "Opacity";
            return animation;
        }

        private CompositionAnimation CreateSlideAnimation(double from, double to, int durationMs)
        {
            var compositor = ElementCompositionPreview.GetElementVisual(_menuBorder).Compositor;
            var animation = compositor.CreateScalarKeyFrameAnimation();
            animation.InsertKeyFrame(0f, (float)from);
            animation.InsertKeyFrame(1f, (float)to, compositor.CreateLinearEasingFunction());
            animation.Duration = TimeSpan.FromMilliseconds(durationMs);
            animation.Target = "Y";
            return animation;
        }

        private void LoadPinnedApps()
        {
            var pinnedApps = new ObservableCollection<PinnedApp>
            {
                new PinnedApp { Name = "Microsoft Edge", Icon = "\uE774", Path = @"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe", IsPinned = true },
                new PinnedApp { Name = "文件资源管理器", Icon = "\uE8A5", Path = "explorer.exe", IsPinned = true },
                new PinnedApp { Name = "Microsoft Store", Icon = "\uE719", Path = "ms-windows-store:", IsPinned = true },
                new PinnedApp { Name = "设置", Icon = "\uE713", Path = "ms-settings:", IsPinned = true },
                new PinnedApp { Name = "计算器", Icon = "\uE8EF", Path = "calculator:", IsPinned = true },
                new PinnedApp { Name = "照片", Icon = "\uE91B", Path = "ms-photos:", IsPinned = true },
                new PinnedApp { Name = "记事本", Icon = "\uE70F", Path = "notepad.exe", IsPinned = true },
                new PinnedApp { Name = "终端", Icon = "\uE756", Path = "wt.exe", IsPinned = true },
                new PinnedApp { Name = "画图", Icon = "\uE7FC", Path = "mspaint.exe", IsPinned = true },
                new PinnedApp { Name = "截图工具", Icon = "\uE724", Path = "snippingtool:", IsPinned = true },
                new PinnedApp { Name = "时钟", Icon = "\uE70B", Path = "ms-clock:", IsPinned = true },
                new PinnedApp { Name = "邮件", Icon = "\uE715", Path = "outlookmail:", IsPinned = true },
                new PinnedApp { Name = "日历", Icon = "\uE70A", Path = "outlookcal:", IsPinned = true },
                new PinnedApp { Name = "地图", Icon = "\uE707", Path = "bingmaps:", IsPinned = true },
                new PinnedApp { Name = "天气", Icon = "\uE70E", Path = "bingweather:", IsPinned = true },
                new PinnedApp { Name = "新闻", Icon = "\uE70D", Path = "bingnews:", IsPinned = true },
                new PinnedApp { Name = "反馈中心", Icon = "\uE71B", Path = "feedback-hub:", IsPinned = true },
                new PinnedApp { Name = "提示", Icon = "\uE71C", Path = "ms-getstarted:", IsPinned = true }
            };
            _pinnedAppsList.ItemsSource = pinnedApps;
        }

        private void LoadAllApps()
        {
            // Get all installed apps from Start Menu folders
            var allApps = new List<AppItem>();
            
            // Common Start Menu paths
            var startMenuPaths = new[]
            {
                Environment.GetFolderPath(Environment.SpecialFolder.CommonStartMenu),
                Environment.GetFolderPath(Environment.SpecialFolder.StartMenu)
            };

            foreach (var path in startMenuPaths)
            {
                if (Directory.Exists(path))
                {
                    allApps.AddRange(GetAppsFromDirectory(path));
                }
            }

            // Also add modern apps (UWP)
            allApps.AddRange(GetUwpApps());

            // Sort and group by first letter
            var grouped = allApps
                .OrderBy(a => a.Name)
                .GroupBy(a => char.ToUpper(a.Name[0]))
                .Select(g => new AppGroup { Key = g.Key.ToString(), Items = g.ToList() })
                .ToList();

            var cvs = new CollectionViewSource
            {
                IsSourceGrouped = true,
                Source = grouped
            };
            _allAppsList.ItemsSource = cvs.View;
        }

        private List<AppItem> GetAppsFromDirectory(string dir)
        {
            var apps = new List<AppItem>();
            try
            {
                var files = Directory.GetFiles(dir, "*.lnk", SearchOption.AllDirectories);
                foreach (var file in files)
                {
                    var name = Path.GetFileNameWithoutExtension(file);
                    if (!name.StartsWith(".") && !name.Contains("uninstall", StringComparison.OrdinalIgnoreCase))
                    {
                        apps.Add(new AppItem 
                        { 
                            Name = name, 
                            Path = file, 
                            Icon = "\uE774", 
                            IsShortcut = true 
                        });
                    }
                }
            }
            catch { }
            return apps;
        }

        private List<AppItem> GetUwpApps()
        {
            // In a real implementation, this would query PackageManager
            // For now, return common UWP apps
            return new List<AppItem>
            {
                new AppItem { Name = "Microsoft Edge", Path = "microsoft-edge:", Icon = "\uE774" },
                new AppItem { Name = "Microsoft Store", Path = "ms-windows-store:", Icon = "\uE719" },
                new AppItem { Name = "设置", Path = "ms-settings:", Icon = "\uE713" },
                new AppItem { Name = "计算器", Path = "calculator:", Icon = "\uE8EF" },
                new AppItem { Name = "照片", Path = "ms-photos:", Icon = "\uE91B" },
                new AppItem { Name = "记事本", Path = "notepad.exe", Icon = "\uE70F" },
                new AppItem { Name = "终端", Path = "wt.exe", Icon = "\uE756" },
                new AppItem { Name = "画图", Path = "mspaint.exe", Icon = "\uE7FC" },
                new AppItem { Name = "截图工具", Path = "snippingtool:", Icon = "\uE724" },
                new AppItem { Name = "时钟", Path = "ms-clock:", Icon = "\uE70B" }
            };
        }

        private void LoadRecommendedFiles()
        {
            var recentFiles = new List<RecentFile>();
            
            // Get recent files from Windows Recent folder
            var recentPath = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Recent));
            if (Directory.Exists(recentPath))
            {
                try
                {
                    var files = Directory.GetFiles(recentPath)
                        .Select(f => new FileInfo(f))
                        .Where(f => f.Length > 0)
                        .OrderByDescending(f => f.LastWriteTime)
                        .Take(8)
                        .Select(f => new RecentFile 
                        { 
                            Name = f.Name.Replace(".lnk", ""), 
                            Path = f.FullName,
                            Icon = GetFileIcon(f.Extension)
                        })
                        .ToList();
                    recentFiles.AddRange(files);
                }
                catch { }
            }

            _recommendedFilesList.ItemsSource = recentFiles;
        }

        private string GetFileIcon(string extension)
        {
            return extension.ToLower() switch
            {
                ".pdf" => "\uE8A5",
                ".doc" or ".docx" => "\uE8A5",
                ".xls" or ".xlsx" => "\uE8A5",
                ".ppt" or ".pptx" => "\uE8A5",
                ".txt" => "\uE8A5",
                ".jpg" or ".png" or ".jpeg" => "\uE91B",
                ".mp4" or ".mkv" => "\uE714",
                ".mp3" or ".wav" => "\uE715",
                ".zip" or ".rar" => "\uE7BA",
                _ => "\uE8A5"
            };
        }

        private void OnSearchTextChanged(object sender, TextChangedEventArgs e)
        {
            var query = _searchBox.Text.ToLower();
            if (string.IsNullOrWhiteSpace(query))
            {
                _mainPivot.SelectedIndex = 0;
                return;
            }

            // Filter pinned apps
            if (_pinnedAppsList.ItemsSource is ObservableCollection<PinnedApp> pinned)
            {
                var filtered = pinned.Where(a => a.Name.ToLower().Contains(query)).ToList();
                // In a real implementation, we'd use a CollectionViewSource with filter
            }

            // Filter all apps
            if (query.Length > 1)
            {
                _mainPivot.SelectedIndex = 1;
            }
        }

        private void OnSearchKeyDown(object sender, KeyRoutedEventArgs e)
        {
            if (e.Key == Windows.System.VirtualKey.Enter)
            {
                // Launch first result
                if (_mainPivot.SelectedIndex == 0 && _pinnedAppsList.SelectedItem is PinnedApp app)
                {
                    LaunchApp(app);
                    Hide();
                }
                else if (_mainPivot.SelectedIndex == 1 && _allAppsList.SelectedItem is AppItem appItem)
                {
                    LaunchApp(appItem);
                    Hide();
                }
            }
        }

        private void OnPinnedAppClick(object sender, ItemClickEventArgs e)
        {
            if (e.ClickedItem is PinnedApp app)
            {
                LaunchApp(app);
                Hide();
            }
        }

        private void OnAllAppClick(object sender, ItemClickEventArgs e)
        {
            if (e.ClickedItem is AppItem app)
            {
                LaunchApp(app);
                Hide();
            }
        }

        private void OnRecommendedFileClick(object sender, ItemClickEventArgs e)
        {
            if (e.ClickedItem is RecentFile file)
            {
                try
                {
                    Process.Start(new ProcessStartInfo(file.Path) { UseShellExecute = true });
                }
                catch { }
                Hide();
            }
        }

        private void LaunchApp(PinnedApp app)
        {
            try
            {
                if (app.Path.StartsWith("ms-") || app.Path.Contains(":"))
                {
                    Process.Start(new ProcessStartInfo(app.Path) { UseShellExecute = true });
                }
                else
                {
                    Process.Start(new ProcessStartInfo(app.Path) { UseShellExecute = true });
                }
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Failed to launch {app.Name}: {ex.Message}");
            }
        }

        private void LaunchApp(AppItem app)
        {
            try
            {
                if (app.IsShortcut)
                {
                    Process.Start(new ProcessStartInfo(app.Path) { UseShellExecute = true });
                }
                else if (app.Path.Contains(":"))
                {
                    Process.Start(new ProcessStartInfo(app.Path) { UseShellExecute = true });
                }
                else
                {
                    Process.Start(new ProcessStartInfo(app.Path) { UseShellExecute = true });
                }
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Failed to launch {app.Name}: {ex.Message}");
            }
        }

        private void OnUnpinClick(object sender, RoutedEventArgs e)
        {
            if (_pinnedAppsList.ItemsSource is ObservableCollection<PinnedApp> pinned)
            {
                // In real implementation, remove from pinned list and save to settings
            }
        }

        private void OnUninstallClick(object sender, RoutedEventArgs e)
        {
            Process.Start(new ProcessStartInfo("ms-settings:appsfeatures") { UseShellExecute = true });
        }

        private void OnRunAsAdminClick(object sender, RoutedEventArgs e)
        {
            // Implementation would use ShellExecute with "runas" verb
        }

        private void OnOpenFileLocationClick(object sender, RoutedEventArgs e)
        {
            // Open containing folder
        }

        private void OnPinToTaskbarClick(object sender, RoutedEventArgs e)
        {
            // Pin to taskbar via TaskbarWindow - need to get the app item
            if (sender is FrameworkElement fe && fe.DataContext is PinnedApp app)
            {
                App.Current.TaskbarWindow?.PinApp(new TaskbarItem 
                { 
                    Name = app.Name, 
                    Icon = app.Icon, 
                    Path = app.Path, 
                    LaunchCommand = new RelayCommand(() => LaunchApp(app)) 
                });
            }
        }

        private void OnUserClick(object sender, RoutedEventArgs e)
        {
            var flyout = new MenuFlyout();
            
            flyout.Items.Add(new MenuFlyoutItem 
            { 
                Text = "更改账户设置", 
                Icon = new FontIcon { Glyph = "\uE713" },
                Command = new RelayCommand(() => 
                    Process.Start(new ProcessStartInfo("ms-settings:accounts") { UseShellExecute = true }))
            });
            
            flyout.Items.Add(new MenuFlyoutItem 
            { 
                Text = "锁定", 
                Icon = new FontIcon { Glyph = "\uE72E" },
                Command = new RelayCommand(() => 
                    LockWorkStation())
            });
            
            flyout.Items.Add(new MenuFlyoutItem 
            { 
                Text = "注销", 
                Icon = new FontIcon { Glyph = "\uE77B" },
                Command = new RelayCommand(() => 
                    ExitWindowsEx(0, 0))
            });

            flyout.ShowAt(_userButton);
        }

        private void OnSettingsClick(object sender, RoutedEventArgs e)
        {
            Process.Start(new ProcessStartInfo("ms-settings:") { UseShellExecute = true });
            Hide();
        }

        private void OnPowerClick(object sender, RoutedEventArgs e)
        {
            var flyout = new MenuFlyout
            {
                Placement = FlyoutPlacementMode.BottomEdgeAlignedLeft
            };

            var sleepItem = new MenuFlyoutItem 
            { 
                Text = "睡眠", 
                Icon = new FontIcon { Glyph = "\uE7E7" }
            };
            sleepItem.Click += (s, e) => SetSuspendState(false, true, false);
            flyout.Items.Add(sleepItem);
            
            var shutdownItem = new MenuFlyoutItem 
            { 
                Text = "关机", 
                Icon = new FontIcon { Glyph = "\uE7E7" }
            };
            shutdownItem.Click += (s, e) => ExitWindowsEx(0x0008, 0);
            flyout.Items.Add(shutdownItem);
            
            var restartItem = new MenuFlyoutItem 
            { 
                Text = "重启", 
                Icon = new FontIcon { Glyph = "\uE777" }
            };
            restartItem.Click += (s, e) => ExitWindowsEx(0x0002, 0);
            flyout.Items.Add(restartItem);

            flyout.ShowAt(_powerButton);
        }

        private void OnActivated(object sender, WindowActivatedEventArgs e)
        {
            if (e.WindowActivationState == WindowActivationState.Deactivated)
            {
                // Auto-hide after short delay
                _ = Task.Delay(200).ContinueWith(_ => 
                {
                    DispatcherQueue.TryEnqueue(() => 
                    {
                        if (this.Visible && !IsPointerOverMenu())
                        {
                            Hide();
                        }
                    });
                });
            }
        }

        private void OnClosed(object sender, WindowEventArgs e)
        {
            // Cleanup
        }

        // Win32 P/Invokes
        [DllImport("user32.dll")]
        private static extern bool GetCursorPos(out POINT lpPoint);

        [DllImport("user32.dll")]
        private static extern bool ScreenToClient(IntPtr hWnd, ref POINT lpPoint);

        [DllImport("user32.dll")]
        private static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);

        [DllImport("user32.dll")]
        private static extern void LockWorkStation();

        [DllImport("user32.dll")]
        private static extern bool ExitWindowsEx(uint uFlags, uint dwReason);

        [DllImport("powrprof.dll")]
        private static extern bool SetSuspendState(bool hibernate, bool forceCritical, bool disableWakeEvent);

        private int GetScreenWidth() => GetSystemMetrics(0);
        private int GetScreenHeight() => GetSystemMetrics(1);

        [DllImport("user32.dll")]
        private static extern int GetSystemMetrics(int nIndex);

        private string GetUserName() => Environment.UserName;
        private string GetUserEmail() => "user@example.com";

        private Windows.UI.Color ColorFromArgb(byte a, byte r, byte g, byte b)
        {
            return Windows.UI.Color.FromArgb(a, r, g, b);
        }
    }

    // Data Models
    public class PinnedApp
    {
        public string Name { get; set; } = "";
        public string Icon { get; set; } = "\uE774";
        public string Path { get; set; } = "";
        public bool IsPinned { get; set; }
    }

    public class AppItem
    {
        public string Name { get; set; } = "";
        public string Icon { get; set; } = "\uE774";
        public string Path { get; set; } = "";
        public bool IsShortcut { get; set; }
        public bool HasSubmenu { get; set; }
    }

    public class AppGroup
    {
        public string Key { get; set; } = "";
        public List<AppItem> Items { get; set; } = new();
    }

    public class RecentFile
    {
        public string Name { get; set; } = "";
        public string Path { get; set; } = "";
        public string Icon { get; set; } = "\uE8A5";
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct POINT { public int X; public int Y; }

    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left; public int Top; public int Right; public int Bottom; public int Width => Right - Left; public int Height => Bottom - Top; }
}