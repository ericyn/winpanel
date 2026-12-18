# Battery Monitor privacy

Battery Monitor reads the Finalmouse receiver locally. It has no account, telemetry, advertising, cloud sync or automatic update checks.

The monitor stores time, battery percentage, charging state and a receiver model key in `%LOCALAPPDATA%\WirelessBattery\battery_history.tsv`. BatteryHub uses this same file. Clearing mouse history affects both apps. The viewer receives only the current mouse’s records through private shared memory. Closing the window releases that memory.

Right-click the taskbar percentage to pause recording. Open **Battery history** and choose **Clear history** to remove the saved readings for that mouse.

Preferences live under `HKEY_CURRENT_USER\Software\WirelessBattery`. Enabling **Start with Windows** sets the current user’s `Battery Monitor` startup entry to this executable. During an upgrade, setup removes the old `WirelessBattery` entry only if it points to this installation. Windows manages startup for packaged installations.
