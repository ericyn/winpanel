using Microsoft.Win32.SafeHandles;
using System;
using System.Runtime.InteropServices;
using System.Threading;

namespace BatteryMonitor;

internal readonly record struct Reading(long Time, int Level, bool Charging);
internal sealed record DeviceInfo(int Millivolts, double Rate, int Dpi, int Hz, int MotionSync,
    int LiftOffTenths, int Rssi, string Mouse, string Radio, string Usb);
internal sealed record Snapshot(int Model, int Level, int State, double Hours, Reading[] Points,
    DeviceInfo? Info = null);

// Mirrors mouse_history.h. No file access or HID handles in the viewer.
internal sealed class Feed
{
    [DllImport("kernel32.dll")] private static extern nint MapViewOfFile(nint mapping, uint access, uint high, uint low, nuint length);
    [DllImport("user32.dll")] private static extern bool PostMessageW(nint hwnd, uint msg, nint wp, nint lp);

    private const int Header = 144, Stride = 16, MaxCount = 16000;
    private readonly nint view;
    private readonly Mutex gate = new();
    private readonly EventWaitHandle wake = new(false, EventResetMode.AutoReset);
    private readonly EventWaitHandle parent = new(false, EventResetMode.ManualReset);
    private volatile bool closed;
    private int owner;

    public Feed(string[] args)
    {
        using var mapping = new SafeFileHandle(nint.Parse(args[2]), true);
        view = MapViewOfFile(mapping.DangerousGetHandle(), 2, 0, 0, Header + Stride * MaxCount);
        gate.SafeWaitHandle = new SafeWaitHandle(nint.Parse(args[3]), true);
        wake.SafeWaitHandle = new SafeWaitHandle(nint.Parse(args[4]), true);
        parent.SafeWaitHandle = new SafeWaitHandle(nint.Parse(args[5]), true);
    }

    private DeviceInfo ReadInfo()
    {
        int Number(int offset) => Marshal.ReadInt32(view, offset);
        string Version(int offset) => Marshal.PtrToStringAnsi(view + offset, 24)!.TrimEnd('\0');
        return new(Number(48), BitConverter.Int64BitsToDouble(Marshal.ReadInt64(view, 40)),
                   Number(52), Number(56), Number(60), Number(64), Number(68),
                   Version(72), Version(96), Version(120));
    }

    public void Start(HistoryWindow window, bool test)
    {
        var dispatcher = window.DispatcherQueue;
        new Thread(() => {
            try {
                WaitHandle[] events = [parent, wake];
                while (!closed && view != 0 && WaitHandle.WaitAny(events) == 1) {
                    if (closed || !gate.WaitOne(1500)) break;
                    Snapshot data;
                    bool activate;
                    try {
                        if (Marshal.ReadInt32(view) != 0x464d0003 || Marshal.ReadInt32(view, 8) == 2) break;
                        owner = Marshal.ReadInt32(view, 4);
                        activate = Marshal.ReadInt32(view, 8) == 1;
                        Marshal.WriteInt32(view, 8, 0);
                        int count = Marshal.ReadInt32(view, 28);
                        if (count < 0 || count > MaxCount) break;
                        var points = new Reading[count];
                        for (int i = 0; i < count; i++) {
                            int offset = Header + i * Stride;
                            points[i] = new(Marshal.ReadInt64(view, offset), Marshal.ReadInt32(view, offset + 8),
                                            Marshal.ReadInt32(view, offset + 12) != 0);
                        }
                        data = new(Marshal.ReadInt32(view, 16), Marshal.ReadInt32(view, 20),
                                   Marshal.ReadInt32(view, 24), BitConverter.Int64BitsToDouble(Marshal.ReadInt64(view, 32)),
                                   points, ReadInfo());
                    } finally { gate.ReleaseMutex(); }
                    dispatcher.TryEnqueue(() => {
                        if (closed) return;
                        window.SetData(data);
                        if (test) {
                            if (data.Model != 256 || data.Level != 93 || data.Points.Length != 3 ||
                                data.Info != new DeviceInfo(4236, 0, 1600, 4000, 0, 10, -35, "8.0.3", "8.0.2", "8.0.1"))
                                throw new InvalidOperationException("History transfer");
                            window.Close();
                        } else if (activate) window.BringForward();
                    });
                }
            } catch (AbandonedMutexException) { /* monitor exited */ }
            if (!closed) dispatcher.TryEnqueue(window.Close);
        }) { IsBackground = true }.Start();
    }

    private void Notify() {
        if (owner != 0) PostMessageW(owner, 0x8000 + 72, Environment.ProcessId, 0);
    }

    public void RequestClear(int model) {
        if (closed || view == 0) return;
        Marshal.WriteInt32(view, 12, model);
        Notify();
    }

    public void Stop() {
        closed = true;
        if (view != 0 && owner != 0) {
            Marshal.WriteInt32(view, 8, 2);
            Notify();
        }
        wake.Set();
        // The process exits here. The reader may still be finishing a snapshot,
        // so leave the inherited view mapped until its last thread has exited.
    }
}
