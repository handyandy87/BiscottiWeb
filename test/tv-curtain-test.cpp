// The TV's curtain over a whole run of X: open at start, closed, open, closed again and open again,
// closed and opened before the slide ends, and the other start with it already closed. Each frame is
// what Shell::draw does with the curtain: set() on a change of state, pose() while it animates, then
// emitTv(). Checks that the drapes draw while closed and on the move, and that once it's open the
// animation has stopped and nothing is left on the TV.
//   tv-curtain-test
#include "StockMessages.h"

#include "TvCurtain.h"

#include "Effect.h"
#include "SpotLight.h"

#include <cstdio>
#include <vector>

using namespace BiscottiWeb;

namespace L = browser_ui::SpotLight;
namespace E = browser_ui::Effect;

// CurtainShowModel.h's default frame counts are the layouts'.
template <typename T>
constexpr int framesIn(const T& layout, int animation)
{
    return layout.animations[animation].frames;
}
static_assert(framesIn(L::kLayout, L::Anim_Transparency_In) == ShowFrames { }.fadeIn);
static_assert(framesIn(L::kLayout, L::Anim_Move_StartToWait) == ShowFrames { }.swingIn);
static_assert(framesIn(L::kLayout, L::Anim_Move_Wait) == ShowFrames { }.sweepLoop);
static_assert(framesIn(L::kLayout, L::Anim_Move_WaitToCenter) == ShowFrames { }.toCenter);
static_assert(framesIn(L::kLayout, L::Anim_Move_CenterToWait) == ShowFrames { }.fromCenter);
static_assert(framesIn(E::kLayout, E::Anim_Effect) == ShowFrames { }.stars);

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

// A frame of the shell's loop at 30 a second.
struct Run {
    TvCurtain curtain;
    double now { 1000 };
    bool closed { false };
    bool drawnClosed { false };
    // The quads of the last frame's TV layer, and the GamePad's.
    size_t tv { 0 };
    size_t gamePad { 0 };

    void want(bool state, bool atRest = false)
    {
        closed = state;
        frame(atRest);
    }

    void frame(bool atRest = false)
    {
        if (closed != drawnClosed)
            curtain.set(closed, now, atRest);
        drawnClosed = closed;
        if (curtain.animating())
            curtain.pose(now);
        std::vector<Quad> quads;
        curtain.emitTv(quads, 640, 360);
        tv = quads.size();
        quads.clear();
        curtain.emitGamePad(quads);
        gamePad = quads.size();
        now += 1000.0 / 30;
    }

    // Frames until the animation stops, up to a limit, -1 if it didn't.
    int settle(int limit = 600)
    {
        for (int at = 0; at < limit; ++at) {
            if (!curtain.animating())
                return at;
            frame();
        }
        return -1;
    }

    // Plays for the seconds the closed drapes sway.
    void sway(double seconds)
    {
        for (int at = 0; at < seconds * 30; ++at)
            frame();
    }
};

static void opensFully(Run& run, const char* what)
{
    run.want(false);
    int frames = run.settle();
    std::printf("%s: opened in %d frames\n", what, frames);
    CHECK(frames > 0);
    CHECK(!run.curtain.animating());
    CHECK(!run.curtain.closed());
    // The frame the animation stops on leaves nothing on the TV or the GamePad.
    CHECK(run.tv == 0);
    CHECK(run.gamePad == 0);
}

static void closes(Run& run, const char* what)
{
    run.want(true);
    CHECK(run.curtain.animating());
    CHECK(run.tv > 0);
    run.sway(3);
    CHECK(run.curtain.animating());
    CHECK(run.curtain.closed());
    CHECK(run.tv > 0);
    std::printf("%s: closed, %zu quads on the TV\n", what, run.tv);
}

int main()
{
    if (!loadStockMessages())
        return 0;
    // The page on the TV at start: no curtain, nothing drawn.
    {
        Run run;
        run.frame();
        CHECK(!run.curtain.animating());
        CHECK(run.tv == 0 && run.gamePad == 0);
        closes(run, "open at start, X");
        opensFully(run, "X again");
        closes(run, "X a third time");
        opensFully(run, "X a fourth time");
        closes(run, "X a fifth time");
        // Opened and closed again before the slide is done, then opened.
        run.want(false);
        for (int at = 0; at < 5; ++at)
            run.frame();
        CHECK(run.tv > 0);
        run.want(true);
        run.sway(1);
        CHECK(run.tv > 0);
        run.want(false);
        for (int at = 0; at < 4; ++at)
            run.frame();
        run.want(true);
        run.want(false);
        int frames = run.settle();
        CHECK(frames > 0);
        CHECK(run.tv == 0 && run.gamePad == 0);
        CHECK(!run.curtain.animating());
        // And it still closes after that.
        closes(run, "after the interrupted ones");
    }
    // The start with the curtain shut and the drapes at rest.
    {
        Run run;
        run.want(true, true);
        run.sway(2);
        CHECK(run.curtain.closed() && run.tv > 0);
        CHECK(run.gamePad == 0);
        opensFully(run, "closed at start, X");
        closes(run, "closed again");
        opensFully(run, "opened again");
    }
    // Closed from the first frame and opened at once, before any sway.
    {
        Run run;
        run.want(true, true);
        opensFully(run, "closed at start, opened on the next frame");
    }
    if (failures)
        std::printf("%d failed\n", failures);
    else
        std::printf("tv curtain: ok\n");
    return failures ? 1 : 0;
}
