using Microsoft.UI.Windowing;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Shapes;
using System;
using System.Linq;
using System.Runtime.InteropServices;
using Windows.Foundation;
using Windows.Graphics;

namespace BatteryMonitor;

public sealed partial class HistoryWindow : Window
{
    [DllImport("user32.dll")] private static extern uint GetDpiForWindow(nint hwnd);
    private Snapshot? data;
    private Reading[] shown = [];
    private readonly TextBlock[] values = new TextBlock[5];
    private long start, span;
    internal event Action<int>? ClearRequested;

    public HistoryWindow()
    {
        InitializeComponent();
        ExtendsContentIntoTitleBar = true;
        SetTitleBar(AppTitleBar);
        AppWindow.TitleBar.ButtonBackgroundColor = Microsoft.UI.Colors.Transparent;
        AppWindow.TitleBar.ButtonInactiveBackgroundColor = Microsoft.UI.Colors.Transparent;
        Period.SelectedIndex = 1;
        string[] names = ["Latest", "Lowest", "Highest", "Change", "Readings"];
        for (int i = 0; i < names.Length; i++) {
            Stats.ColumnDefinitions.Add(new ColumnDefinition());
            var column = new StackPanel { Spacing = 4 };
            column.Children.Add(new TextBlock { Text = names[i], FontSize = 12, Opacity = .78 });
            values[i] = new TextBlock { FontSize = 20, FontWeight = Microsoft.UI.Text.FontWeights.SemiBold };
            column.Children.Add(values[i]);
            Grid.SetColumn(column, i);
            Stats.Children.Add(column);
        }
        var hwnd = WinRT.Interop.WindowNative.GetWindowHandle(this);
        double scale = GetDpiForWindow(hwnd) / 96.0;
        var area = DisplayArea.GetFromWindowId(AppWindow.Id, DisplayAreaFallback.Primary).WorkArea;
        int width = Math.Min(area.Width, (int)(760 * scale));
        int height = Math.Min(area.Height, (int)(660 * scale));
        AppWindow.MoveAndResize(new RectInt32(area.X + (area.Width - width) / 2, area.Y + (area.Height - height) / 2, width, height));
        if (AppWindow.Presenter is OverlappedPresenter p)
            p.PreferredMinimumWidth = Math.Min(width, (int)(540 * scale));
        AppWindow.SetIcon(System.IO.Path.Combine(AppContext.BaseDirectory, "battery-monitor.ico"));
    }

    internal void BringForward()
    {
        if (AppWindow.Presenter is OverlappedPresenter p && p.State == OverlappedPresenterState.Minimized) p.Restore();
        Activate();
        AppWindow.MoveInZOrderAtTop();
    }

    internal void SetData(Snapshot next)
    {
        if (data?.Model != next.Model) Confirmation.Hide();
        data = next;
        Device.Text = next.Model == 0x100 ? "Finalmouse UltralightX" : "Finalmouse Starlight X";
        string state = (next.State & 3) switch {
            1 => "Charging", 2 => "Sleeping", 3 => "Receiver disconnected", _ => "2.4 GHz receiver"
        };
        Status.Text = (next.Level >= 0 ? $"{next.Level}%  ·  " : "") + state +
                      ((next.State & 4) != 0 ? "  ·  Recording paused" : "");
        bool ready = next.Hours > 0 && next.State == 0;
        int hours = ready ? (int)Math.Round(next.Hours) : 0;
        Estimate.Text = ready ? hours >= 24 ? $"~{hours / 24} d {hours % 24} h" : hours < 1 ? "<1 h" : $"~{hours} h"
            : next.State != 0 ? "—" : "Collecting data";
        Reason.Text = ready ? "Based on recent discharge while using this mouse."
            : (next.State & 4) != 0 ? "Resume recording to update the estimate."
            : next.State == 1 ? "Estimates resume after charging."
            : next.State != 0 ? "Waiting for a new mouse reading."
            : "Needs four readings over two hours and a drop of at least three percentage points.";
        Prompt.Text = $"Clear all battery readings for {Device.Text}? This can’t be undone.";
        Clear.IsEnabled = next.Points.Length != 0;
        Refresh();
    }

    private void Refresh()
    {
        if (data is null || Period.SelectedIndex < 0) return;
        int days = Period.SelectedIndex switch { 0 => 1, 1 => 7, _ => 30 };
        span = days * 86400L;
        start = DateTimeOffset.UtcNow.ToUnixTimeSeconds() - span;
        Since.Text = days == 1 ? "24 hours ago" : $"{days} days ago";
        shown = data.Points.Where(p => p.Time >= start && p.Time <= start + span).ToArray();
        int n = shown.Length;
        values[0].Text = n > 0 ? $"{shown[^1].Level}%" : "—";
        values[1].Text = n > 0 ? $"{shown.Min(p => p.Level)}%" : "—";
        values[2].Text = n > 0 ? $"{shown.Max(p => p.Level)}%" : "—";
        values[3].Text = n > 1 ? $"{shown[^1].Level - shown[0].Level:+0;-0;0} pp" : "—";
        values[4].Text = n.ToString();
        Chart.Visibility = n > 1 ? Visibility.Visible : Visibility.Collapsed;
        Notice.Text = n == 0 ? "No readings in this period." : n == 1
            ? "The chart will appear after the next reading." : "Dashed lines show increases. Gaps indicate missing readings.";
        Notice.FontSize = 12;
        DrawPlot();
    }

    private void DrawPlot(double? testWidth = null)
    {
        if (shown.Length < 2 || (testWidth ?? Plot.ActualWidth) <= 0) return;
        Plot.Children.Clear();
        Labels.Children.Clear();
        double w = testWidth ?? Plot.ActualWidth, h = Plot.Height;
        var foreground = Device.Foreground;
        var accent = (Brush)Application.Current.Resources["AccentFillColorDefaultBrush"];
        for (int i = 0; i < 5; i++) {
            double y = h * i / 4;
            var label = new TextBlock { Text = $"{100 - 25 * i}%", FontSize = 12, Opacity = .75,
                                       Width = 38, TextAlignment = TextAlignment.Right };
            Canvas.SetTop(label, y - 9);
            Labels.Children.Add(label);
            Plot.Children.Add(new Line { X2 = w, Y1 = y, Y2 = y, Stroke = foreground, Opacity = .15 });
        }
        // Batch the segments in two paths, keeping the control count bounded.
        var lines = new PathGeometry();
        var increases = new PathGeometry();
        Point previous = default;
        for (int i = 0; i < shown.Length; i++) {
            var sample = shown[i];
            Point point = new(w * (sample.Time - start) / span, h * (100 - sample.Level) / 100);
            bool join = i > 0 && sample.Time - shown[i - 1].Time is > 0 and <= 14400 &&
                        Math.Abs(sample.Level - shown[i - 1].Level) <= 25;
            if (join) {
                var fig = new PathFigure { StartPoint = previous, IsClosed = false, IsFilled = false };
                fig.Segments.Add(new LineSegment { Point = point });
                (sample.Level > shown[i - 1].Level ? increases : lines).Figures.Add(fig);
            }
            if (!join || i == shown.Length - 1 || shown.Length < 48) {
                var dot = new Ellipse { Width = 6, Height = 6, Fill = accent };
                Canvas.SetLeft(dot, point.X - 3);
                Canvas.SetTop(dot, point.Y - 3);
                Plot.Children.Add(dot);
            }
            previous = point;
        }
        Plot.Children.Add(new Path { Data = lines, Stroke = accent, StrokeThickness = 2.5 });
        Plot.Children.Add(new Path { Data = increases, Stroke = foreground, StrokeThickness = 2,
                                     StrokeDashArray = new DoubleCollection { 3, 2 } });
    }

    private void RangeChanged(object sender, SelectionChangedEventArgs e) => Refresh();
    private void PlotResized(object sender, SizeChangedEventArgs e) => DrawPlot();
    private void ThemeChanged(FrameworkElement sender, object args) => DrawPlot();
    private void CancelClick(object sender, RoutedEventArgs e) => Confirmation.Hide();
    private void ClearClick(object sender, RoutedEventArgs e) {
        Confirmation.Hide();
        if (data is not null) ClearRequested?.Invoke(data.Model);
    }

    internal void CheckControls()
    {
        // A machine-wide runtime must not mask missing files in an offline build.
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, ExactSpelling = true)]
        static extern nint GetModuleHandleW(string file);
        foreach (string name in new[] { "Microsoft.ui.xaml.dll", "Microsoft.WindowsAppRuntime.dll" }) {
            if (GetModuleHandleW(System.IO.Path.Combine(AppContext.BaseDirectory, name)) == 0)
                throw new InvalidOperationException($"Expected app-local {name}");
        }
        if (!ExtendsContentIntoTitleBar || AppTitleBar.IconSource is null || AppTitleBar.Title != Title ||
            SystemBackdrop is not MicaBackdrop || Content is not FrameworkElement root)
            throw new InvalidOperationException("Integrated title bar");
        if (Period.SelectedIndex != 1 || Period.Items.Count != 3 || Clear.Flyout != Confirmation)
            throw new InvalidOperationException("History controls");
        long now = DateTimeOffset.UtcNow.ToUnixTimeSeconds();
        Reading[] samples = [new(now - 8 * 86400, 100, false), new(now - 90000, 99, false),
                             new(now - 3600, 92, false), new(now - 60, 88, false), new(now, 90, true)];
        SetData(new(256, 90, 0, 26, samples));
        if (shown.Length != 4 || values[0].Text != "90%" || values[1].Text != "88%" ||
            values[2].Text != "99%" || values[3].Text != "-9 pp" || values[4].Text != "4" ||
            Estimate.Text != "~1 d 2 h" || !Device.Text.Contains("UltralightX"))
            throw new InvalidOperationException("Weekly summary");
        foreach (var theme in new[] { ElementTheme.Dark, ElementTheme.Light }) {
            root.RequestedTheme = theme;
            root.Measure(new Size(760, 660));
            root.Arrange(new Rect(0, 0, 760, 660));
            DrawPlot(624);
            // The long gap must not become a segment. Only the last segment rises.
            var paths = Plot.Children.OfType<Path>().ToArray();
            if (Labels.Children.Count != 5 || paths.Length != 2 ||
                paths[0].Data is not PathGeometry line || line.Figures.Count != 1 ||
                paths[1].Data is not PathGeometry rise || rise.Figures.Count != 1 ||
                paths[1].StrokeDashArray.Count != 2)
                throw new InvalidOperationException("Chart paths");
        }
        Period.SelectedIndex = 0;
        Refresh();
        if (shown.Length != 3 || values[3].Text != "-2 pp") throw new InvalidOperationException("Day filter");
        Period.SelectedIndex = 2;
        Refresh();
        if (shown.Length != 5 || !Clear.IsEnabled) throw new InvalidOperationException("Month filter");
        SetData(new(0x301, 90, 1, 26, [samples[^1]]));
        if (Chart.Visibility != Visibility.Collapsed || !Status.Text.Contains("Charging") ||
            !Prompt.Text.Contains("Starlight X") || Estimate.Text != "—" || !Clear.IsEnabled)
            throw new InvalidOperationException("Charging and single sample");
        int requested = 0;
        ClearRequested += model => requested = model;
        CancelClick(this, new RoutedEventArgs());
        if (requested != 0) throw new InvalidOperationException("Cancel clear");
        ClearClick(this, new RoutedEventArgs());
        if (requested != 0x301) throw new InvalidOperationException("Clear selected mouse");
        SetData(new(256, 88, 4, 26, samples));
        if (!Status.Text.Contains("Recording paused") || Estimate.Text != "—")
            throw new InvalidOperationException("Paused recording");
        SetData(new(256, -1, 2, -1, samples));
        if (Status.Text != "Sleeping") throw new InvalidOperationException("Sleeping");
        SetData(new(256, -1, 3, -1, []));
        if (Clear.IsEnabled || Chart.Visibility != Visibility.Collapsed || values[4].Text != "0" ||
            Status.Text != "Receiver disconnected") throw new InvalidOperationException("Empty state");
    }
}
