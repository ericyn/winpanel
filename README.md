# WinPanel

**A native Windows 11 companion for Finalmouse.** Check your mouse battery from the taskbar, see how long a charge might last, and change DPI without opening a browser.

[Download WinPanel 1.2.5 for Windows x64](https://github.com/ericyn/winpanel/releases/download/v1.2.5/WinPanel-Setup-1.2.5.exe) · [Portable ZIP](https://github.com/ericyn/winpanel/releases/download/v1.2.5/WinPanel-1.2.5-portable.zip) · [Release notes](https://github.com/ericyn/winpanel/releases/tag/v1.2.5) · [SHA-256 checksums](https://github.com/ericyn/winpanel/releases/download/v1.2.5/SHA256SUMS.txt)

## What's new in 1.2.5

- **Taskbar recovery.** When Windows Explorer restarts, WinPanel removes duplicate battery meters. If the right-click menu is open, WinPanel waits for you to close it before rebuilding the meter.
- **Last known battery.** Hover over a dim percentage to see whether the mouse is sleeping or the receiver stopped responding. WinPanel shows the age of the last reading when available. Cached levels stay out of the history graph and time-left estimate.
- **Charging and alerts.** A confirmed charging report resets the low-battery warning for the next discharge, even if the receiver has not sent a percentage yet. Missing reports never reset the warning or add a history entry.

<details>
<summary>Earlier updates in 1.2.0–1.2.4</summary>

## What's new in 1.2.4

Battery history stays at the top and centered horizontally when you resize, maximize or restore the window.

## What's new in 1.2.3

The battery history footer now shows the Windows logo, FCC, CE and crossed-out bin below the links for both UltralightX and Starlight X. The hardware symbols illustrate the mouse label.

## What's new in 1.2.2

Click the taskbar percentage and scroll to the bottom of **Battery history** to see the installed WinPanel version beside the project name. The version stays visible when **Device information** is collapsed.

## What's new in 1.2.1

The Windows logo and mouse symbols now sit beneath the footer links in battery history. They stay visible when **Device information** is collapsed.

## What's new in 1.2.0

- **Starlight X controls.** Change DPI on the active profile. WinPanel checks the profile and current DPI before sending a change, then reads the result back.
- **Starlight X details.** Hover for signal strength, DPI and polling rate. Expand **Device information** for sensor settings and firmware versions. The hardware symbols illustrate the label on the SLXM mouse.
- **Sleep handling.** When the SLX receiver repeats a cached reading, WinPanel dims the last battery level, hides stale signal strength and skips recording a duplicate.
- **New name, same data.** WinPanel uses your existing history and preferences. You can keep your readings without importing or converting files.

</details>

## Install

Use Windows 11 x64 and one supported Finalmouse 2.4 GHz USB receiver. Plug in the receiver and wake the mouse. Cable-only connections are unsupported.

**Upgrading from a version before 1.2.0?** Exit the old copy from its taskbar menu. If you installed it with Setup, remove it in **Settings → Apps → Installed apps** before installing WinPanel. This clears the previous shortcut and executable while keeping your readings and preferences. Choose the same **Start with Windows** option during setup.

| Download | How to use it |
| --- | --- |
| Installer | Run `WinPanel-Setup-1.2.5.exe`. Setup adds a Start menu shortcut and an entry in Installed apps. |
| Portable ZIP | Extract the entire ZIP into a new folder and run `WinPanel.exe`. Keep the `History` folder beside it. Disable startup in the old portable copy before moving. |

Both downloads include .NET 10 and the Windows App Runtime for offline use. The builds are unsigned. Compare the SHA-256 checksum of your download with the value in the release. Run only one copy at a time.

## Using the taskbar

WinPanel uses C++ and Win32 for the taskbar meter, native context menu and acrylic hover panel. Click the percentage to open a separate **WinUI 3** history window with Mica, an integrated title bar and native controls that follow your Windows theme. Closing it releases the viewer and leaves the taskbar meter running.

| Action | Result |
| --- | --- |
| Hover | Check charge, the last 24 hours, estimated time left, wireless signal, DPI and polling rate. |
| Left-click | Open **Battery history** and choose 24 hours, 7 days or 30 days. |
| Right-click | Change mouse settings, low-battery alerts, check interval, recording or startup. **Refresh now** gets a fresh reading. |
| Drag | Move the meter along the taskbar. |

A lightning bolt means charging, a check mark means fully charged, and a dim percentage shows the last known level. Hover over a dim reading to see why it is stale and how long ago WinPanel measured it. A sleeping receiver can also supply a cached level with no known timestamp. A question mark means no reading is available. Wake the mouse and choose **Refresh now**. If Explorer cannot host the meter, use the notification-area icon.

## Supported mice

| Feature | UltralightX | Starlight X |
| --- | --- | --- |
| Receiver IDs | `361D:0100` | `361D:0300`, `361D:0301` |
| Battery, history, estimates and signal | Yes | Yes |
| DPI presets | 400, 800, 1200, 1600, 2400, 3200, 6400 | Same presets on the active profile |
| Polling rate | 500, 1000, 2000, 4000 or 8000 Hz | PerfectPolling, reported rate only |
| Motion Sync | On or off | Reported state only |

Automatic checks are read-only. Only a menu selection sends a setting to the mouse. WinPanel checks the receiver and current value before sending a change once, then reads it back. **Open XPanel** opens [Finalmouse’s configurator](https://xpanel.finalmouse.com/) for additional settings.

By default, WinPanel checks the battery once a minute and warns at 20%. **Check battery every** ranges from 30 seconds to one hour and leaves the mouse polling rate unchanged.

## Battery history

- **Battery level** shows the latest receiver reading. **Last recorded** shows the latest saved sample in the selected range. WinPanel typically saves every 30 minutes and when charging changes.
- **Time left** needs four readings spanning at least two hours and a drop of at least three percentage points. Estimates pause while charging or when recording is off.
- **Change** compares the first and last samples. A drop from 93% to 82% is −11 percentage points. Dashed lines indicate increases. Gaps represent missing data.
- **Device information** shows voltage, discharge rate, time since charging, DPI, polling rate, signal, lift-off distance, Motion Sync, connection and mouse and receiver firmware when available.

WinPanel keeps up to 30 days of history locally. Turn off **Record battery history** to pause recording without losing readings. **Clear history** asks for confirmation and removes all saved readings for the selected mouse across every date range. See [Privacy](PRIVACY.md) for storage locations.

## Memory and download size

With an UltralightX connected on Windows 11 x64, a local test build of the 1.2.5 changes averaged **1.55 MiB** of private working set for the taskbar process. The highest of 137 samples over 76 seconds was **1.65 MiB**. A separate reading with the right-click menu open was **2.04 MiB**.

These measurements exclude the separate WinUI 3 history process, which exits when you close the window. Memory use varies by PC and workload.

See the [release assets](https://github.com/ericyn/winpanel/releases/tag/v1.2.5) for the exact installer and portable ZIP sizes.

## Build and test

Use Windows x64 with the .NET 10 SDK. The first build restores WinUI 3 from NuGet. Run `build.bat 1.2.5` with MinGW-w64 on PATH or `build-msvc.bat 1.2.5` with the Visual C++ desktop tools installed. Both produce `WinPanel.exe` and its companion `History` directory.

In an MSYS2 MinGW64 or UCRT64 shell, run

```sh
make -j4 VERSION=1.2.5
make test
make test-ui VERSION=1.2.5
```

The tests use simulated HID replies, hidden windows and synthetic samples. See [Contributing](CONTRIBUTING.md) for the source layout, packaging and memory checks.

---

<p align="center">
  <sub>WinPanel is an independent project with no affiliation to Finalmouse.</sub><br>
  <sub>Based on <a href="https://github.com/ericyn/winpanel/tree/2c90c5c0b35dce82df7c3b0258453d1f63767e13">BatteryHub</a> by krisgfx9 and contributors · © 2026 BatteryHub contributors</sub><br>
  <sub><a href="LICENSE">GPLv3 license</a> · <a href="installer/THIRD_PARTY_NOTICES.txt">Notices</a> · <a href="PRIVACY.md">Privacy</a> · <a href="src/drivers/finalmouse.cpp">Finalmouse protocol sources</a></sub>
</p>
