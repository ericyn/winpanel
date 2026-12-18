# Battery Monitor

A native Windows 11 battery monitor for your Finalmouse. The taskbar icon shows the battery percentage, a lightning bolt while charging, and a check mark at full charge.

## Native Windows UI

- **Taskbar** — The meter uses C++ and Win32 with a standard Windows right-click menu. Hover to see a 24-hour chart with acrylic blur where supported. If you turn off transparency in Windows, the panel uses a solid background.
- **Battery history** — Click the meter to open a WinUI 3 window with a Mica backdrop and an integrated title bar. The buttons and time range drop-down are native WinUI controls that follow your Windows light or dark theme.

## Memory usage and installer size

The [v1.0.4 Windows x64 installer](https://github.com/ericyn/battery-monitor/releases/download/v1.0.4/BatteryMonitor-Setup-1.0.4.exe) is **21.63 MB** (21,631,099 bytes), including .NET and WinUI for offline installation.

On a Windows 11 PC with a Finalmouse UltralightX connected via its 2.4 GHz receiver, Task Manager showed **1.5 MB** for the taskbar monitor after a battery check. We measured its private working set twice per second during two background tests lasting 75 and 62 seconds. The highest reading was **2.1 MB**.

Opening **Battery history** started a separate WinUI process that used **39.5 MB** in Task Manager. That process exits when you close the window. Memory use can vary by PC and workload.

## Getting started

Open [the latest release](https://github.com/ericyn/battery-monitor/releases/latest) on a Windows 11 x64 PC. Connect the 2.4 GHz receiver and wake the mouse. If BatteryHub is running, exit it from the taskbar first.

- **Recommended** — Download and run `BatteryMonitor-Setup-<version>.exe`. Setup adds a Start menu shortcut and an entry in Windows **Installed apps**. It offers to start the monitor at sign-in.
- **Portable** — Download `BatteryMonitor-<version>-portable.zip`, extract the entire archive and run `BatteryMonitor.exe`. Keep the `History` folder beside the executable.

Battery Monitor has its own installer ID and startup entry. It shares the history file and some preferences with BatteryHub. Only one monitor can run at a time, so enable startup in one app only. Right-click the percentage and select **Start with Windows** to start this copy at sign-in. Uninstalling Battery Monitor leaves your readings and preferences in place.

Both downloads include .NET 10 and the Windows App Runtime for offline use. To update the bundled runtimes, install a newer release or extract a new portable copy.

The automated builds are unsigned. The release includes `SHA256SUMS.txt` so you can check the downloaded files. GitHub's **Source code** archives are for building the project yourself.

## Using the taskbar icon

| Action | Result |
| --- | --- |
| Hover | See the battery level, charging state, 24-hour chart and estimated time left when available. |
| Left-click | Open **Battery history**. Choose the last 24 hours, 7 days or 30 days. |
| Right-click | Change history recording, the low battery alert, polling interval or startup. Refresh now or exit. |
| Drag | Move the strip along the taskbar. |

The default check interval is one minute. The default low-battery warning is 20%. A dim percentage indicates a last-known reading. A question mark means no reading is available. If the strip cannot attach to Explorer, use the notification-area icon to reach the menu.

## History and estimates

The monitor records a sample every 30 minutes, or sooner when charging changes. It keeps up to 30 days. History uses the same local file as BatteryHub so existing mouse readings carry over. **Clear history** asks for confirmation and clears the selected mouse only. Pausing recording keeps previous readings.

A forecast needs at least four readings, two hours of discharge and a drop of three percentage points. The graph leaves gaps when readings are too far apart. The estimate is approximate and pauses while charging.

## Supported receivers

| Model | USB vendor and product IDs |
| --- | --- |
| Finalmouse UltralightX | `361D:0100` |
| Finalmouse Starlight X | `361D:0300`, `361D:0301` |

The driver reads battery status through the dongle. Cable-only readings are unsupported. If the level stays unknown, wake the mouse, reconnect the receiver and choose **Refresh now**.

## Build and test

Use Windows x64 with the .NET 10 SDK. The first build restores WinUI 3 from NuGet. Run `build.bat` with MinGW-w64 on PATH or `build-msvc.bat` with the Visual C++ desktop tools installed. Both produce the executable and its companion `History` directory.

In an MSYS2 MinGW64 or UCRT64 shell, run the following commands.

```sh
make -j4
make test
make test-ui
```

The tests use simulated HID replies, hidden windows and synthetic samples. See [Contributing](CONTRIBUTING.md) for the source layout and memory checks.

## Credits and license

This Windows fork is based on [BatteryHub](https://github.com/krisgfx9/Wireless-Device-Battery-Monitor). Copyright (C) 2026 BatteryHub contributors. The Finalmouse driver documents its protocol sources in [finalmouse.cpp](src/drivers/finalmouse.cpp). See the [GPLv3 license](LICENSE), [notices](installer/THIRD_PARTY_NOTICES.txt) and [privacy notes](PRIVACY.md).
