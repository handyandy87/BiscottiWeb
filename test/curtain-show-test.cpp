// Mac checks of CurtainShowModel.h: when the spotlights move, when the drapes open and the stars fly,
// and when it's over, and the show's run on a fake clock with X going up and down the way
// Session::step feeds it: press, hold, release, an early release, a press during the show, a release
// after it ended, and HOME in the middle.
#include "../src/CurtainShowModel.h"
#include "../src/Stock.h"

#include <cmath>
#include <cstdio>
#include <string>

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

static void model()
{
    CurtainShowModel show;
    using M = CurtainShowModel::Move;
    CHECK(!show.pose(-1).active && !show.pose(-1, 10).active);
    // 20 frames to swing in, then the lights sweep for as long as X is down.
    auto start = show.pose(0);
    CHECK(start.active && !start.open && start.move == M::StartToWait && near(start.moveFrame, 0) && near(start.fade, 0));
    CHECK(start.stars < 0);
    CHECK(near(show.pose(10).fade, 10) && near(show.pose(10).moveFrame, 10));
    CHECK(near(show.pose(20).fade, 20) && show.pose(20).move == M::Wait && near(show.pose(20).moveFrame, 0));
    CHECK(show.pose(50).move == M::Wait && near(show.pose(50).moveFrame, 30));
    // Move_Wait is 250 frames and repeats, so a long hold sweeps on and never opens.
    CHECK(near(show.pose(270).moveFrame, 0) && near(show.pose(1000020).moveFrame, std::fmod(1000000.0, 250)));
    auto held = show.pose(100000);
    CHECK(held.active && !held.open && held.stars < 0 && near(held.fade, 20) && held.move == M::Wait);

    // Released at frame 100: the hit, the drapes and the stars together, the lights turn to the middle
    // over 40 frames, go back to sweeping for 205 and fade over the last 20.
    CHECK(near(show.centerFrame(100), 100) && near(show.endFrame(100), 345));
    CHECK(!show.pose(99.5, 100).open && show.pose(99.5, 100).stars < 0 && show.pose(99.5, 100).move == M::Wait);
    auto hit = show.pose(100, 100);
    CHECK(hit.active && hit.open && near(hit.stars, 0) && hit.move == M::WaitToCenter && near(hit.moveFrame, 0));
    CHECK(near(show.pose(130, 100).moveFrame, 30) && near(show.pose(130, 100).stars, 30));
    CHECK(show.pose(140, 100).move == M::CenterToWait && near(show.pose(140, 100).moveFrame, 0));
    CHECK(show.pose(159, 100).stars >= 0 && show.pose(160, 100).stars < 0);
    CHECK(show.pose(200, 100).open);
    CHECK(near(show.pose(325, 100).fade, 20) && near(show.pose(335, 100).fade, 10) && near(show.pose(344, 100).fade, 1));
    CHECK(show.pose(344.5, 100).active && !show.pose(345, 100).active);
    // Released before the lights swung in: the drapes open at once and the lights finish swinging first.
    auto early = show.pose(5, 5);
    CHECK(early.open && near(early.stars, 0) && early.move == M::StartToWait && near(early.moveFrame, 5));
    CHECK(show.pose(19, 5).move == M::StartToWait && show.pose(20, 5).move == M::WaitToCenter && near(show.pose(20, 5).moveFrame, 0));
    CHECK(near(show.endFrame(5), 20 + 40 + 205));

    // The sweep repeats at the length of Move_Wait, so a longer sweep starts over.
    ShowFrames shorter;
    shorter.sweepLoop = 40;
    CHECK(near(CurtainShowModel(shorter).pose(70).moveFrame, 10));
    // Other frame counts move the turn and the end.
    ShowFrames longer;
    longer.toCenter = 50;
    longer.fromCenter = 100;
    CHECK(near(CurtainShowModel(longer).endFrame(100), 250));
    // The roll repeats from its second note: 300 ticks at 140 beats a minute, 48 ticks to the beat.
    CHECK(near(kDrumRollLoopMs, 2678.571));
}

// Session's dispatch of X on a clock of 60 steps a second.
struct Rig {
    CurtainButton button;
    CurtainShowRun run;
    bool closed { true };
    bool rolling { false };
    double now { 1000 };
    std::string events;

    void log(const char* event)
    {
        events += event;
        events += ' ';
    }

    // Runs seconds with X as held, a step every 1/60 s.
    void run_for(double seconds, bool held, bool show = true)
    {
        int steps = static_cast<int>(std::lround(seconds * 60));
        for (int step = 0; step < steps; ++step) {
            now += CurtainShowRun::kFrameMs;
            using A = CurtainButton::Action;
            switch (button.step(held, closed, 1, show)) {
            case A::None:
                break;
            case A::Close:
                if (run.active()) {
                    stopRoll("cut");
                    run.cancel();
                    log("cut");
                }
                closed = true;
                log("close");
                break;
            case A::Open:
                closed = false;
                log("open");
                break;
            case A::ShowStart:
                run.start(now);
                rolling = true;
                log("roll");
                break;
            case A::ShowHit:
                if (run.release(now)) {
                    stopRoll("hit");
                    closed = false;
                    log("hit");
                } else {
                    closed = false;
                    log("open");
                }
                break;
            }
            if (run.active() && run.step(now))
                log("over");
        }
    }

    void stopRoll(const char*) { rolling = false; }

    // The GamePad goes away: X's release won't be seen.
    void home()
    {
        button.cancel();
        if (run.phase() == CurtainShowRun::Phase::Rolling) {
            stopRoll("home");
            run.cancel();
            log("home");
        }
    }
};

static void flow()
{
    {
        // Closed, X held 3 s, then released: the roll starts at once (the 20th frame) and goes on
        // while X is down, the release is the hit and opens, the show ends 4.1 s after.
        Rig rig;
        rig.run_for(0.2, true);
        CHECK(rig.events == "");
        rig.run_for(0.2, true);
        CHECK(rig.events == "roll " && rig.rolling && rig.closed);
        rig.run_for(3, true);
        CHECK(rig.events == "roll " && rig.rolling && rig.closed && rig.run.phase() == CurtainShowRun::Phase::Rolling);
        CHECK(rig.run.pose(rig.now).active && !rig.run.pose(rig.now).open);
        rig.run_for(1 / 60.0, false);
        CHECK(rig.events == "roll hit " && !rig.rolling && !rig.closed && rig.run.phase() == CurtainShowRun::Phase::Open);
        CHECK(rig.run.pose(rig.now).open && rig.run.pose(rig.now).stars >= 0);
        rig.run_for(3.9, false);
        CHECK(rig.run.active());
        rig.run_for(0.4, false);
        CHECK(rig.events == "roll hit over " && !rig.run.active());
        // The release after the show has ended does nothing: X up again, nothing on the TV.
        rig.run_for(1, false);
        CHECK(rig.events == "roll hit over ");
    }
    {
        // A hold of 10 s keeps rolling the whole time and never opens by itself.
        Rig rig;
        rig.run_for(10, true);
        CHECK(rig.events == "roll " && rig.closed && rig.rolling);
        rig.run_for(0.1, false);
        CHECK(rig.events == "roll hit " && !rig.closed);
    }
    {
        // An early release, before the 20 frames: a plain open, no roll, no show.
        Rig rig;
        rig.run_for(0.25, true);
        rig.run_for(0.1, false);
        CHECK(rig.events == "open " && !rig.closed && !rig.run.active() && !rig.rolling);
    }
    {
        // A release the frame after the roll started: the hit comes with it, the lights still swing in.
        Rig rig;
        rig.run_for(21 / 60.0, true);
        CHECK(rig.events == "roll ");
        rig.run_for(1 / 60.0, false);
        CHECK(rig.events == "roll hit " && !rig.closed);
        CHECK(rig.run.pose(rig.now).open);
    }
    {
        // X pressed during the show closes the curtain and cuts the show off, then the next
        // hold starts one again.
        Rig rig;
        rig.run_for(1, true);
        rig.run_for(0.1, false);
        rig.run_for(1, false);
        CHECK(rig.run.phase() == CurtainShowRun::Phase::Open && !rig.closed);
        rig.run_for(0.2, true);
        CHECK(rig.events == "roll hit cut close " && rig.closed && !rig.run.active() && !rig.rolling);
        // That press closed it, so its hold starts no show.
        rig.run_for(2, true);
        rig.run_for(0.1, false);
        CHECK(rig.events == "roll hit cut close " && rig.closed);
        rig.run_for(1, true);
        CHECK(rig.events == "roll hit cut close roll " && rig.rolling);
    }
    {
        // HOME in the middle of the roll: the roll and the show stop, the curtain stays closed, and
        // the release that comes later opens nothing.
        Rig rig;
        rig.run_for(2, true);
        CHECK(rig.rolling);
        rig.home();
        CHECK(rig.events == "roll home " && !rig.rolling && !rig.run.active() && rig.closed);
        rig.run_for(1, false);
        CHECK(rig.events == "roll home " && rig.closed);
        // The next hold works as ever.
        rig.run_for(1, true);
        rig.run_for(0.1, false);
        CHECK(rig.events == "roll home roll hit " && !rig.closed);
    }
    {
        // HOME after the hit leaves the rest of the show to its clock.
        Rig rig;
        rig.run_for(1, true);
        rig.run_for(0.1, false);
        rig.home();
        CHECK(rig.run.phase() == CurtainShowRun::Phase::Open);
        rig.run_for(5, false);
        CHECK(rig.events == "roll hit over " && !rig.closed);
    }
    {
        // With the show off, a long hold is a plain open on the release and nothing rolls.
        Rig rig;
        rig.run_for(2, true, false);
        CHECK(rig.events == "" && !rig.rolling);
        rig.run_for(0.1, false, false);
        CHECK(rig.events == "open " && !rig.closed && !rig.run.active());
    }
}

int main()
{
    model();
    flow();
    if (failures)
        std::printf("%d failed\n", failures);
    else
        std::printf("curtain-show-test: ok\n");
    return failures ? 1 : 0;
}
