# Battery Monitor

See your Finalmouse battery percentage on the Windows 11 taskbar. Hover for a quick check, click for battery history or right-click to change settings. The meter shows a lightning bolt while charging and a check mark at full charge.

**[Download the Windows x64 installer](https://github.com/ericyn/battery-monitor/releases/download/v1.1.0/BatteryMonitor-Setup-1.1.0.exe)** · [Portable ZIP](https://github.com/ericyn/battery-monitor/releases/download/v1.1.0/BatteryMonitor-1.1.0-portable.zip) · [Release notes and checksums](https://github.com/ericyn/battery-monitor/releases/tag/v1.1.0)

## What's new in 1.1.0

- **UltralightX at a glance.** The hover panel adds a four-bar wireless signal indicator, a signal rating, DPI and mouse polling rate.
- **Quick mouse settings.** Change DPI, polling rate and Motion Sync from the native taskbar menu. **Open XPanel** takes you to [Finalmouse’s configurator](https://xpanel.finalmouse.com/) in your default browser.
- **Redesigned battery history.** Four Windows Settings-style cards show live battery level, estimated time left, change and reading count. The mouse name, last saved percentage and timestamp sit above the cards. The cards rearrange into two rows in narrower windows.
- **Device information.** Expand the grid below the chart to see battery and receiver details. You can select and copy individual values. The footer links to project credits, licensing, privacy and protocol sources.

## Getting started

Use Windows 11 x64 and a supported Finalmouse 2.4 GHz USB receiver. Plug in the receiver and wake the mouse. If BatteryHub is running, exit it from the taskbar first.

| Download | How to use it |
| --- | --- |
| **Installer** | Run `BatteryMonitor-Setup-1.1.0.exe`. Setup adds a Start menu shortcut and an entry in **Installed apps**. You can choose to start the monitor at sign-in. |
| **Portable ZIP** | Extract the entire archive and run `BatteryMonitor.exe`. Keep the `History` folder beside it. |

Both downloads include .NET 10 and the Windows App Runtime for offline use. Builds are unsigned. You can verify both files against [SHA256SUMS.txt](https://github.com/ericyn/battery-monitor/releases/download/v1.1.0/SHA256SUMS.txt).

To update, exit the monitor and run the new installer or extract the portable ZIP into a new folder. Your saved readings and preferences carry over. Battery Monitor has its own installer ID and startup entry. It shares the history file and some preferences with BatteryHub. Enable **Start with Windows** in only one app.

## Native Windows UI

The taskbar meter uses C++ and Win32. Its hover panel uses acrylic blur when Windows transparency is available. **Battery history** opens on demand in a separate WinUI 3 window with a Mica backdrop, integrated title bar and native controls that follow your Windows light or dark theme.

| Action | Result |
| --- | --- |
| Hover | See the level and charging state, a 24-hour chart and an estimate when available. Both mice show signal strength, DPI and polling rate in the current source build. |
| Left-click | Open **Battery history** and select the last 24 hours, 7 days or 30 days. |
| Right-click | Adjust alerts, battery checks, history recording, startup or supported mouse settings. Choose **Refresh now** for a fresh reading. |
| Drag | Move the meter along the taskbar. |

The default battery check interval is one minute and the low-battery alert starts at 20%. A dim percentage is the last known reading. A question mark means no reading is available. If the meter cannot attach to Explorer, use the notification-area icon to open the menu.

### Mouse controls

Right-click the battery meter to change DPI on either mouse. Starlight X changes apply to the active profile. Battery Monitor checks the profile again before sending a change and when confirming it. Starlight X uses [PerfectPolling](https://finalmouse.com/pages/innovations). Its reported rate and Motion Sync state appear in **Device information**.

| Menu item | Options |
| --- | --- |
| **DPI** | 400, 800, 1200, 1600, 2400, 3200 or 6400 |
| **Polling rate** (UltralightX) | 500, 1000, 2000, 4000 or 8000 Hz |
| **Motion Sync** (UltralightX) | On or off |
| **Check battery every** | 30 seconds to 1 hour. This changes how often the app checks battery status and leaves the mouse polling rate alone. |

Automatic checks are read-only. When you choose a new mouse setting, Battery Monitor checks that the same receiver is connected and that the current value still matches the menu. It sends the change once and reads the setting back. If a control is unavailable or a change cannot be confirmed, wake the mouse and select **Refresh now**.

## Battery history and estimates

**Battery level** shows the live reading. **Last recorded** shows the most recent saved sample in the selected period. These can differ because the monitor normally saves a reading every 30 minutes and whenever charging changes.

**Change** compares the first and last saved levels in the selected period. A drop from 93% to 82% is −11 percentage points (pp). The card also shows the lowest and highest levels. **Readings** counts the samples in that period. Dashed lines on the chart show increases and gaps indicate missing data.

**Time left** uses recent discharge and needs at least four readings over two hours with a drop of at least three percentage points. Estimates pause while charging or when recording is off.

Expand **Device information** for these readings when available.

- **Battery** includes voltage, estimated discharge in percentage points per hour and time since the last charge. Time since charging requires two consecutive samples, one charging and the next on battery power, no more than an hour apart.
- **Mouse and receiver** details include DPI, polling rate, wireless signal in dBm, lift-off distance, Motion Sync, connection type and separate firmware versions for the mouse, dongle radio and dongle USB interface.

The monitor keeps up to 30 days of local history. Turn off **Record battery history** to pause recording and keep existing readings. **Clear history** beside the period selector asks for confirmation and deletes **all saved readings for that mouse**, including readings outside the selected period. Uninstalling leaves readings and preferences in place. See [Privacy](PRIVACY.md).

## Supported receivers

| Mouse | USB vendor and product IDs | Features |
| --- | --- | --- |
| Finalmouse UltralightX | `361D:0100` | Battery, history, signal, device details and quick mouse settings |
| Finalmouse Starlight X | `361D:0300`, `361D:0301` | Battery, history, estimates, signal, device details and DPI presets |

Starlight X signal, extended device details and DPI presets are available in source builds after v1.1.0. The v1.1.0 downloads show battery details only for this model.

The app monitors one receiver. Cable-only readings are unsupported. If the level stays unknown, wake the mouse, reconnect the receiver and choose **Refresh now**.

## Memory usage and installer size

The [v1.1.0 offline installer](https://github.com/ericyn/battery-monitor/releases/download/v1.1.0/BatteryMonitor-Setup-1.1.0.exe) is **21.65 MB** (21,649,726 bytes). The portable ZIP is **32.65 MB**. The taskbar monitor runs separately from the WinUI history window, which exits when you close it.

On a Windows 11 x64 PC with an UltralightX connected, the locally built v1.1.0 taskbar process averaged **2.18 MiB** of private working set and peaked at **2.36 MiB**. The open WinUI viewer averaged **45.17 MiB** separately. These figures come from 147 samples taken over 75 seconds with history open. Memory use varies by PC and workload.

## Build and test

Use Windows x64 with the .NET 10 SDK. The first build restores WinUI 3 from NuGet. Run `build.bat` with MinGW-w64 on PATH or `build-msvc.bat` with the Visual C++ desktop tools installed. Both produce the executable and its companion `History` directory.

In an MSYS2 MinGW64 or UCRT64 shell, run the following commands.

```sh
make -j4
make test
make test-ui
```

The tests use simulated HID replies, hidden windows and synthetic samples. See [Contributing](CONTRIBUTING.md) for the source layout and memory checks.

---

<p align="center">
  <sub>Battery Monitor is an independent project with no affiliation to Finalmouse.</sub><br>
  <sub>Based on <a href="https://github.com/krisgfx9/Wireless-Device-Battery-Monitor">BatteryHub</a> · © 2026 BatteryHub contributors</sub><br>
  <sub><a href="LICENSE">GPLv3 license</a> · <a href="installer/THIRD_PARTY_NOTICES.txt">Notices</a> · <a href="PRIVACY.md">Privacy</a> · <a href="src/drivers/finalmouse.cpp">Finalmouse protocol sources</a></sub>
</p>
