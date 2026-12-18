using Microsoft.UI.Xaml;
using System;

namespace BatteryMonitor;

public partial class App : Application
{
    private HistoryWindow? window;
    private Feed? feed;

    public App() => InitializeComponent();

    protected override void OnLaunched(LaunchActivatedEventArgs args)
    {
        var cmd = Environment.GetCommandLineArgs();
        if (cmd.Length == 2 && cmd[1] == "--test") {
            window = new HistoryWindow();
            window.CheckControls();
            window.Close();
            Exit();
            return;
        }
        if (cmd.Length != 6 || cmd[1] is not ("--watch" or "--test-watch")) { Exit(); return; }
        window = new HistoryWindow();
        feed = new Feed(cmd);
        window.ClearRequested += feed.RequestClear;
        window.Closed += (_, _) => feed.Stop();
        feed.Start(window, cmd[1] == "--test-watch");
    }
}
