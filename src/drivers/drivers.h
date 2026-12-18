#pragma once
#include "../devices.h"
#include "../hid.h"
#include <set>

struct PollContext {
    std::vector<HidColl> colls;
    std::set<std::pair<USHORT, USHORT>> claimed;
    std::vector<DeviceStatus> out;

    bool IsClaimed(USHORT vid, USHORT pid) const { return claimed.count({vid, pid}) != 0; }
    void Add(const DeviceStatus& s, USHORT vid, USHORT pid) {
        out.push_back(s);
        claimed.emplace(vid, pid);
    }
    template<class Predicate>
    std::vector<const HidColl*> Find(USHORT vid, USHORT pid, Predicate matches) const {
        std::vector<const HidColl*> found;
        for (const auto& c : colls)
            if (c.vid == vid && c.pid == pid && matches(c)) found.push_back(&c);
        return found;
    }
};

namespace finalmouse {
inline constexpr int dpiPresets[] = {400, 800, 1200, 1600, 2400, 3200, 6400};
inline constexpr int rates[] = {500, 1000, 2000, 4000, 8000};
enum class Setting : BYTE { Dpi = 16, Rate = 17, Sync = 18 };
struct Change {
    std::wstring path;
    Setting setting;
    int expected;
    int value;
    int profile = -1;
};
}

// Normal polls are read-only. An explicit change succeeds only on readback.
bool PollFinalmouse(PollContext& ctx, const finalmouse::Change* change = nullptr);
