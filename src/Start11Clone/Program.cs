using Microsoft.UI.Dispatching;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using Windows.ApplicationModel;
using Windows.ApplicationModel.Activation;
using WinRT;

namespace Start11Clone
{
    /// <summary>
    /// Main entry point for Start11 Clone - Win11 Style Start Menu and Taskbar
    /// </summary>
    public sealed partial class App : Application
    {
        private Window? _mainWindow;
        private StartMenuWindow? _startMenuWindow;
        private TaskbarWindow? _taskbarWindow;
        private DispatcherQueueController? _dispatcherQueueController;
        
        public new static App Current => (App)Application.Current;
        public StartMenuWindow? StartMenuWindow => _startMenuWindow;
        public TaskbarWindow? TaskbarWindow => _taskbarWindow;

        public App()
        {
            this.InitializeComponent();
            this.UnhandledException += OnUnhandledException;
        }

        private void OnUnhandledException(object sender, Microsoft.UI.Xaml.UnhandledExceptionEventArgs e)
        {
            Debug.WriteLine($"Unhandled exception: {e.Exception}");
            e.Handled = true;
        }

        protected override void OnLaunched(Microsoft.UI.Xaml.LaunchActivatedEventArgs args)
        {
            // Ensure we have a dispatcher queue for the UI thread
            if (_dispatcherQueueController == null)
            {
                DispatcherQueueOptions options = new()
                {
                    dwSize = (uint)Marshal.SizeOf<DispatcherQueueOptions>(),
                    threadType = 2, // DQTYPE_THREAD_CURRENT
                    apartmentType = 2 // DQTAT_COM_STA
                };
                CreateDispatcherQueueController(options, out _dispatcherQueueController);
            }

            // Create and show the taskbar (always visible)
            _taskbarWindow = new TaskbarWindow();
            _taskbarWindow.Activate();

            // Create start menu window (hidden by default)
            _startMenuWindow = new StartMenuWindow();
            
            // Register global hotkey for Win key
            RegisterGlobalHotkeys();

            // Ensure single instance
            EnsureSingleInstance();
        }

        private void EnsureSingleInstance()
        {
            // Use a named mutex to ensure only one instance runs
            bool createdNew;
            var mutex = new System.Threading.Mutex(true, "Global\\Start11Clone_SingleInstance", out createdNew);
            if (!createdNew)
            {
                // Another instance is running, activate it and exit
                Current.Exit();
            }
        }

        private void RegisterGlobalHotkeys()
        {
            // Register Win key (VK_LWIN = 0x5B) as global hotkey to toggle start menu
            // Note: In a real implementation, this would use RegisterHotKey P/Invoke
            // For WinUI 3, we handle this via the taskbar's Win key detection
        }

        public void ToggleStartMenu()
        {
            if (_startMenuWindow != null)
            {
                if (_startMenuWindow.IsVisible)
                {
                    _startMenuWindow.Hide();
                }
                else
                {
                    _startMenuWindow.Show();
                }
            }
        }

        [DllImport("CoreMessaging.dll", CharSet = CharSet.Unicode)]
        private static extern int CreateDispatcherQueueController(
            DispatcherQueueOptions options,
            out DispatcherQueueController dispatcherQueueController);
    }

    // DispatcherQueueOptions struct for CreateDispatcherQueueController
    [StructLayout(LayoutKind.Sequential)]
    public struct DispatcherQueueOptions
    {
        public uint dwSize;
        public int threadType;
        public int apartmentType;
    }
}