// Render a real layered strip on a hidden, private taskbar stand-in.
// This does not register a tray icon or touch Explorer.
#include "../src/widget.cpp"
#include "../src/last_reading.h"
#include <psapi.h>
#include <cassert>
#include <cstdio>

static void TestLastReading() {
    LastReading last;
    DeviceStatus d;
    d.percent = 32;
    last.Observe(d, 100);
    last.Observe(d, 200); // A fresh report can confirm an unchanged value.
    d.percent = -1;
    d.connected = false;
    last.Observe(d, 300);
    assert(last.tick == 200 && last.DisplayLevel(d, 60199) == 32);
    assert(last.Age(60200) == L"Last known: 1 min ago");
    assert(last.DisplayLevel(d, 1800200) == -1);
    d.connected = true;
    d.asleep = true;
    d.percent = 8;
    last.Observe(d, 3700000);
    assert(last.DisplayLevel(d, 3700000) == 32 && last.tick == 200);
    assert(last.Age(3700000) == L"Last known: 1 h ago");
    last = {};
    assert(last.DisplayLevel(d, 3700000) == 8 && last.Age(3700000) == L"Last known");
}

static void TestStripCleanup(HWND bar, HINSTANCE inst) {
    WNDCLASSW wc{};
    wc.hInstance = inst;
    wc.lpfnWndProc = DefWindowProcW;
    wc.lpszClassName = kClass;
    assert(RegisterClassW(&wc));
    auto makeStrip = [&] {
        return CreateWindowExW(0, kClass, L"", WS_CHILD, 0, 0, 1, 1, bar, nullptr, inst, nullptr);
    };
    g_wnd = makeStrip();
    auto mirror = makeStrip(), orphan = makeStrip(), second = makeStrip();
    assert(g_wnd && mirror && orphan && second);
    g_mirrors.push_back({bar, mirror});
    RemoveStrayStrips(bar);
    RemoveStrayStrips(bar);
    assert(IsWindow(g_wnd) && IsWindow(mirror) && !IsWindow(orphan) && !IsWindow(second));
    g_mirrors.clear();
    DestroyWindow(mirror);
    DestroyWindow(g_wnd);
    g_wnd = nullptr;
    UnregisterClassW(kClass, inst);
}

int main() {
    TestLastReading();
    auto inst = GetModuleHandleW(nullptr);
    HWND bar = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1920, 48, nullptr, nullptr, inst, nullptr);
    HWND strip = CreateWindowExW(WS_EX_LAYERED, L"STATIC", L"", WS_CHILD, 0, 0, 1, 1, bar, nullptr, inst, nullptr);
    assert(bar && strip);
    TestStripCleanup(bar, inst);
    assert(IsWindow(strip));
    WidgetItem mouse;
    mouse.name = L"Finalmouse UltralightX";
    mouse.percent = 93;
    mouse.info.push_back(L"2.4 GHz receiver");
    g_items = {mouse};
    SIZE size{};
    std::vector<RECT> areas;
    assert(PaintStrip(strip, bar, false, size, areas));
    assert(size.cx > 20 && size.cy > 0 && areas.size() == 1 && !IsRectEmpty(&areas[0]));
    auto handles = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    for (int i = 0; i < 100; i++) {
        g_items[0].charging = i % 3 == 0;
        g_items[0].dim = i % 3 == 1;
        g_light = i % 2;
        assert(PaintStrip(strip, bar, i % 4 == 0, size, areas));
    }
    assert(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) <= handles + 1);
    g_items[0].hiddenOn = {L"hidden"};
    int width, height;
    assert(Layout(48, 1080, width, height, L"hidden").empty());
    assert(!Layout(48, 1080, width, height, L"visible").empty());
    assert(width == 48 && height > 0 && height < 1080);
    g_items[0].dim = false;
    g_items[0].charging = true;
    g_items[0].full = true;
    g_items[0].percent = 100;
    auto normal = Layout(1920, 48, width, height, L"visible");
    assert(normal.size() == 3 && normal[1].barPct == 100);
    g_autoRing = true;
    auto ring = Layout(1920, 48, width, height, L"visible");
    assert(ring.size() == 3 && ring[1].anchor == 0 && ring[2].anchor == 0);
    g_autoRing = false;
    assert(!GetModuleHandleW(L"Microsoft.UI.Xaml.dll") && !GetModuleHandleW(L"coreclr.dll"));
    struct Counters { PROCESS_MEMORY_COUNTERS_EX basic; SIZE_T resident; ULONG64 shared; } m{};
    m.basic.cb = sizeof(m);
    assert(GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof(m)));
    std::printf("Taskbar rendering passed. Private resident %.3f MiB, commit %.3f MiB\n",
                m.resident / 1048576., m.basic.PrivateUsage / 1048576.);
    DestroyWindow(bar);
}
