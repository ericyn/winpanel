# Working on Battery Monitor

This fork targets Windows 11 x64 and one Finalmouse receiver. Keep device I/O on the worker thread and disk writes in the monitor. The taskbar process must remain usable with the history viewer closed.

| Code | Responsibility |
| --- | --- |
| [finalmouse_monitor.cpp](src/windows/finalmouse_monitor.cpp) | Polling, device changes, alerts, native menus and startup |
| [finalmouse.cpp](src/drivers/finalmouse.cpp) and [hid.cpp](src/hid.cpp) | Receiver protocol and Windows HID transport |
| [widget.cpp](src/widget.cpp) | Taskbar placement, percentage, charging indicator and hover chart |
| [battery_history.cpp](src/battery_history.cpp) and [runtime_estimate.h](src/runtime_estimate.h) | Local history and discharge estimates |
| [mouse_history.h](src/windows/mouse_history.h) and [Feed.cs](src/windows/History/Feed.cs) | Shared snapshot layout and viewer lifecycle |
| [HistoryWindow.xaml](src/windows/History/HistoryWindow.xaml) | WinUI 3 history window |

## Before submitting a change

Run `make test` for the simulated receiver, recording, estimates, warning and layout checks. Run `make test-ui` from a Windows desktop session to exercise the hidden taskbar surface, WinUI themes, chart paths, history controls and repeated viewer startup and shutdown. Tests must leave the real history file and startup entry alone.

For hardware testing, record the receiver ID and Windows version. Check sleep, reconnection, USB charging and refresh. Confirm closing history ends `BatteryMonitor.History.exe` while the taskbar icon continues to update.

## Measuring idle memory

The goal is under 3 MB of private resident memory for the monitor with history closed. Compare the same receiver, display setup and polling interval. In Task Manager, check the monitor after startup, across several polls, then after opening and closing history. Report the peak and settled values separately. The tests print isolated component figures. They cannot establish a limit for the live Explorer session.

Microsoft documents [private working set and commit](https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-process_memory_counters_ex2), [notification area icons](https://learn.microsoft.com/en-us/windows/win32/shell/notification-area), [UI Automation caching](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-cachingforclients) and [WinUI 3](https://learn.microsoft.com/en-us/windows/apps/winui/winui3/).

## Windows releases

Use a clean checkout, the latest serviced .NET 10 SDK, MinGW-w64 and Inno Setup 6 or 7. For example, from PowerShell with the compiler on PATH, run

```powershell
.\build.bat 1.1.0
.\installer\build-installer.ps1 -Version 1.1.0
.\tests\check-release.ps1 -Version 1.1.0
```

The package script stages both downloads together. Its optional `-SignCommand` accepts a local Authenticode signing command with a literal `$f` file placeholder. Signing keys stay off the build runner.

Publish into a clean `History` folder. The viewer references the WinUI component and uses generated C#/WinRT bindings so the .NET linker can remove unused code. Linker warnings fail the build. The release test checks the 24 MB installer budget and verifies that the extracted viewer loads its own .NET and Windows App SDK libraries. Keep the bundled runtimes up to date when publishing new versions.

Pushes to main and pull requests build test artifacts and run Setup on a disposable Windows runner. Pushing a version tag such as `v1.1.0` publishes both downloads and their SHA-256 checksums to GitHub Releases after the checks pass.
