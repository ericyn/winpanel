// Finalmouse UltralightX (ULX) and Starlight X (SLX) on their 2.4 GHz dongles (VID 361D).
// Protocol from xpanel, Finalmouse's web configurator, as ported by:
//  * OpenMouse mouse-protocol (src/finalmouse/index.ts, src/drivers/finalmouse/hid.ts):
//    https://github.com/OpenMouse-Project/mouse-protocol
//  * FinalmousePollingRateSwitcher (shared/FinalmouseHid.cs, used with a ULX dongle):
//    https://github.com/xBambooz/FinalmousePollingRateSwitcher
//
// Frames on the vendor collection (usage page FF00), zero-padded to the report length:
//   [report id][inner length = 2 + n][0x80 | command][n][n payload bytes]
// An empty payload is a GET. Only explicit menu actions send a setting (DPI only on SLX).
//  * ULX dongle 0100 (FF00:0001): output report 04, replies on input report 05.
//  * SLX dongles 0300 / 0301: output report 01, replies on input 02. Verified on 0300
//    (FF00:0001, firmware 1.2.10), including USB firmware in the same status burst.
// Polling uses only GETs: ULX USB firmware on report 02, ULX lift-off 21 or SLX profile roster 57, then
// wake/all (96), which makes the dongle push its status burst. From that burst:
//  * 5:  battery voltage, mV u16 LE, mapped with xpanel's calibration curve
//  * 38: state of charge [percent][mV u16 LE] (preferred when present)
//  * 37: charging state (1 = charging)
//  * 36: link state (0 = no link to the mouse; xpanel clears the RSSI then)
// The mouse on its own cable (361D:0102, 0310, 0311) is not covered: its report ids are not known.
#include "drivers.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace {

constexpr USHORT kVid = 0x361D;
constexpr BYTE kVoltage = 5, kLink = 36, kCharging = 37, kStateOfCharge = 38, kWakeAll = 96;

struct Model {
    USHORT pid;
    const wchar_t* name;
    bool slx;
    BYTE outId, inId;  // vendor output / input report ids
    BYTE firstGet;     // the read xpanel sends before wake/all
};
const Model kModels[] = {
    { 0x0100, L"Finalmouse UltralightX", false, 0x04, 0x05, 21 },
    { 0x0300, L"Finalmouse Starlight X", true, 0x01, 0x02, 57 },
    { 0x0301, L"Finalmouse Starlight X", true, 0x01, 0x02, 57 },
};

// xpanel's voltage curve: linear between the calibration points, rounded to the nearest percent.
int PercentFromMillivolts(int mv) {
    static const int kMv[] = { 3000, 3620, 3660, 3740, 3880, 4170, 4380 };
    static const double kPct[] = { 0.2, 5, 10, 25, 50, 75, 100 };
    if (mv <= kMv[0]) return 0;
    for (size_t i = 1; i < sizeof(kMv) / sizeof(kMv[0]); ++i) {
        if (mv > kMv[i]) continue;
        double f = double(mv - kMv[i - 1]) / (kMv[i] - kMv[i - 1]);
        return (int)std::floor(kPct[i - 1] + (kPct[i] - kPct[i - 1]) * f + 0.5);
    }
    return 100;
}

struct Status {
    FinalmouseInfo info;
    int profile = -1;
    int slxFallbackLod = 0;
    int soc = -1;       // state of charge, percent
    int mv = 0;         // battery voltage
    int charging = -1;  // -1 = not reported
    int link = -1;
};

// Keep the dotted version, without the optional build hash or any device IDs.
void Version(char (&out)[24], const BYTE* p, size_t n) {
    size_t i = 0;
    while (i < n && i < sizeof(out) - 1 && ((p[i] >= '0' && p[i] <= '9') || p[i] == '.')) ++i;
    if (!i || p[0] == '.' || p[i - 1] == '.') return;
    std::copy_n(p, i, out);
    out[i] = 0;
}

bool ValidMillivolts(int mv) { return mv > 0 && mv < 5000; }

// SLX command 25 includes sensor presets and custom distances in tenths of a mm.
int SlxLiftOff(BYTE raw) {
    switch (raw) {
    case 1: return 7;
    case 2: return 10;
    case 3: return 20;
    default: return (raw >= 7 && raw <= 17) || raw == 20 ? raw : 0;
    }
}

void Decode(const std::vector<BYTE>& r, BYTE inId, Status& st) {
    if (r.size() < 4 || (r[0] != inId && !(inId == 5 && r[0] == 3))) return;
    size_t inner = std::min<size_t>(r[1], r.size() - 2);
    if (inner < 2) return;
    size_t n = std::min<size_t>(r[3], inner - 2);
    const BYTE* p = r.data() + 4;
    if (r[0] == 3) {
        if (r[2] == 10) Version(st.info.usb, p, n);
        return;
    }
    if (n) {
        const bool slx = inId == 2;
        const int value = n >= 2 ? p[0] | p[1] << 8 : 0;
        if (r[2] == (slx ? 16 : 3) && value >= 50 && value <= (slx ? 30000 : 26000))
            st.info.dpi = value;
        if (r[2] == (slx ? 17 : 4) && value > 0 && value <= 8000)
            st.info.hz = value;
        switch (r[2]) {
        case 10: if (slx) Version(st.info.usb, p, n); break;
        case 11: Version(st.info.radio, p, n); break;
        case 12: Version(st.info.mouse, p, n); break;
        case 13: if (p[0] > 128) st.info.rssi = int(p[0]) - 256; break;
        case 18: if (p[0] <= 1) st.info.motionSync = p[0]; break;
        case 21: // Wait for the higher precision SLX sensor report if available.
            if (p[0] >= 1 && p[0] <= 3) {
                if (slx) st.slxFallbackLod = p[0] * 10;
                else st.info.liftOffTenths = p[0] * 10;
            }
            break;
        case 25:
            if (const int lod = SlxLiftOff(p[0]); slx && lod) st.info.liftOffTenths = lod;
            break;
        case 57:
            if (slx && n >= 2 && p[0] < p[1] && p[1] <= 5) st.profile = p[0];
            break;
        }
    }
    switch (r[2]) {
    case kVoltage:
        if (n >= 2 && ValidMillivolts(p[0] | p[1] << 8)) st.mv = p[0] | p[1] << 8;
        break;
    case kStateOfCharge:
        if (n >= 3 && p[0] <= 100) {
            st.soc = p[0];
            if (ValidMillivolts(p[1] | p[2] << 8)) st.mv = p[1] | p[2] << 8;
        }
        break;
    case kCharging:
        if (n >= 1) st.charging = p[0];
        break;
    case kLink:
        if (n >= 1) st.link = p[0];
        break;
    }
}

bool Get(HidDev& d, BYTE reportId, BYTE command) {
    return d.Write({ reportId, 2, (BYTE)(0x80 | command), 0 });
}

bool Query(HidDev& d, const Model& m, Status& st) {
    if (!m.slx) Get(d, 2, 10); // Optional USB firmware travels on a different report.
    if (!Get(d, m.outId, m.firstGet) || !Get(d, m.outId, kWakeAll)) return false;
    // xpanel waits up to 1 s for the burst. Once the level is in, the charging state normally follows
    // within the same burst, so only wait briefly for it. The SLX's own percentage (38) is preferred
    // over its voltage, so keep waiting for it there.
    ULONGLONG end = GetTickCount64() + 1000;
    bool shortened = false;
    for (;;) {
        bool level = st.soc >= 0 || (!m.slx && st.mv > 0);
        // Signal strength often comes just after the charge flag.
        if (level && (!m.slx || st.profile >= 0) && st.charging >= 0 && st.link >= 0 && st.info.rssi && st.info.dpi && st.info.hz &&
            st.info.motionSync >= 0 && st.info.liftOffTenths && st.info.mouse[0] && st.info.radio[0] && st.info.usb[0]) break;
        if (level && !shortened) {
            end = std::min(end, GetTickCount64() + 150);
            shortened = true;
        }
        int left = (int)((LONGLONG)end - (LONGLONG)GetTickCount64());
        std::vector<BYTE> r;
        if (left <= 0 || d.Read(r, left) < 0) break;
        Decode(r, m.inId, st);
    }
    if (!st.info.liftOffTenths) st.info.liftOffTenths = st.slxFallbackLod;
    return true;
}

template<size_t N>
bool Contains(const int (&choices)[N], int value) {
    return std::find(std::begin(choices), std::end(choices), value) != std::end(choices);
}

int Current(const FinalmouseInfo& info, finalmouse::Setting setting) {
    switch (setting) {
    case finalmouse::Setting::Dpi: return info.dpi ? info.dpi : -1;
    case finalmouse::Setting::Rate: return info.hz ? info.hz : -1;
    case finalmouse::Setting::Sync: return info.motionSync;
    }
    return -1;
}

bool Apply(HidDev& d, const Model& m, const Status& st, const finalmouse::Change& change) {
    using finalmouse::Setting;
    // SLX has PerfectPolling. Do not send ULX rate or Motion Sync commands.
    if (m.slx && (change.setting != Setting::Dpi || st.profile < 0 || change.profile != st.profile))
        return false;
    const int value = change.value;
    if (st.link != 1 || (st.mv == 0 && st.soc < 0) || change.expected < 0 ||
        change.expected != Current(st.info, change.setting)) return false;
    switch (change.setting) {
    case Setting::Dpi: if (!Contains(finalmouse::dpiPresets, value)) return false; break;
    case Setting::Rate: if (!Contains(finalmouse::rates, value)) return false; break;
    case Setting::Sync: if (value != 0 && value != 1) return false; break;
    default: return false;
    }
    if (value == change.expected) return true;
    const BYTE cmd = 0x80 | static_cast<BYTE>(change.setting);
    if (change.setting == Setting::Sync) return d.Write({m.outId, 3, cmd, 1, BYTE(value)});
    return d.Write({m.outId, 4, cmd, 2, BYTE(value), BYTE(value >> 8)});
}

}  // namespace

bool PollFinalmouse(PollContext& ctx, const finalmouse::Change* change) {
    bool confirmed = false;
    const Model* chargingOnly = nullptr;
    for (const Model& m : kModels) {
        if (ctx.IsClaimed(kVid, m.pid)) continue;
        auto colls = ctx.Find(kVid, m.pid, [&m](const HidColl& c) {
            return c.page() == 0xFF00 && (m.slx || c.usage() == 1) && c.inLen() >= 4 && c.outLen() >= 4;
        });
        // Prefer the verified usage while allowing other SLX receiver revisions.
        std::stable_sort(colls.begin(), colls.end(), [](const HidColl* a, const HidColl* b) {
            return (a->usage() == 1) > (b->usage() == 1);
        });
        for (const HidColl* c : colls) {
            if (change && change->path != c->path) continue;
            HidDev d;
            if (!d.Open(*c)) continue;
            Status st;
            if (!Query(d, m, st)) continue;
            const bool writable = c->usage() == 1 && c->outLen() >= 6;
            if (change && writable && Apply(d, m, st, *change)) {
                // Reopen to discard any pre-change reports. Never retry a write.
                d.Close();
                Sleep(80);
                st = {};
                if (!d.Open(*c) || !Query(d, m, st) || (st.mv == 0 && st.soc < 0)) return false;
                confirmed = st.link == 1 && (!m.slx || st.profile == change->profile) &&
                            Current(st.info, change->setting) == change->value;
            }
            DeviceStatus s;
            if (st.soc >= 0) {
                s.percent = st.soc;
            } else if (st.mv > 0) {
                s.percent = PercentFromMillivolts(st.mv);
            } else if (st.link == 0) {
                s.asleep = true;  // the dongle answered, the mouse is asleep or off: keep the last value
            } else {
                // A partial reply must not hide a complete one from another collection.
                if (st.link == 1 && st.charging == 1 && !chargingOnly) chargingOnly = &m;
                continue;
            }
            // An idle SLX receiver repeats the last battery and signal levels even
            // with no radio link. Keep its settings, but never log a cached sample.
            if (st.link == 0) {
                s.asleep = true;
                st.info.rssi = 0;
            }
            s.millivolts = s.asleep ? 0 : st.mv;
            if (m.slx || st.link != 0) s.info = st.info;
            s.activeProfile = st.profile;
            if (writable && st.link == 1 && (!m.slx || st.profile >= 0)) s.receiverPath = c->path;
            s.charging = !s.asleep && st.charging == 1;
            s.key = L"finalmouse:" + Hex4(m.pid);
            s.name = m.name;
            s.kind = DeviceKind::Mouse;
            s.via = L"2.4 GHz receiver";
            s.graceSec = 1800;
            ctx.Add(s, kVid, m.pid);
            if (change) return confirmed;
            break;
        }
    }
    if (ctx.out.empty() && chargingOnly) {
        DeviceStatus s;
        s.key = L"finalmouse:" + Hex4(chargingOnly->pid);
        s.name = chargingOnly->name;
        s.via = L"2.4 GHz receiver";
        s.charging = true;  // No percentage, history sample or writable path.
        ctx.Add(s, kVid, chargingOnly->pid);
    }
    return confirmed;
}
