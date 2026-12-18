#pragma once
#include "history_channel.h"
#include "../battery_history.h"
#include "../runtime_estimate.h"
#include "../devices.h"
#include <ctime>

namespace mouse_history {
// Fixed-size records shared with History/Feed.cs. Only the monitor writes disk.
constexpr UINT kNotify = WM_APP + 72;
struct Reading { int64_t timestamp; int percent, charging; };
struct Mailbox {
    DWORD magic, owner, command, clear;
    int model, level, state, count;
    double hours, percentPerHour;
    int millivolts;
    FinalmouseInfo info;
    Reading data[battery_history::kMaxSamples];
};
static_assert(offsetof(Mailbox, info) == 52 && offsetof(Mailbox, data) == 144 && sizeof(Reading) == 16);
using Channel = history_ipc::Channel<Mailbox>;
inline Channel channel;
inline std::wstring activeKey;

inline bool Open() {
    if (channel.peer && WaitForSingleObject(channel.peer, 0) != WAIT_TIMEOUT) channel.Reset();
    return channel.peer != nullptr;
}

inline void Close() {
    if (channel.peer) {
        Channel::Lock lock(channel);
        if (lock) channel.box->command = 2;
        SetEvent(channel.wake);
    }
    channel.Reset();
}

inline bool Publish(HWND owner, const DeviceStatus& d, bool record, bool activate) {
    if (!Open()) {
        if (!activate) return true;
        if (!channel.Launch(L"History\\BatteryMonitor.History.exe", L"--watch")) {
            channel.Reset();
            return false;
        }
    }
    auto now = std::time(nullptr);
    auto points = battery_history::GetStore().For<battery_history::Reading>(
        d.key, now - battery_history::kRetentionSeconds, now);
    bool live = d.connected && !d.asleep && d.percent >= 0;
    const auto forecast = live && !d.charging && record
        ? battery_history::EstimateSortedRuntime(points, now) : battery_history::RuntimeEstimate{};
    const bool ready = forecast.state == battery_history::RuntimeState::Ready;
    Channel::Lock lock(channel);
    if (!lock || points.size() > battery_history::kMaxSamples) return false;
    auto& b = *channel.box;
    if (!points.empty() && !VirtualAlloc(b.data, points.size() * sizeof(Reading), MEM_COMMIT, PAGE_READWRITE))
        return false;
    if (b.command == 2) return false;
    b.magic = 0x464d0003;
    b.owner = HandleToULong(owner);
    b.model = d.key == L"finalmouse:0100" ? 0x0100 : d.key == L"finalmouse:0301" ? 0x0301 : 0x0300;
    activeKey = d.key;
    b.level = d.percent;
    b.state = !live ? (d.asleep ? 2 : 3) : d.charging ? 1 : 0;
    if (!record) b.state |= 4;
    b.hours = ready ? forecast.hoursRemaining : -1;
    b.percentPerHour = ready ? forecast.percentPerHour : 0;
    b.millivolts = live ? d.millivolts : 0;
    b.info = d.connected ? d.info : FinalmouseInfo{};
    b.count = 0;
    for (const auto& p : points) b.data[b.count++] = {p.timestamp, p.percent, p.charging};
    if (activate) { b.command = 1; AllowSetForegroundWindow(channel.pid); }
    return SetEvent(channel.wake);
}

// Window messages carry no key or authority to clear history. A confirmed
// request in the private mailbox must match the displayed receiver.
inline bool Notify(DWORD pid) {
    if (!channel.peer || channel.pid != pid) return true;
    bool done, clear;
    {
        Channel::Lock lock(channel);
        if (!lock) return true;
        auto& b = *channel.box;
        done = b.command == 2;
        clear = b.clear && b.clear == static_cast<DWORD>(b.model);
        b.clear = 0;
    }
    if (done) channel.Reset();
    return !clear || battery_history::ClearDevice(activeKey);
}
} // namespace mouse_history
