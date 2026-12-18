#pragma once
#include <string>

enum class DeviceKind { Mouse };

struct DeviceStatus {
    std::wstring key, name, via;
    DeviceKind kind = DeviceKind::Mouse;
    int percent = -1;
    int millivolts = 0;
    int graceSec = 1800;
    bool connected = true;
    bool asleep = false;
    bool charging = false;
    bool full = false;
};
