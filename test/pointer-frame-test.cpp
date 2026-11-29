// Mac checks of PointerFrameModel.h: which touches get the link shade and the control's corner
// marks, and how long each plays.
#include "../src/PointerFrameModel.h"

#include <cmath>
#include <cstdio>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

static bool near(double a, double b)
{
    return std::fabs(a - b) < 0.01;
}

int main()
{
    // A link gets the shade, a control the corner marks, nothing else either.
    CHECK(wantsShade(PointedKind::Link) && !wantsSelectFrame(PointedKind::Link));
    CHECK(!wantsShade(PointedKind::Control) && wantsSelectFrame(PointedKind::Control));
    CHECK(!wantsShade(PointedKind::None) && !wantsSelectFrame(PointedKind::None));
    CHECK(near(selectFrameSize(100, 1), 116) && near(selectFrameSize(100, 0.5), 108));

    ViewRect link { 10, 20, 100, 30 };
    // The shade has no In: it is there at once, holds while the finger is down, and fades 15 frames
    // after the lift.
    PointedTimer shade(0, 15);
    CHECK(!shade.pose(0).drawn);
    CHECK(shade.update(true, link, 1000));
    auto pose = shade.pose(1000);
    CHECK(pose.drawn && pose.phase == PointedPhase::Hold && near(pose.frame, 0) && pose.rect == link);
    // A second loop with the finger still down changes nothing, and a different box doesn't move it.
    CHECK(!shade.update(true, { 0, 0, 5, 5 }, 1500));
    pose = shade.pose(2000);
    CHECK(pose.phase == PointedPhase::Hold && near(pose.frame, 60) && pose.rect == link);
    CHECK(!shade.update(false, link, 3000));
    pose = shade.pose(3000);
    CHECK(pose.drawn && pose.phase == PointedPhase::Out && near(pose.frame, 0));
    pose = shade.pose(3000 + 7.5 * 1000 / 60);
    CHECK(pose.drawn && pose.phase == PointedPhase::Out && near(pose.frame, 7.5));
    CHECK(!shade.pose(3000 + 15 * 1000 / 60 + 1).drawn);
    CHECK(!shade.shown());
    // Lifting with nothing shown plays nothing.
    PointedTimer idle(4, 10);
    CHECK(!idle.update(false, link, 10));
    CHECK(!idle.pose(20).drawn);

    // The corner marks play In for 4 frames, then hold counting on from there, then Out for 10.
    PointedTimer marks(4, 10);
    CHECK(marks.update(true, link, 0));
    pose = marks.pose(2 * 1000 / 60.0);
    CHECK(pose.phase == PointedPhase::In && near(pose.frame, 2));
    pose = marks.pose(10 * 1000 / 60.0);
    CHECK(pose.phase == PointedPhase::Hold && near(pose.frame, 6));
    CHECK(!marks.update(false, link, 1000));
    CHECK(marks.pose(1000).phase == PointedPhase::Out);
    // A new touch after the marks went away starts In again at the new box.
    ViewRect other { 50, 60, 70, 80 };
    CHECK(marks.update(true, other, 2000));
    pose = marks.pose(2000);
    CHECK(pose.phase == PointedPhase::In && pose.rect == other);
    // A touch while the last one's Out is still playing starts the new one at once.
    CHECK(!marks.update(false, other, 3000));
    CHECK(marks.update(true, link, 3050));
    CHECK(marks.pose(3050).phase == PointedPhase::In && marks.pose(3050).rect == link);

    if (failures)
        std::printf("%d failed\n", failures);
    else
        std::printf("pointer-frame-test: ok\n");
    return failures ? 1 : 0;
}
