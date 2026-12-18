#pragma once
#include <string>

enum class DeviceKind { Mouse };

// Fixed-width because this also travels in the private history snapshot.
struct UlxInfo {
    int dpi = 0, hz = 0, motionSync = -1, liftOff = 0, rssi = 0;
    char mouse[24]{}, radio[24]{}, usb[24]{};

    int Bars() const {
        return rssi >= 0 ? 0 : rssi > -40 ? 4 : rssi > -50 ? 3 : rssi > -65 ? 2 : 1;
    }
};

struct DeviceStatus {
    std::wstring key, name, via;
    std::wstring receiverPath;
    UlxInfo ulx;
    DeviceKind kind = DeviceKind::Mouse;
    int percent = -1;
    int millivolts = 0;
    int graceSec = 1800;
    bool connected = true;
    bool asleep = false;
    bool charging = false;
    bool full = false;
};
