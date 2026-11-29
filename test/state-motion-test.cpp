// Mac checks of StateMotion.h: the Select, Unselect and Decide a pressed button plays, and the In,
// Out and loop of what comes and goes.
#include "../src/StateMotion.h"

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

// Select 2, Unselect 4, Decide 8, KeyDecide and KeyInvalid 10, the buttons' counts.
static float framesOf(PressMotion::Kind kind)
{
    using Kind = PressMotion::Kind;
    return kind == Kind::Select ? 2 : kind == Kind::Unselect ? 4 : kind == Kind::Decide ? 8 : 10;
}

// Milliseconds for a number of frames.
static double ms(double frames)
{
    return frames / kStateFramesPerMs;
}

int main()
{
    using Kind = PressMotion::Kind;
    {
        PressMotion press;
        CHECK(!press.running(0));
        press.update(5, -1, 1000);
        auto pose = press.pose(5, 1000 + ms(1), framesOf);
        CHECK(pose && pose->kind == Kind::Select && pose->held && near(pose->frame, 1));
        // Select stops on its last frame while the finger stays.
        pose = press.pose(5, 1000 + ms(30), framesOf);
        CHECK(pose && pose->kind == Kind::Select && near(pose->frame, 2));
        CHECK(!press.pose(6, 1000, framesOf));
        // Lifting on it goes on to Decide from its first frame, and it ends on its last.
        double lift = 1000 + ms(30);
        press.update(-1, 5, lift);
        pose = press.pose(5, lift + ms(3), framesOf);
        CHECK(pose && pose->kind == Kind::Decide && !pose->held && near(pose->frame, 3));
        CHECK(press.running(lift + ms(3)));
        CHECK(!press.pose(5, lift + ms(8), framesOf));
        press.update(-1, -1, lift + ms(9));
        CHECK(!press.running(lift + ms(9)));
    }
    {
        // Sliding off plays Unselect, and a different button used plays nothing for this one's Decide.
        PressMotion press;
        press.update(5, -1, 0);
        press.update(-1, -1, 500);
        auto pose = press.pose(5, 500 + ms(2), framesOf);
        CHECK(pose && pose->kind == Kind::Unselect && near(pose->frame, 2));
        CHECK(!press.pose(5, 500 + ms(4), framesOf));
    }
    {
        // A tap that began and ended between two updates still plays Decide.
        PressMotion press;
        press.update(-1, 7, 100);
        auto pose = press.pose(7, 100 + ms(1), framesOf);
        CHECK(pose && pose->kind == Kind::Decide && near(pose->frame, 1));
        // Another button goes down while the first's Decide is still running; both play.
        press.update(8, -1, 100 + ms(2));
        CHECK(press.pose(7, 100 + ms(3), framesOf) && press.pose(8, 100 + ms(3), framesOf));
        // Pressing the first again starts it over as Select.
        press.update(7, -1, 100 + ms(4));
        pose = press.pose(7, 100 + ms(4), framesOf);
        CHECK(pose && pose->kind == Kind::Select && pose->held);
    }
    {
        // A GamePad button plays KeyDecide from its first frame to its tenth and then it's gone.
        PressMotion press;
        press.key(3, false, 200);
        auto pose = press.pose(3, 200 + ms(4), framesOf);
        CHECK(pose && pose->kind == Kind::KeyDecide && !pose->held && near(pose->frame, 4));
        CHECK(press.running(200 + ms(9)));
        CHECK(!press.pose(3, 200 + ms(10), framesOf));
        press.update(-1, -1, 200 + ms(10));
        CHECK(!press.running(200 + ms(10)));
        // A button that can't act plays KeyInvalid, and a second press starts it over.
        press.key(4, true, 500);
        pose = press.pose(4, 500 + ms(2), framesOf);
        CHECK(pose && pose->kind == Kind::KeyInvalid && near(pose->frame, 2));
        press.key(4, true, 500 + ms(6));
        pose = press.pose(4, 500 + ms(7), framesOf);
        CHECK(pose && pose->kind == Kind::KeyInvalid && near(pose->frame, 1));
        // A touch on a button mid-KeyDecide takes over as Select, and the other buttons are left alone.
        press.key(5, false, 900);
        press.update(4, -1, 900 + ms(2));
        pose = press.pose(4, 900 + ms(2), framesOf);
        CHECK(pose && pose->kind == Kind::Select && pose->held);
        CHECK(press.pose(5, 900 + ms(2), framesOf));
    }
    {
        PresenceMotion bar;
        CHECK(!bar.visible(0, 20, 20));
        // Coming plays In, then holds, with the time since it came running on for a loop.
        bar.update(true, 1000);
        auto pose = bar.pose(1000 + ms(5), 20, 20);
        CHECK(pose.phase == PresenceMotion::Phase::In && near(pose.frame, 5));
        pose = bar.pose(1000 + ms(50), 20, 20);
        CHECK(pose.phase == PresenceMotion::Phase::Shown && near(pose.shown, 50));
        CHECK(!bar.moving(1000 + ms(50), 20, 20, false));
        CHECK(bar.moving(1000 + ms(50), 20, 20, true));
        // Going plays Out and then it's gone.
        bar.update(false, 2000);
        pose = bar.pose(2000 + ms(10), 20, 20);
        CHECK(pose.phase == PresenceMotion::Phase::Out && near(pose.frame, 10));
        CHECK(bar.visible(2000 + ms(19), 20, 20));
        CHECK(!bar.visible(2000 + ms(20), 20, 20));
        CHECK(!bar.moving(2000 + ms(40), 20, 20, true));
    }
    {
        // The first draw puts it where it is with no In.
        PresenceMotion bar;
        bar.update(true, 0, true);
        CHECK(bar.pose(1, 20, 20).phase == PresenceMotion::Phase::Shown);
        PresenceMotion none;
        none.update(false, 0, true);
        CHECK(!none.visible(1, 20, 20));
    }
    {
        // The loading controls: 5 frames each way, from where they are when it turns around.
        LoadingMotion load;
        constexpr double kFrame = 1000.0 / 60;
        load.step(false, 0, true);
        CHECK(near(load.toggle(), 5) && near(load.bar(), 0) && !load.moving(false));
        load.step(true, 1000, true);
        CHECK(load.moving(true) && near(load.toggle(), 5) && near(load.bar(), 0));
        load.step(true, 1000 + 2 * kFrame, true);
        CHECK(near(load.toggle(), 3) && near(load.bar(), 2));
        // The load ends 2 frames in: it turns back from there, not from the start.
        load.step(false, 1000 + 3 * kFrame, true);
        CHECK(near(load.toggle(), 4) && near(load.bar(), 1));
        load.step(false, 1000 + 8 * kFrame, true);
        CHECK(near(load.toggle(), 5) && near(load.bar(), 0) && !load.moving(false));
        // Past 5 frames of loading both are at their ends and rest there.
        load.step(true, 2000, true);
        load.step(true, 2000 + 5 * kFrame, true);
        CHECK(near(load.toggle(), 0) && near(load.bar(), 5) && !load.moving(true));
        // The idle time before a load ends isn't counted, and a long gap mid-move lands at the end, never past it.
        load.step(false, 90000, true);
        CHECK(near(load.toggle(), 0) && near(load.bar(), 5) && load.moving(false));
        load.step(false, 190000, true);
        CHECK(near(load.toggle(), 5) && near(load.bar(), 0) && !load.moving(false));
        // Off, they're at their ends the moment the load changes. The first call starts at rest.
        LoadingMotion snapped;
        snapped.step(false, 0, false);
        snapped.step(true, 1, false);
        CHECK(near(snapped.toggle(), 0) && near(snapped.bar(), 5) && !snapped.moving(true));
        LoadingMotion fresh;
        fresh.step(true, 0, true);
        CHECK(near(fresh.toggle(), 0) && near(fresh.bar(), 5));
    }
    if (failures) {
        std::printf("%d failed\n", failures);
        return 1;
    }
    std::printf("state-motion-test: ok\n");
    return 0;
}
