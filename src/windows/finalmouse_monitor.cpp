// The personal build has one HID driver and one taskbar item. WinUI runs only
// in the history viewer. No audio, Bluetooth discovery or update service.
#include "../drivers/drivers.h"
#include "../alert_rules.h"
#include "../last_reading.h"
#include "../widget.h"
#include "../memory_trim.h"
#include "mouse_history.h"
#include <dbt.h>
#include <shellapi.h>
#include <atomic>
#include <memory>
#include <string_view>

namespace {
using std::wstring;
constexpr wchar_t kClass[] = L"WinPanelWnd", kTitle[] = L"WinPanel";
constexpr wchar_t kSettings[] = L"Software\\WirelessBattery";
constexpr wchar_t kRun[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr UINT kResult = WM_APP + 1, kClick = WM_APP + 2, kHover = WM_APP + 3, kTray = WM_APP + 4;
enum Timer { Layout = 1, Refresh, AlertTimeout };
enum Command { History = 1, Record, Startup, Poll, Exit, XPanel, MotionSync,
               Warn = 100, Interval = 200, Dpi = 300, Rate = 400 };
constexpr int levels[] = {-1, 5, 10, 15, 20, 25, 30, 35, 40};
constexpr DWORD intervals[] = {30, 60, 120, 300, 600, 900, 1800, 3600};
HWND window{};
HANDLE quit{}, refresh{}, worker{};
HDEVNOTIFY notification{};
UINT taskbarCreated{};
std::atomic<bool> rescan{true};
std::atomic<DWORD> seconds{60};
bool record = true, warned = false, tray = false, alert = false;
bool previewOnLaunch = false;
int threshold = 20;
ULONGLONG lastPoll = 0, lastDraw = 0;
LastReading lastReading;
bool rebuildPending = false, menuOpen = false;
DeviceStatus mouse;
// One change at a time. Only the polling thread touches the receiver.
std::atomic<finalmouse::Change*> pending{};
bool changing = false;

DWORD Setting(const wchar_t* name, DWORD fallback, const wchar_t* path = kSettings) {
    DWORD value, size = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER, path, name, RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS
         ? value : fallback;
}
void Save(const wchar_t* name, DWORD value) {
    RegSetKeyValueW(HKEY_CURRENT_USER, kSettings, name, REG_DWORD, &value, sizeof(value));
}
bool Light() {
    return Setting(L"SystemUsesLightTheme", 0, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize") != 0;
}

wstring StartupCommand() {
    wchar_t path[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    return n && n < MAX_PATH - 2 ? L"\"" + wstring(path) + L"\"" : L"";
}
bool StartsWithWindows(const wchar_t* name = kTitle) {
    wchar_t value[MAX_PATH]{};
    DWORD size = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER, kRun, name, RRF_RT_REG_SZ, nullptr, value, &size)
           == ERROR_SUCCESS && *value && !_wcsicmp(value, StartupCommand().c_str());
}
// Older portable copies used the upstream value name. Never move another app's entry.
void MigrateStartup() {
    constexpr auto oldName = L"WirelessBattery";
    if (!StartsWithWindows(oldName)) return;
    auto cmd = StartupCommand();
    DWORD size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kRun, kTitle, RRF_RT_ANY, nullptr, nullptr, &size) == ERROR_FILE_NOT_FOUND &&
        RegSetKeyValueW(HKEY_CURRENT_USER, kRun, kTitle, REG_SZ, cmd.c_str(),
                        static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t))) != ERROR_SUCCESS) return;
    if (StartsWithWindows()) RegDeleteKeyValueW(HKEY_CURRENT_USER, kRun, oldName);
}
void ToggleStartup() {
    auto cmd = StartupCommand();
    LSTATUS result = StartsWithWindows() ? RegDeleteKeyValueW(HKEY_CURRENT_USER, kRun, kTitle) :
        cmd.empty() ? ERROR_FILENAME_EXCED_RANGE : RegSetKeyValueW(HKEY_CURRENT_USER, kRun, kTitle,
            REG_SZ, cmd.c_str(), static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
    if (result != ERROR_SUCCESS)
        MessageBoxW(window, L"Windows could not save the startup setting.", kTitle, MB_ICONWARNING);
}

// Wait between polls. Retain descriptors, never an open handle to the mouse.
// HID arrivals/removals and resume invalidate the cache. A missed read also
// forces discovery on the next attempt if a notification was missed.
DWORD WINAPI PollThread(void*) {
    HANDLE events[] = {quit, refresh};
    PollContext ctx;
    bool retry = true;
    for (;;) {
        if (rescan.exchange(false)) ctx.colls = EnumHidForVendor(0x361d);
        ctx.claimed.clear();
        ctx.out.clear();
        std::unique_ptr<finalmouse::Change> change(pending.exchange(nullptr));
        const bool verified = PollFinalmouse(ctx, change.get());
        auto reading = std::make_unique<DeviceStatus>();
        if (ctx.out.empty()) {
            reading->connected = false;
            rescan = true;
        } else *reading = std::move(ctx.out.front());
        DWORD delay = seconds.load() * 1000;
        if (retry && reading->percent < 0) delay = 3500;
        const WPARAM result = !change ? 0 : verified ? 1 : 2;
        if (PostMessageW(window, kResult, result, reinterpret_cast<LPARAM>(reading.get()))) reading.release();
        DWORD event = WaitForMultipleObjects(2, events, FALSE, delay);
        if (event == WAIT_OBJECT_0 || event == WAIT_FAILED) break;
        retry = event == WAIT_OBJECT_0 + 1;
    }
    return 0;
}

wstring Status() {
    if (mouse.asleep) return L"Sleeping";
    if (!mouse.connected) return lastReading.level < 0 ? L"Waiting for receiver" : L"No recent response";
    if (mouse.charging) return mouse.percent >= 100 ? L"Fully charged" : L"Charging";
    return L"";
}

wstring Summary() {
    wstring text = mouse.name;
    const auto now = GetTickCount64();
    const int level = lastReading.DisplayLevel(mouse, now);
    if (level >= 0) text += L"  " + std::to_wstring(level) + L"%";
    if (auto status = Status(); !status.empty()) text += L"  " + status;
    if (!mouse.HasLiveLevel() && level >= 0) text += L"  " + lastReading.Age(now);
    return text;
}

// A notification-area fallback keeps the menu reachable if Explorer cannot
// host the strip. Temporary low-battery notifications use the same icon.
void TrayIcon(bool show, bool warn = false) {
    if (!show && !tray) return;
    NOTIFYICONDATAW n{sizeof(n)};
    n.hWnd = window;
    n.uID = 1;
    if (!show) { Shell_NotifyIconW(NIM_DELETE, &n); tray = false; return; }
    n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    n.uCallbackMessage = kTray;
    n.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    lstrcpynW(n.szTip, Summary().c_str(), ARRAYSIZE(n.szTip));
    if (warn) {
        n.uFlags |= NIF_INFO;
        n.dwInfoFlags = NIIF_WARNING;
        lstrcpyW(n.szInfoTitle, L"Low mouse battery");
        lstrcpynW(n.szInfo, Summary().c_str(), ARRAYSIZE(n.szInfo));
    }
    bool add = !tray;
    tray = Shell_NotifyIconW(add ? NIM_ADD : NIM_MODIFY, &n);
    if (tray && add) { n.uVersion = NOTIFYICON_VERSION_4; Shell_NotifyIconW(NIM_SETVERSION, &n); }
}

void Draw(bool hover = false) {
    lastDraw = GetTickCount64();
    if (!widget::Alive()) { TrayIcon(true); return; }
    WidgetItem item;
    item.name = mouse.name;
    item.status = Status();
    item.percent = lastReading.DisplayLevel(mouse, lastDraw);
    item.dim = !mouse.HasLiveLevel();
    if (item.dim && item.percent >= 0) item.info.push_back(lastReading.Age(lastDraw));
    item.charging = !item.dim && mouse.charging;
    item.full = item.charging && mouse.percent == 100;
    item.low = !item.dim && !item.charging && mouse.percent <= threshold;
    if (mouse.connected) item.info.push_back(L"2.4 GHz receiver");
    if (hover && !item.dim) {
        item.signalBars = mouse.info.Bars();
        wstring settings;
        if (mouse.info.dpi) settings = std::to_wstring(mouse.info.dpi) + L" DPI";
        if (mouse.info.hz) {
            if (!settings.empty()) settings += L"  \u00b7  ";
            settings += std::to_wstring(mouse.info.hz) + L" Hz";
        }
        if (!settings.empty()) item.info.push_back(settings);
    }
    if (hover && record) {
        for (const auto& p : battery_history::Recent(mouse.key, 24))
            item.trend.emplace_back(p.secondsAgo, p.percent);
        if (!item.dim && !item.charging) {
            item.hoursLeft = battery_history::HoursRemaining(mouse.key);
            if (item.hoursLeft > 0) {
                item.hoursLeftText = battery_history::FormatHours(item.hoursLeft);
                item.info.push_back(L"Estimated time left  " + item.hoursLeftText);
            }
        }
    }
    widget::SetItems({item}, Summary());
    if (!alert) TrayIcon(false);
}

void LayoutStrip() {
    if (widget::Alive()) { widget::Reposition(); return; }
    widget::Destroy();
    if (widget::Create(GetModuleHandleW(nullptr), window, kClick, kHover, Light())) Draw();
    else if (!tray) TrayIcon(true);
}

void ShowHistory(bool activate) {
    if (activate && mouse_history::Open() && mouse_history::channel.box->command == 2)
        mouse_history::Close();
    if (!mouse_history::Publish(window, mouse, record, activate) && activate) {
        mouse_history::Close();
        MessageBoxW(window, L"Could not open battery history. Keep the History folder beside WinPanel.exe.",
                    kTitle, MB_ICONWARNING);
    }
}

void OnReading(DeviceStatus d) {
    const auto now = GetTickCount64();
    bool first = !lastPoll;
    lastPoll = now;
    if (d.key.empty()) { d.key = mouse.key; d.name = mouse.name; }
    if (d.key != mouse.key) { warned = false; lastReading = {}; }
    bool changed = first || mouse.key != d.key || mouse.percent != d.percent || mouse.charging != d.charging ||
                   mouse.connected != d.connected || mouse.asleep != d.asleep;
    mouse = std::move(d);
    lastReading.Observe(mouse, now);
    if (record && mouse.HasLiveLevel())
        battery_history::Observe(mouse.key, mouse.percent, mouse.charging);
    const bool preview = first && previewOnLaunch;
    if (changed || widget::Hovering()) Draw(preview || widget::Hovering());
    if (preview) widget::PreviewCard();
    if (alerts::ShouldNotify(mouse, threshold, warned)) {
        alert = true;
        TrayIcon(true, true);
        SetTimer(window, AlertTimeout, 60000, nullptr);
    }
    if (preview || mouse_history::Open()) ShowHistory(preview);
    if (first) memory_trim::Soon();
}

template<size_t N>
void Presets(HMENU menu, UINT base, const wchar_t* title, const int (&choices)[N],
             int current, const wchar_t* unit) {
    HMENU list = CreatePopupMenu();
    for (UINT i = 0; i < N; ++i) {
        auto label = std::to_wstring(choices[i]) + unit;
        AppendMenuW(list, MF_STRING, base + i, label.c_str());
        if (current == choices[i]) CheckMenuRadioItem(list, 0, i, i, MF_BYPOSITION);
    }
    wstring caption = title;
    if (current) caption += L"  \u00b7  " + std::to_wstring(current) + unit;
    AppendMenuW(menu, MF_POPUP | (changing || mouse.receiverPath.empty() || !current ? MF_GRAYED : 0),
                reinterpret_cast<UINT_PTR>(list), caption.c_str());
}

void Menu() {
    // Preserve the taskbar menu theme where the Windows 11 theme library
    // exposes these optional entry points. Fall back to the default menu.
    using SetMode = int (WINAPI*)(int);
    using Flush = void (WINAPI*)();
    static HMODULE theme = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    static auto setMode = theme ? reinterpret_cast<SetMode>(GetProcAddress(theme, MAKEINTRESOURCEA(135))) : nullptr;
    static auto flush = theme ? reinterpret_cast<Flush>(GetProcAddress(theme, MAKEINTRESOURCEA(136))) : nullptr;
    if (setMode && flush) { setMode(Light() ? 3 : 2); flush(); }
    HMENU menu = CreatePopupMenu(), low = CreatePopupMenu(), check = CreatePopupMenu();
    AppendMenuW(menu, MF_GRAYED, 0, Summary().c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, History, L"Battery &history...");
    SetMenuDefaultItem(menu, History, FALSE);
    // Capture exactly what the user saw, even if a poll completes inside TrackPopupMenuEx.
    const auto settings = mouse.info;
    const auto target = mouse.receiverPath;
    const auto profile = mouse.activeProfile;
    Presets(menu, Dpi, L"&DPI", finalmouse::dpiPresets, settings.dpi, L"");
    if (mouse.key == L"finalmouse:0100") {
        Presets(menu, Rate, L"Polling rate", finalmouse::rates, settings.hz, L" Hz");
        UINT flags = changing || target.empty() || settings.motionSync < 0 ? MF_GRAYED : MF_STRING;
        AppendMenuW(menu, flags | (settings.motionSync == 1 ? MF_CHECKED : 0), MotionSync, L"&Motion Sync");
    }
    AppendMenuW(menu, MF_STRING, XPanel, L"Open &XPanel");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, record ? MF_CHECKED : MF_STRING, Record, L"&Record battery history");
    for (UINT i = 0; i < std::size(levels); ++i) {
        auto label = levels[i] < 0 ? L"Off" : std::to_wstring(levels[i]) + L"%";
        AppendMenuW(low, levels[i] == threshold ? MF_CHECKED : MF_STRING, Warn + i, label.c_str());
    }
    for (UINT i = 0; i < std::size(intervals); ++i) {
        auto s = intervals[i];
        auto label = s == 30 ? L"30 seconds" : s == 60 ? L"1 minute" : s == 3600 ? L"1 hour" :
                     std::to_wstring(s / 60) + L" minutes";
        AppendMenuW(check, s == seconds.load() ? MF_CHECKED : MF_STRING, Interval + i, label.c_str());
    }
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(low), L"&Low battery alert");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(check), L"&Check battery every");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, Poll, L"Refresh &now");
    AppendMenuW(menu, StartsWithWindows() ? MF_CHECKED : MF_STRING, Startup, L"&Start with Windows");
    AppendMenuW(menu, MF_STRING, Exit, L"E&xit");
    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(window);
    TPMPARAMS params{sizeof(params)};
    HWND root = GetAncestor(WindowFromPoint(pt), GA_ROOT);
    wchar_t cls[48]{};
    if (root) GetClassNameW(root, cls, ARRAYSIZE(cls));
    bool taskbar = !wcscmp(cls, L"Shell_TrayWnd") || !wcscmp(cls, L"Shell_SecondaryTrayWnd");
    if (taskbar) GetWindowRect(root, &params.rcExclude);
    menuOpen = true;
    UINT cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY | TPM_VERTICAL,
                                pt.x, pt.y, window, taskbar ? &params : nullptr);
    menuOpen = false;
    DestroyMenu(menu);
    PostMessageW(window, WM_NULL, 0, 0);
    auto request = [&](finalmouse::Setting setting, int previous, int value) {
        if (changing || target.empty() || value == previous || previous < 0) return;
        changing = true;
        pending.store(new finalmouse::Change{target, setting, previous, value, profile});
        SetEvent(refresh);
    };
    if (cmd == History) ShowHistory(true);
    else if (cmd >= Dpi && cmd < Dpi + std::size(finalmouse::dpiPresets))
        request(finalmouse::Setting::Dpi, settings.dpi, finalmouse::dpiPresets[cmd - Dpi]);
    else if (cmd >= Rate && cmd < Rate + std::size(finalmouse::rates))
        request(finalmouse::Setting::Rate, settings.hz, finalmouse::rates[cmd - Rate]);
    else if (cmd == MotionSync) request(finalmouse::Setting::Sync, settings.motionSync, !settings.motionSync);
    else if (cmd == XPanel) {
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(window, L"open", L"https://xpanel.finalmouse.com/",
                                                    nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
            MessageBoxW(window, L"Could not open XPanel in the default browser.", kTitle, MB_ICONWARNING);
    }
    else if (cmd == Exit) PostMessageW(window, WM_CLOSE, 0, 0);
    else if (cmd == Record) {
        record = !record;
        Save(L"RecordBatteryHistory", record);
        Draw();
        if (mouse_history::Open()) ShowHistory(false);
        if (record) SetEvent(refresh);
    } else if (cmd == Startup) ToggleStartup();
    else if (cmd == Poll) { rescan = true; SetEvent(refresh); }
    else if (cmd >= Warn && cmd < Warn + std::size(levels)) {
        threshold = levels[cmd - Warn];
        Save(L"FinalmouseAlert", threshold);
        warned = false;
        Draw();
        SetEvent(refresh);
    } else if (cmd >= Interval && cmd < Interval + std::size(intervals)) {
        seconds = intervals[cmd - Interval];
        Save(L"PollIntervalSeconds", seconds);
        SetEvent(refresh);
    }
}

LRESULT CALLBACK Proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    // Explorer can broadcast synchronously inside the menu's nested message loop.
    // Coalesce restarts on the existing layout timer instead of reposting the broadcast.
    if (taskbarCreated && msg == taskbarCreated) {
        tray = false;
        rebuildPending = true;
        return 0;
    }
    switch (msg) {
        case kResult: {
            std::unique_ptr<DeviceStatus> reading(reinterpret_cast<DeviceStatus*>(lp));
            OnReading(std::move(*reading));
            if (wp) changing = false;
            if (wp == 2)
                MessageBoxW(window, L"Could not confirm the setting. Wake your mouse and refresh to check its current value.",
                            kTitle, MB_ICONWARNING);
            return 0;
        }
        case kClick: if (wp) ShowHistory(true); else Menu(); return 0;
        case kHover:
            Draw(true);
            if (GetTickCount64() - lastPoll > 30000) SetEvent(refresh);
            return 0;
        case kTray:
            if (LOWORD(lp) == WM_CONTEXTMENU) Menu();
            else if (LOWORD(lp) == NIN_SELECT || LOWORD(lp) == NIN_KEYSELECT) ShowHistory(true);
            return 0;
        case mouse_history::kNotify:
            if (!mouse_history::channel.peer || mouse_history::channel.pid != wp) return 0;
            if (!mouse_history::Notify(static_cast<DWORD>(wp)))
                MessageBoxW(window, L"Could not save history changes.", kTitle, MB_ICONWARNING);
            if (mouse_history::Open()) ShowHistory(false);
            else memory_trim::Soon();
            return 0;
        case WM_DEVICECHANGE:
            if (wp == DBT_DEVICEARRIVAL || wp == DBT_DEVICEREMOVECOMPLETE)
                SetTimer(h, Refresh, 1000, nullptr);
            return 0;
        case WM_POWERBROADCAST:
            if (wp == PBT_APMRESUMEAUTOMATIC) SetTimer(h, Refresh, 1500, nullptr);
            return TRUE;
        case WM_SETTINGCHANGE:
            widget::SetLightTheme(Light());
            widget::RefreshAccent();
            return 0;
        case WM_TIMER:
            if (wp == Layout) {
                if (menuOpen) return 0;
                if (rebuildPending) {
                    rebuildPending = false;
                    widget::Destroy();
                }
                LayoutStrip();
                // Refresh the displayed age and expire missed reports even on hourly polls.
                const auto now = GetTickCount64();
                if (!mouse.HasLiveLevel() && lastReading.level >= 0 &&
                    (lastReading.DisplayLevel(mouse, now) != lastReading.DisplayLevel(mouse, lastDraw) ||
                     (now - lastReading.tick) / 60000 != (lastDraw - lastReading.tick) / 60000))
                    Draw(widget::Hovering());
            }
            else if (wp == Refresh) { KillTimer(h, wp); rescan = true; SetEvent(refresh); }
            else if (wp == AlertTimeout) {
                KillTimer(h, wp); alert = false;
                if (widget::Alive()) TrayIcon(false);
            }
            return 0;
        case WM_DESTROY:
            SetEvent(quit);
            if (notification) UnregisterDeviceNotification(notification);
            mouse_history::Close();
            widget::Destroy();
            TrayIcon(false);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR args, int) {
    // Some launchers append whitespace to the raw WinMain command line.
    std::wstring_view option(args ? args : L"");
    while (!option.empty() && (option.back() == L' ' || option.back() == L'\t')) option.remove_suffix(1);
    if (option == L"--quit") {
        HWND existing = FindWindowW(kClass, kTitle);
        if (!existing) return 0;
        DWORD pid{};
        GetWindowThreadProcessId(existing, &pid);
        HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, pid);
        if (!process) return 1;
        PostMessageW(existing, WM_CLOSE, 0, 0);
        DWORD result = WaitForSingleObject(process, 30000);
        CloseHandle(process);
        return result == WAIT_OBJECT_0 ? 0 : 1;
    }
    previewOnLaunch = option == L"--preview";
    HANDLE instance = CreateMutexW(nullptr, FALSE, L"Local\\WirelessBatteryTray");
    if (!instance) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxW(nullptr, L"WinPanel or an earlier monitor is already running. Exit it from the taskbar before opening another copy.",
                    kTitle, MB_OK | MB_ICONINFORMATION);
        CloseHandle(instance);
        return 0;
    }
    quit = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    refresh = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!quit || !refresh) return 1;
    WNDCLASSW wc{};
    wc.hInstance = inst;
    wc.lpszClassName = kClass;
    wc.lpfnWndProc = Proc;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    if (!RegisterClassW(&wc)) return 1;
    window = CreateWindowExW(WS_EX_TOOLWINDOW, kClass, kTitle, WS_POPUP, 0,0,0,0, nullptr,nullptr,inst,nullptr);
    if (!window) return 1;
    taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    DEV_BROADCAST_DEVICEINTERFACE_W filter{sizeof(filter)};
    filter.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
    HidD_GetHidGuid(&filter.dbcc_classguid);
    notification = RegisterDeviceNotificationW(window, &filter, DEVICE_NOTIFY_WINDOW_HANDLE);
    threshold = static_cast<int>(Setting(L"FinalmouseAlert", Setting(L"DefaultAlertThreshold", 20)));
    if (!alerts::ValidOverride(threshold)) threshold = 20;
    MigrateStartup();
    seconds = std::clamp<DWORD>(Setting(L"PollIntervalSeconds", 60), 30, 3600);
    record = Setting(L"RecordBatteryHistory", 1) != 0;
    battery_history::Initialize(false);
    mouse.kind = DeviceKind::Mouse;
    mouse.key = L"finalmouse:0100";
    mouse.name = L"Finalmouse UltralightX";
    mouse.connected = false;
    LayoutStrip();
    SetTimer(window, Layout, 2000, nullptr);
    worker = CreateThread(nullptr, 0, PollThread, nullptr, 0, nullptr);
    if (!worker) DestroyWindow(window);
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (worker) { WaitForSingleObject(worker, INFINITE); CloseHandle(worker); }
    delete pending.exchange(nullptr);
    while (PeekMessageW(&msg, nullptr, kResult, kResult, PM_REMOVE))
        delete reinterpret_cast<DeviceStatus*>(msg.lParam);
    CloseHandle(quit);
    CloseHandle(refresh);
    CloseHandle(instance);
    return worker ? 0 : 1;
}
