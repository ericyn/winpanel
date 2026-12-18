# Battery Monitor privacy

Battery Monitor reads the Finalmouse receiver locally. It has no account, telemetry, advertising, cloud sync or automatic update checks.

The monitor stores time, battery percentage, charging state and a receiver model key in `%LOCALAPPDATA%\WirelessBattery\battery_history.tsv`. BatteryHub uses this same file. Clearing mouse history affects both apps. The viewer receives the current mouse’s records and device details through private shared memory. Closing the window releases that memory. The history file excludes voltage, radio signal, mouse settings and firmware versions.

Only explicit menu selections send settings to a mouse. Both models support DPI changes. Polling rate and Motion Sync changes are limited to UltralightX. The active Starlight X profile number stays in memory to verify DPI changes. **Open XPanel** opens Finalmouse’s website in your default browser. The credits, license, notices, privacy and protocol links in **Battery history** open GitHub. Battery Monitor adds no device data to these URLs.

Right-click the taskbar percentage to pause recording. Open **Battery history** and choose **Clear history** to remove the saved readings for that mouse.

Preferences live under `HKEY_CURRENT_USER\Software\WirelessBattery`. Enabling **Start with Windows** sets the current user’s `Battery Monitor` startup entry to this executable. During an upgrade, setup removes the old `WirelessBattery` entry only if it points to this installation.
