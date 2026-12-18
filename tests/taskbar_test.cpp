// Render a real layered strip on a hidden, private taskbar stand-in.
// This does not register a tray icon or touch Explorer.
#include "../src/widget.cpp"
#include <psapi.h>
#include <cassert>
#include <cstdio>

int main() {
    auto inst = GetModuleHandleW(nullptr);
    HWND bar = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1920, 48, nullptr, nullptr, inst, nullptr);
    HWND strip = CreateWindowExW(WS_EX_LAYERED, L"STATIC", L"", WS_CHILD, 0, 0, 1, 1, bar, nullptr, inst, nullptr);
    assert(bar && strip);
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
    assert(!GetModuleHandleW(L"Microsoft.UI.Xaml.dll") && !GetModuleHandleW(L"coreclr.dll"));
    struct Counters { PROCESS_MEMORY_COUNTERS_EX basic; SIZE_T resident; ULONG64 shared; } m{};
    m.basic.cb = sizeof(m);
    assert(GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof(m)));
    std::printf("Taskbar rendering passed. Private resident %.3f MiB, commit %.3f MiB\n",
                m.resident / 1048576., m.basic.PrivateUsage / 1048576.);
    DestroyWindow(bar);
}
