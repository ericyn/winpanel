#pragma once
// Find room for a dragged battery icon without covering taskbar controls.
//
// Everything is worked out along the bar: x on a horizontal bar, y on a vertical (left / right) one. On a
// right-to-left horizontal bar (Arabic, Hebrew) x is mirrored first, so the notification area is always at the
// far end. The parts that must stay uncovered (the notification area and everything after it, the taskbar
// apps and other widgets) are blocked. The strip goes into a free gap between them, keeping
// `gap` pixels from its neighbours, or nowhere when the chosen spot has no room.
#include <algorithm>
#include <cstdlib>
#include <vector>

namespace strip_place {

struct Rect {
    int left = 0, top = 0, right = 0, bottom = 0;
};

struct Taskbar {
    Rect bar;                  // the taskbar, screen coordinates
    bool vertical = false;     // docked left / right: positions run top to bottom
    bool rtl = false;          // right-to-left layout: the notification area is at the left end
    bool hasTray = false;
    Rect tray;                 // notification area or clock; it and everything after it stay clear
    bool hasApps = false;
    Rect apps;                 // Start through the last task button
    std::vector<Rect> others;  // battery strip, Widgets button, other apps' widgets: never covered
};

namespace detail {
struct Span {
    int lo, hi;
};
// Start / end of `r` along the bar, mirrored on a right-to-left horizontal bar.
inline Span Along(const Taskbar& t, const Rect& r) {
    if (t.vertical) return { r.top, r.bottom };
    if (t.rtl) return { -r.right, -r.left };
    return { r.left, r.right };
}
}  // namespace detail

// Where a strip was dragged to on a taskbar, as a fraction (0..10000) of the bar's length at which its centre sits,
// in screen direction (left to right, top to bottom), so it keeps its place when the bar changes size or the strip
// moves to another monitor's taskbar.
inline int AlongFraction(const Taskbar& t, int centre) {
    const int lo = t.vertical ? t.bar.top : t.bar.left, hi = t.vertical ? t.bar.bottom : t.bar.right;
    if (hi <= lo) return 5000;
    return (int)std::clamp((long long)(centre - lo) * 10000 / (hi - lo), 0LL, 10000LL);
}
inline int AlongCentre(const Taskbar& t, int fraction) {
    const int lo = t.vertical ? t.bar.top : t.bar.left, hi = t.vertical ? t.bar.bottom : t.bar.right;
    return lo + (int)((long long)(hi - lo) * std::clamp(fraction, 0, 10000) / 10000);
}

// Places a strip as close as it fits to `centre` (screen x on a horizontal bar, y on a vertical one): in the free
// gap nearest to that point, never over the notification area, the taskbar apps or another widget. False when no
// gap anywhere on the bar has room.
inline bool PlaceNear(const Taskbar& t, int centre, int length, int thickness, int gap, Rect& out) {
    using detail::Span;
    const int barThick = t.vertical ? t.bar.right - t.bar.left : t.bar.bottom - t.bar.top;
    if (length <= 0 || thickness <= 0 || thickness > barThick) return false;
    const Span bar = detail::Along(t, t.bar);
    const int c = t.rtl && !t.vertical ? -centre : centre;  // into the mirrored coordinates Along() uses

    std::vector<Span> blocked;
    auto block = [&](const Rect& r) {
        bool across = t.vertical ? r.right > t.bar.left && r.left < t.bar.right : r.bottom > t.bar.top && r.top < t.bar.bottom;
        Span s = detail::Along(t, r);
        if (across && s.hi > s.lo) blocked.push_back({ std::max(s.lo, bar.lo), std::min(s.hi, bar.hi) });
    };
    if (t.hasTray) blocked.push_back({ std::min(bar.hi, detail::Along(t, t.tray).lo), bar.hi });
    if (t.hasApps) block(t.apps);
    for (const Rect& r : t.others) block(r);
    std::sort(blocked.begin(), blocked.end(), [](const Span& a, const Span& b) { return a.lo < b.lo; });

    bool found = false;
    int best = 0;
    long long bestDist = 0;
    auto consider = [&](int glo, int ghi) {
        if (ghi - glo < length + 2 * gap) return;
        int lo = std::clamp(c - length / 2, glo + gap, ghi - gap - length);
        long long d = std::llabs((long long)lo + length / 2 - c);
        if (!found || d < bestDist) best = lo, bestDist = d, found = true;
    };
    int at = bar.lo;
    for (const Span& b : blocked) {
        if (b.hi <= b.lo) continue;
        if (b.lo > at) consider(at, b.lo);
        at = std::max(at, b.hi);
    }
    if (at < bar.hi) consider(at, bar.hi);
    if (!found) return false;

    const int across = (barThick - thickness) / 2;
    if (t.vertical) {
        out = { t.bar.left + across, best, t.bar.left + across + thickness, best + length };
    } else {
        int x = t.rtl ? -(best + length) : best;
        out = { x, t.bar.top + across, x + length, t.bar.top + across + thickness };
    }
    return true;
}

}  // namespace strip_place
