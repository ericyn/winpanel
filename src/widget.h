#pragma once
// A small transparent strip on the taskbar, just left of the notification area, showing
// a mouse glyph and percentage. It uses a layered child of Shell_TrayWnd with a
// copy on each secondary-monitor taskbar (Shell_SecondaryTrayWnd) next to its clock.
#include <windows.h>
#include <string>
#include <vector>

struct WidgetItem {
    int  percent  = -1;     // -1 = unknown
    int signalBars = 0;     // 1..4 on a live receiver, 0 when unavailable
    bool charging = false;
    bool full     = false;  // on power and fully charged: a green check mark instead of the bolt
    bool dim      = false;  // asleep / stale value
    bool low      = false;
    std::vector<std::wstring> hiddenOn;  // ids of monitors whose taskbar leaves this device out
    // Shown in the card that opens when the mouse rests on this device in the strip.
    std::wstring name;               // display name (custom name when renamed)
    std::wstring status;             // "49%, charging", "asleep" ...
    std::vector<std::wstring> info;  // extra lines: estimated time to empty, connection
    // Recorded levels of the last 24 hours for the card's small chart: {seconds ago (<= 0), percent}.
    std::vector<std::pair<long long, int>> trend;
    double hoursLeft = -1;      // estimated time to empty (the chart's dashed forecast), -1 = none
    std::wstring hoursLeftText; // the same, formatted ("~3 d 4 h")
};

namespace widget {
// Creates the widget on the primary taskbar. Clicks are reported by posting `clickMsg` to `notifyWnd`. A left
// click passes the one-based index as wParam. A right click passes zero.
bool Create(HINSTANCE inst, HWND notifyWnd, UINT clickMsg, UINT hoverMsg, bool lightTheme);
void Destroy();
bool Alive();
bool Hovering();
void PreviewCard();
// `summary`: every device's level as text, the strip's window name (read by screen readers).
void SetItems(const std::vector<WidgetItem>& items, const std::wstring& summary);
void SetLightTheme(bool light);
void RefreshAccent();
bool Reposition();
}  // namespace widget
