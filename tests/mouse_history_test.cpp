// Link the production mouse history publisher to the real WinUI reader.
// The reader's test flag checks the snapshot and exits without activating a window.
#include "../src/windows/mouse_history.h"
#include <cassert>
#include <cstdio>
#include <psapi.h>

static void Memory() {
    struct Counters { PROCESS_MEMORY_COUNTERS_EX basic; SIZE_T resident; ULONG64 shared; } m{};
    m.basic.cb = sizeof(m);
    assert(GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof(m)));
    std::printf("Private resident %.3f MiB, private commit %.3f MiB\n",
                m.resident / 1048576., m.basic.PrivateUsage / 1048576.);
}

int main() {
    namespace history = mouse_history;
    HWND owner = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE,
                                 nullptr, GetModuleHandleW(nullptr), nullptr);
    assert(owner);
    DeviceStatus d;
    d.key = L"finalmouse:0100";
    d.name = L"Finalmouse UltralightX";
    d.kind = DeviceKind::Mouse;
    d.percent = 93;
    d.millivolts = 4236;
    d.info = {1600, 4000, 0, 10, -35, "8.0.3", "8.0.2", "8.0.1"};
    battery_history::Initialize(true);
    auto& samples = const_cast<battery_history::Store&>(battery_history::GetStore()).samples;
    auto now = std::time(nullptr);
    samples = {{d.key, now - 3600, 95, false}, {L"other", now - 2000, 11, false},
               {d.key, now - 1800, 94, false}, {d.key, now, 93, false}};
    Memory();
    for (int i = 0; i < 2; ++i) {
        auto& c = history::channel;
        assert(c.Launch(L"..\\History\\BatteryMonitor.History.exe", L"--test-watch"));
        assert(history::Publish(owner, d, true, true));
        assert(WaitForSingleObject(c.peer, 12000) == WAIT_OBJECT_0);
        DWORD status{};
        assert(GetExitCodeProcess(c.peer, &status) && !status);
        MSG m{};
        assert(PeekMessageW(&m, owner, history::kNotify, history::kNotify, PM_REMOVE));
        assert(m.wParam == c.pid && c.box->command == 2 && !c.box->clear);
        assert(history::Notify(c.pid));
        assert(!history::Open() && !c.box);
        assert(!GetModuleHandleW(L"Microsoft.UI.Xaml.dll") && !GetModuleHandleW(L"coreclr.dll"));
        Memory();
    }
    DestroyWindow(owner);
    std::puts("Two WinUI history launches passed.");
}
