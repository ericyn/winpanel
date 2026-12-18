// Placement of the mouse battery strip on the Windows taskbar.
#include "../src/strip_place.h"

#include <cstdio>
#include <cstdlib>

using namespace strip_place;

static int failures = 0;
#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
            failures++;                                                   \
        }                                                                 \
    } while (0)

static bool Same(const Rect& a, const Rect& b) {
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}
static bool Overlap(const Rect& a, const Rect& b) {
    return a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom;
}

// A 1920 x 48 taskbar with centered apps and a widget beside the tray.
static Taskbar Horizontal() {
    Taskbar t;
    t.bar = { 0, 1040, 1920, 1088 };
    t.hasTray = true;
    t.tray = { 1700, 1040, 1920, 1088 };
    t.hasApps = true;
    t.apps = { 800, 1040, 1100, 1088 };
    t.others = { { 1600, 1040, 1696, 1088 }, { 0, 1040, 150, 1088 } };  // other widget, Widgets button
    return t;
}

// The same taskbar on right-to-left Windows: everything mirrored.
static Rect Mirror(const Rect& r) { return { 1920 - r.right, r.top, 1920 - r.left, r.bottom }; }
static Taskbar Rtl() {
    Taskbar t = Horizontal();
    t.rtl = true;
    t.tray = Mirror(t.tray);
    t.apps = Mirror(t.apps);
    for (Rect& o : t.others) o = Mirror(o);
    return t;
}

int main() {
    Rect r;
    // A saved position should survive scaling, a negative monitor origin and taskbar crowding.
    {
        Taskbar t = Horizontal();
        t.bar = { -1920, 0, 0, 48 };
        CHECK(AlongFraction(t, -480) == 7500);
        t.bar.left = -2560;
        CHECK(AlongCentre(t, 7500) == -640);
        t = Horizontal();
        t.others.push_back({ 155, 1040, 799, 1088 });
        CHECK(PlaceNear(t, 500, 200, 48, 4, r) && r.left == 1104);
        t.others.push_back({ 1100, 1040, 1600, 1088 });
        CHECK(!PlaceNear(t, 500, 200, 48, 4, r));
        CHECK(!PlaceNear(Horizontal(), 500, 100, 49, 4, r));
    }
    // Dropped where the user let go: the nearest free spot (PlaceNear), never over the tray, apps or widgets.
    {
        Taskbar t = Horizontal();
        CHECK(PlaceNear(t, 500, 200, 48, 4, r) && Same(r, { 400, 1040, 600, 1088 }));      // free space: centred on the point
        CHECK(PlaceNear(t, 950, 200, 48, 4, r) && Same(r, { 596, 1040, 796, 1088 }));      // on the apps: nearest gap (left)
        CHECK(PlaceNear(t, 1080, 200, 48, 4, r) && Same(r, { 1104, 1040, 1304, 1088 }));   // nearer their right end
        CHECK(PlaceNear(t, 1800, 200, 48, 4, r) && Same(r, { 1396, 1040, 1596, 1088 }));   // on the tray: packed before the other widget
        CHECK(PlaceNear(t, 0, 200, 48, 4, r) && Same(r, { 154, 1040, 354, 1088 }));        // on the Widgets button
        CHECK(!PlaceNear(t, 500, 900, 48, 4, r));                                          // fits nowhere
        Taskbar m = Rtl();
        CHECK(PlaceNear(m, 1920 - 500, 200, 48, 4, r) && Same(r, { 1320, 1040, 1520, 1088 }));  // right-to-left: same screen point
        CHECK(PlaceNear(m, 100, 200, 48, 4, r) && !Overlap(r, m.tray));
        Taskbar v;
        v.bar = { 0, 0, 64, 1080 };
        v.vertical = true;
        v.hasTray = true;
        v.tray = { 0, 900, 64, 1080 };
        CHECK(PlaceNear(v, 950, 120, 64, 4, r) && Same(r, { 0, 776, 64, 896 }));
        CHECK(AlongFraction(t, 960) == 5000 && AlongCentre(t, 5000) == 960 && AlongFraction(t, -50) == 0 && AlongCentre(v, 10000) == 1080);
    }
    if (failures) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("strip_place tests passed\n");
    return 0;
}
