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

void PollFinalmouse(PollContext& ctx);
