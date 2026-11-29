// MiiMotion.h's MiiTransition: the Mii's move from the toolbar to the open book over ReadBookMark's
// 35 frames, the loop in the book, and the move back over CloseBookMark's 25.

#include "../src/MiiMotion.h"

#include <cmath>
#include <cstdio>
#include <string>

using namespace BiscottiWeb;

namespace {

int failures = 0;

void check(bool ok, const std::string& what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what.c_str());
        ++failures;
    }
}

bool near(float a, float b, float within = 0.01f)
{
    return std::fabs(a - b) <= within;
}

// Milliseconds at a frame count after a clip starts at 5 s.
double at(double frames)
{
    return 5000 + frames * 1000 / 60;
}

} // namespace

int main()
{
    // Before the book has opened the Mii is on the toolbar, swaying and hopping as miiPose has it.
    MiiTransition move;
    MiiForm still = move.form(1234, 0);
    check(still.rise == 0 && still.size == 0 && still.open == 0, "starts on the toolbar");
    check(near(still.pose.angle, miiPose(1234, 0).angle) && near(still.pose.lift, miiPose(1234, 0).lift), "the toolbar Mii sways as it did");
    check(near(move.form(1234, 1200).pose.lift, miiPose(1234, 1200).lift), "and hops");
    check(!move.moving(1234) && !move.idling(1234), "nothing is moving");

    move.open(at(0));
    check(move.moving(at(0)) && move.moving(at(34)) && !move.moving(at(35.01)), "the move to the book takes 35 frames");
    MiiForm first = move.form(at(0), 0);
    check(near(first.rise, 0) && near(first.size, 0) && near(first.open, 0), "it starts where the toolbar has it");
    // The head springs past the book's height before it settles.
    float highest = 0;
    for (int frame = 0; frame <= 35; ++frame)
        highest = std::max(highest, move.form(at(frame), 0).rise);
    check(highest > 2.2f && highest < 2.4f, "the head springs up past the book's height: " + std::to_string(highest));
    check(near(move.form(at(4), 0).rise, 2.23f) && near(move.form(at(5), 0).rise, 2.27f, 0.02f), "the rise follows the clip");
    check(near(move.form(at(18), 0).rise, 1) && near(move.form(at(34), 0).rise, 1), "it settles at the book's height");
    float lastSize = 0;
    bool grows = true;
    for (int frame = 0; frame <= 35; ++frame) {
        float size = move.form(at(frame), 0).size;
        grows = grows && size >= lastSize;
        lastSize = size;
    }
    check(grows && near(lastSize, 1), "the picture grows to the book's size and never shrinks on the way");
    check(near(move.form(at(2), 0).open, 0) && near(move.form(at(16), 0).open, 1), "the book unfolds as the head settles");
    check(move.form(at(4), 0).pose.angle < -3, "the head leans back as it springs");

    // Then it repeats WaitBookMark's 200 frames, in the book's form, and never stops.
    check(move.idling(at(35.01)) && move.idling(at(100000)), "it idles from frame 35 on");
    MiiForm idle = move.form(at(35), 0);
    check(near(idle.rise, 1) && near(idle.size, 1) && near(idle.open, 1), "the idle Mii is in the book's form");
    float least = 100, most = -100;
    for (int frame = 35; frame < 235; ++frame) {
        MiiForm form = move.form(at(frame), 0);
        least = std::min(least, form.pose.angle);
        most = std::max(most, form.pose.angle);
        check(near(form.rise, 1) && near(form.open, 1), "the idle Mii holds the book open at frame " + std::to_string(frame));
    }
    check(most - least > 5, "the idle Mii sways");
    check(near(move.form(at(35 + 7), 0).pose.angle, move.form(at(35 + 207), 0).pose.angle, 0.001f), "the loop is 200 frames");
    // No jump from the clip to the loop.
    check(near(move.form(at(34.99), 0).pose.angle, move.form(at(35), 0).pose.angle, 0.1f), "the clip runs into the loop");

    // Closing takes 25 frames, dipping below the toolbar's height without leaving the screen.
    move.close(at(1000));
    check(move.moving(at(1000)) && move.moving(at(1024)) && !move.moving(at(1025.01)), "the move back takes 25 frames");
    float lowest = 100;
    for (int frame = 0; frame <= 25; ++frame)
        lowest = std::min(lowest, move.form(at(1000 + frame), 0).rise);
    check(near(lowest, kMiiLowestRise), "the head dips only so far");
    MiiForm shutAgain = move.form(at(1025), 0);
    check(near(shutAgain.rise, 0, 0.1f) && near(shutAgain.size, 0) && near(shutAgain.open, 0), "it ends on the toolbar");
    check(near(move.form(at(1025), 0).pose.angle, 0, 0.1f), "with no lean left over");
    check(near(move.form(at(1500), 0).pose.angle, miiPose(at(1500), 0).angle), "then it sways as before");

    // A clip that starts while another runs picks up from where the Mii is.
    MiiTransition cut;
    cut.open(at(0));
    MiiForm midway = cut.form(at(10), 0);
    cut.close(at(10));
    MiiForm turned = cut.form(at(10), 0);
    check(near(turned.rise, midway.rise, 0.01f) && near(turned.size, midway.size, 0.01f) && near(turned.open, midway.open, 0.01f),
        "closing mid-move starts from where the Mii is");
    cut.open(at(30));
    MiiForm again = cut.form(at(30), 0);
    MiiForm before = cut.form(at(29.99), 0);
    check(near(again.rise, before.rise, 0.3f), "opening mid-close doesn't jump");
    check(!cut.idling(at(30)) && cut.moving(at(30)), "and moves");

    // The first, long opening is the same move slowed to ReadBookMarkFirst's 77 frames.
    MiiTransition slow;
    slow.open(at(0), true);
    check(slow.moving(at(76)) && !slow.moving(at(77.01)), "the long way takes 77 frames");
    check(near(slow.form(at(77 * 4.0 / 35), 0).rise, 2.23f), "the long way is the same rise, slowed");
    check(near(slow.form(at(77.0 * 18 / 35), 0).rise, 1, 0.01f), "the long way settles in proportion");

    if (failures)
        return 1;
    std::printf("mii-motion-test: ok\n");
    return 0;
}
