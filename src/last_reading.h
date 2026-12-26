#pragma once
#include "devices.h"
#include <cstdint>

// Only a measured level advances this clock. Never use a cached percentage for
// alerts, forecasts or the history log. The UI may retain it while asleep.
struct LastReading {
    int level = -1;
    uint64_t tick = 0;

    void Observe(const DeviceStatus& mouse, uint64_t now) {
        if (mouse.HasLiveLevel()) {
            level = mouse.percent;
            tick = now;
        }
    }

    int DisplayLevel(const DeviceStatus& mouse, uint64_t now) const {
        if (mouse.HasLiveLevel()) return mouse.percent;
        if (mouse.asleep) return level >= 0 ? level : mouse.percent;
        return now - tick < uint64_t(mouse.graceSec) * 1000 ? level : -1;
    }

    std::wstring Age(uint64_t now) const {
        if (level < 0) return L"Last known"; // Receiver cache with no known timestamp.
        auto minutes = (now - tick) / 60000;
        if (!minutes) return L"Last known: just now";
        if (minutes < 60) return L"Last known: " + std::to_wstring(minutes) + L" min ago";
        return L"Last known: " + std::to_wstring(minutes / 60) + L" h ago";
    }
};
