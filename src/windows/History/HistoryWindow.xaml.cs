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

namespace WinPanel;

public sealed partial class HistoryWindow : Window
{
    [DllImport("user32.dll")] private static extern uint GetDpiForWindow(nint hwnd);
    private Snapshot? data;
    private Reading[] shown = [];
    private readonly TextBlock[] infoValues;
    private readonly StackPanel[] infoFields;
    private long start, span;
    internal event Action<int>? ClearRequested;

    public HistoryWindow()
    {
        InitializeComponent();
        AppVersion.Text = $"{Title} {typeof(HistoryWindow).Assembly.GetName().Version!.ToString(3)}";
        ExtendsContentIntoTitleBar = true;
        SetTitleBar(AppTitleBar);
        AppWindow.TitleBar.ButtonBackgroundColor = Microsoft.UI.Colors.Transparent;
        AppWindow.TitleBar.ButtonInactiveBackgroundColor = Microsoft.UI.Colors.Transparent;
        Period.SelectedIndex = 1;
        string[] labels = ["Battery voltage", "Discharge rate", "Since last charge",
                           "DPI", "Polling rate", "Wireless signal", "Lift-off distance", "Motion Sync", "Connection",
                           "Mouse firmware", "Dongle RF firmware", "Dongle USB firmware"];
        infoFields = new StackPanel[labels.Length];
        infoValues = new TextBlock[labels.Length];
        int columns = InfoGrid.ColumnDefinitions.Count;
        for (int i = 0; i < labels.Length; i++) {
            if (i % columns == 0) InfoGrid.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            var field = infoFields[i] = new StackPanel { Spacing = 3 };
            field.Children.Add(new TextBlock { Text = labels[i], FontSize = 12, Opacity = .78,
                                               TextWrapping = TextWrapping.Wrap });
            infoValues[i] = new TextBlock { FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                                            TextWrapping = TextWrapping.Wrap, IsTextSelectionEnabled = true };
            field.Children.Add(infoValues[i]);
            Grid.SetRow(field, i / columns);
            Grid.SetColumn(field, i % columns);
            InfoGrid.Children.Add(field);
        }
        var hwnd = WinRT.Interop.WindowNative.GetWindowHandle(this);
        double scale = GetDpiForWindow(hwnd) / 96.0;
        var area = DisplayArea.GetFromWindowId(AppWindow.Id, DisplayAreaFallback.Primary).WorkArea;
        int width = Math.Min(area.Width, (int)(832 * scale));
        int height = Math.Min(area.Height, (int)(752 * scale));
        AppWindow.MoveAndResize(new RectInt32(area.X + (area.Width - width) / 2, area.Y + (area.Height - height) / 2, width, height));
        if (AppWindow.Presenter is OverlappedPresenter p)
            p.PreferredMinimumWidth = Math.Min(width, (int)(540 * scale));
        AppWindow.SetIcon(System.IO.Path.Combine(AppContext.BaseDirectory, "winpanel.ico"));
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
        Level.Text = next.Level >= 0 ? $"{next.Level}%" : "—";
        // Segoe Fluent Icons Battery0 through Battery9 are contiguous. Battery10 is separate.
        int bars = Math.Clamp(next.Level, 0, 100) / 10;
        BatteryIcon.Glyph = bars == 10 ? "\uE83F" : ((char)(0xE850 + bars)).ToString();
        Status.Text = state + ((next.State & 4) != 0 ? "  ·  Recording paused" : "");
        bool ready = next.Hours > 0 && next.State == 0;
        int hours = ready ? (int)Math.Round(next.Hours) : 0;
        Estimate.Text = ready ? hours >= 24 ? $"~{hours / 24} d {hours % 24} h" : hours < 1 ? "<1 h" : $"~{hours} h"
            : next.State != 0 ? "—" : "Collecting data";
        Estimate.FontSize = next.State == 0 && !ready ? 14 : 20;
        Reason.Text = ready ? "Based on recent use"
            : (next.State & 4) != 0 ? "Resume recording for an estimate"
            : next.State == 1 ? "Resumes after charging"
            : next.State != 0 ? "Waiting for a reading"
            : "Needs 4 readings over 2 hours and a 3-point drop.";
        Prompt.Text = $"Clear all battery readings for {Device.Text}? This can’t be undone.";
        Clear.IsEnabled = next.Points.Length != 0;
        UpdateDetails(next);
        Refresh();
    }

    private void SummaryResized(object sender, SizeChangedEventArgs e) => ArrangeSummary(e.NewSize.Width);

    private void ArrangeSummary(double width)
    {
        // Keep equal card widths when the window narrows to two cards per row.
        int columns = width < 660 ? 2 : 4;
        int span = 4 / columns;
        if (Grid.GetColumnSpan((Border)Stats.Children[0]) == span) return;
        Stats.RowSpacing = columns == 2 ? Stats.ColumnSpacing : 0;
        for (int i = 0; i < Stats.Children.Count; i++) {
            var card = (Border)Stats.Children[i];
            Grid.SetRow(card, i / columns);
            Grid.SetColumn(card, i % columns * span);
            Grid.SetColumnSpan(card, span);
        }
    }

    private void DetailsResized(object sender, SizeChangedEventArgs e)
    {
        if (!Details.IsExpanded || e.NewSize.Height <= e.PreviousSize.Height) return;
        double height = e.NewSize.Height + HistoryContent.Spacing + Credits.Margin.Top + Credits.ActualHeight;
        if (height <= HistoryScroll.ViewportHeight) Credits.StartBringIntoView();
        else Details.StartBringIntoView();
    }

    private static string SinceCharge(Snapshot snapshot, long now)
    {
        if ((snapshot.State & 3) == 1) return "Charging";
        var points = snapshot.Points;
        int last = Array.FindLastIndex(points, p => p.Charging);
        if (last < 0 || last + 1 >= points.Length) return "Not recorded";
        long end = points[last + 1].Time;
        if (end <= points[last].Time || end - points[last].Time > 3600 || end > now) return "Unknown";
        var age = TimeSpan.FromSeconds(now - end);
        if (age.Days > 0) return $"~{age.Days} d {age.Hours} h";
        if (age.Hours > 0) return $"~{age.Hours} h {age.Minutes} min";
        return age.Minutes > 0 ? $"~{age.Minutes} min" : "<1 min";
    }

    private void UpdateDetails(Snapshot snapshot)
    {
        var info = snapshot.Info;
        foreach (var value in infoValues) value.Text = "—";
        infoValues[2].Text = SinceCharge(snapshot, DateTimeOffset.UtcNow.ToUnixTimeSeconds());
        if (info is null) return;
        if (info.Millivolts > 0) infoValues[0].Text = $"{info.Millivolts / 1000.0:F3} V";
        if (snapshot.State == 0 && info.Rate > 0) infoValues[1].Text = $"~{info.Rate:0.##} pp/h";
        if (info.Dpi > 0) infoValues[3].Text = info.Dpi.ToString();
        if (info.Hz > 0) infoValues[4].Text = $"{info.Hz} Hz";
        if (info.Rssi < 0) infoValues[5].Text = $"{info.Rssi} dBm";
        if (info.LiftOffTenths > 0) infoValues[6].Text = $"{info.LiftOffTenths / 10.0:0.#} mm";
        infoValues[7].Text = info.MotionSync switch { 0 => "Off", 1 => "On", _ => "—" };
        if ((snapshot.State & 3) < 2) infoValues[8].Text = "2.4 GHz";
        if (info.Mouse.Length > 0) infoValues[9].Text = info.Mouse;
        if (info.Radio.Length > 0) infoValues[10].Text = info.Radio;
        if (info.Usb.Length > 0) infoValues[11].Text = info.Usb;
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
        RangeLabel.Text = ((ComboBoxItem)Period.SelectedItem).Content.ToString();
        ReadingCount.Text = n.ToString();
        Change.Text = n > 1 ? $"{shown[^1].Level - shown[0].Level:+0;-0;0} pp" : "—";
        Extremes.Text = n > 0 ? $"Low {shown.Min(p => p.Level)}%  ·  High {shown.Max(p => p.Level)}%" : "No readings";
        Latest.Text = n > 0
            ? $"Last recorded {shown[^1].Level}%  ·  {DateTimeOffset.FromUnixTimeSeconds(shown[^1].Time).ToLocalTime():g}"
            : "No readings in this period";
        Chart.Visibility = n > 1 ? Visibility.Visible : Visibility.Collapsed;
        Notice.Text = n == 0 ? "Choose a longer period or wait for a new reading." : n == 1
            ? "The chart will appear after the next reading." : "Dashed lines show increases. Gaps indicate missing readings.";
        DrawPlot();
    }

    private void DrawPlot(double? testWidth = null)
    {
        if (shown.Length < 2 || (testWidth ?? Plot.ActualWidth) <= 0) return;
        Plot.Children.Clear();
        Labels.Children.Clear();
        double w = testWidth ?? Plot.ActualWidth, h = Plot.Height;
        var foreground = Level.Foreground;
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
        if (!ExtendsContentIntoTitleBar || AppTitleBar.IconSource is null || Title != "WinPanel" ||
            SystemBackdrop is not MicaBackdrop || Content is not FrameworkElement root)
            throw new InvalidOperationException("Integrated title bar");
        if (Period.SelectedIndex != 1 || Period.Items.Count != 3 || Clear.Flyout != Confirmation ||
            Confirmation.Placement != Microsoft.UI.Xaml.Controls.Primitives.FlyoutPlacementMode.BottomEdgeAlignedRight)
            throw new InvalidOperationException("History controls");
        long now = DateTimeOffset.UtcNow.ToUnixTimeSeconds();
        var info = new DeviceInfo(4236, 2, 1600, 4000, 0, 10, -35, "8.0.3", "8.0.2", "8.0.1");
        var test = new Snapshot(256, 84, 0, 42, [new(now - 7800, 90, true), new(now - 7200, 90, false)], info);
        SetData(test);
        if (!AppVersion.Text.StartsWith("WinPanel ") ||
            !Version.TryParse(AppVersion.Text["WinPanel ".Length..], out var version) ||
            version.Build < 0 || version.Revision >= 0)
            throw new InvalidOperationException("Expected a three-part WinPanel version in the footer");
        if (Credits.Children.Last() != FooterMarks || !ReferenceEquals(Details.Content, InfoGrid) ||
            FooterMarks.Children.Count != 2 || FooterMarks.Children[0] is not Path ||
            FooterMarks.Children[1] != HardwareMarks ||
            HardwareMarks.Source is not Microsoft.UI.Xaml.Media.Imaging.SvgImageSource svg ||
            svg.UriSource.AbsoluteUri != "ms-appx:///footer.svg")
            throw new InvalidOperationException("Footer symbols must follow the credits outside device information");
        Details.IsExpanded = true;
        if (InfoGrid.ColumnDefinitions.Count != 3 || InfoGrid.RowDefinitions.Count != 4 ||
            HardwareMarks.Visibility != Visibility.Visible)
            throw new InvalidOperationException("Device information grid");
        for (int i = 0; i < infoFields.Length; i++) {
            if (Grid.GetRow(infoFields[i]) != i / 3 || Grid.GetColumn(infoFields[i]) != i % 3 ||
                infoFields[i].Children[1] != infoValues[i])
                throw new InvalidOperationException("Device information cell");
        }
        if (infoValues[1].Text != "~2 pp/h" || infoValues[3].Text != "1600" ||
            infoValues[4].Text != "4000 Hz" || infoValues[5].Text != "-35 dBm" ||
            infoValues[6].Text != "1 mm" || infoValues[7].Text != "Off" || infoValues[11].Text != "8.0.1" ||
            SinceCharge(test, now) != "~2 h 0 min" || SinceCharge(test with { Points = [] }, now) != "Not recorded")
            throw new InvalidOperationException("Device information");
        foreach (int model in new[] { 0x300, 0x301 }) {
            SetData(test with { Model = model, Info = info with { Hz = 1000, LiftOffTenths = 7, Usb = "1.2.10" } });
            if (Device.Text != "Finalmouse Starlight X" || infoFields.Any(f => f.Visibility != Visibility.Visible) ||
                HardwareMarks.Visibility != Visibility.Visible ||
                infoValues[4].Text != "1000 Hz" || infoValues[6].Text != $"{0.7:0.#} mm" ||
                infoValues[11].Text != "1.2.10")
                throw new InvalidOperationException("Starlight X details");
            SetData(test with { Model = model, State = 2, Info = null });
            if (infoValues.Skip(3).Any(v => v.Text != "—"))
                throw new InvalidOperationException("Stale device information");
        }
        Details.IsExpanded = false;
        Reading[] samples = [new(now - 8 * 86400, 100, false), new(now - 90000, 99, false),
                             new(now - 3600, 92, false), new(now - 60, 88, false), new(now, 90, true)];
        SetData(new(256, 89, 0, 26, samples));
        if (shown.Length != 4 || Level.Text != "89%" || !Latest.Text.StartsWith("Last recorded 90%") ||
            Extremes.Text != "Low 88%  ·  High 99%" || Change.Text != "-9 pp" || ReadingCount.Text != "4" ||
            RangeLabel.Text != "Last 7 days" ||
            Estimate.Text != "~1 d 2 h" || Device.Text != "Finalmouse UltralightX" || AppTitleBar.Title != Title)
            throw new InvalidOperationException("Weekly summary");
        foreach (var theme in new[] { ElementTheme.Dark, ElementTheme.Light }) {
            root.RequestedTheme = theme;
            foreach (int width in new[] { 832, 1640, 2560, 540, 760 }) {
                ArrangeSummary(width - 48);
                int height = width == 2560 ? 1400 : 660;
                root.Measure(new Size(width, height));
                root.Arrange(new Rect(0, 0, width, height));
                // The hidden window has no active ScrollViewer. Simulate its full layout slot.
                HistoryViewport.Measure(new Size(width, double.PositiveInfinity));
                double extent = Math.Max(height, HistoryViewport.DesiredSize.Height);
                HistoryViewport.Arrange(new Rect(0, 0, width, extent));
                var origin = HistoryContent.ActualOffset;
                if (Math.Abs(origin.X + HistoryContent.ActualWidth / 2 - width / 2.0) > 1 ||
                    Math.Abs(origin.Y) > 1 ||
                    Math.Abs(HistoryContent.ActualWidth - Math.Min(width, HistoryContent.MaxWidth)) > 1)
                    throw new InvalidOperationException("History content must stay top-aligned and horizontally centered");
                static double Top(FrameworkElement row) =>
                    Microsoft.UI.Xaml.Controls.Primitives.LayoutInformation.GetLayoutSlot(row).Y;
                if (Stats.Children.Count != 4 || Grid.GetRow((Border)Stats.Children[3]) != (width == 540 ? 1 : 0) ||
                    !Heading.Children.Contains(Period) || !Heading.Children.Contains(Clear) ||
                    Grid.GetColumn(Clear) != Grid.GetColumn(Period) + 1 || Top(Clear) != Top(Period) ||
                    !DeviceRow.Children.Contains(Device) || !DeviceRow.Children.Contains(Latest) ||
                    !(Top(Heading) < Top(DeviceRow) && Top(DeviceRow) < Top(Stats) &&
                      Top(Stats) < Top(HistoryCard) && Top(HistoryCard) < Top(Details) && Top(Details) < Top(Credits)))
                    throw new InvalidOperationException("History layout");
            }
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
        if (shown.Length != 3 || Change.Text != "-2 pp" || RangeLabel.Text != "Last 24 hours")
            throw new InvalidOperationException("Day filter");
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
        if (Clear.IsEnabled || Chart.Visibility != Visibility.Collapsed || ReadingCount.Text != "0" ||
            Status.Text != "Receiver disconnected" || Latest.Text != "No readings in this period" ||
            AppTitleBar.Title != Title || !string.IsNullOrEmpty(AppTitleBar.Subtitle))
            throw new InvalidOperationException("Empty state");
    }
}
