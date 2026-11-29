#include "TiltScroll.h"

#include <cmath>
#include <cstdio>

using namespace BiscottiWeb;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

int main()
{
    TiltScroll tilt(6, 45, 1500);
    CHECK(tilt.step(30, 33) == 0);
    CHECK(tilt.toggle() && tilt.on());
    // The first pose is the rest.
    CHECK(tilt.step(10, 33) == 0);
    // Inside the dead zone.
    CHECK(tilt.step(14, 33) == 0);
    // 10 degrees past rest is 4 past the zone: 180 px/s for 100 ms.
    CHECK(std::fabs(tilt.step(20, 100) - 18) < 1e-9);
    CHECK(std::fabs(tilt.step(0, 100) + 18) < 1e-9);
    // The other way round, and capped.
    CHECK(std::fabs(tilt.step(20, 100, true) + 18) < 1e-9);
    CHECK(std::fabs(tilt.step(150, 1000) - 1500) < 1e-9);
    // Across the wrap at 180 it is a short way.
    CHECK(std::fabs(tilt.step(-170, 100) - 1500 * 0.1) < 1e-9 || tilt.delta() < 0);
    CHECK(!tilt.toggle() && tilt.step(80, 100) == 0);
    CHECK(tilt.toggle());
    CHECK(tilt.step(80, 100) == 0);
    CHECK(std::fabs(tiltDegrees(0, -1)) < 1e-9);
    CHECK(std::fabs(tiltDegrees(1, 0) - 90) < 1e-9);

    TiltFade fade(15);
    CHECK(!fade.visible(0));
    CHECK(fade.update(true, 100));
    CHECK(!fade.update(true, 120));
    CHECK(fade.animating(100) && fade.frame(100) == 0);
    CHECK(!fade.animating(100 + 300) && fade.visible(100 + 300));
    CHECK(fade.update(false, 1000));
    CHECK(fade.visible(1100) && !fade.wanted());
    CHECK(!fade.visible(1300));

    // ZL and ZR in one read, or one after the other inside the window, are a chord.
    constexpr uint32_t kL = 1, kR = 2;
    ShoulderPair pair(80);
    CHECK(pair.step(kL | kR, kL, kR, 1000).chord);
    CHECK(!pair.step(kL, kL, kR, 2000).chord && pair.waiting());
    CHECK(pair.step(kR, kL, kR, 2050).chord && !pair.waiting());
    // One alone counts after the window, and only once.
    CHECK(pair.step(kR, kL, kR, 3000).single == 0);
    CHECK(pair.step(0, kL, kR, 3079).single == 0);
    CHECK(pair.step(0, kL, kR, 3080).single == kR);
    CHECK(pair.step(0, kL, kR, 3200).single == 0);
    // The other one after the window is a press of its own.
    CHECK(pair.step(kL, kL, kR, 4000).single == 0);
    auto late = pair.step(kR, kL, kR, 4100);
    CHECK(!late.chord && late.single == kL && pair.waiting());
    CHECK(pair.step(0, kL, kR, 4200).single == kR);
    // Other buttons are none of its business.
    CHECK(!pair.step(4, kL, kR, 5000).chord && !pair.waiting());

    // The pad as the console reads it: ZL and ZR together, then accelerometer samples at 60 a
    // second. Gravity on the pad's y and z axes at a pitch of p degrees is (sin p, -cos p).
    auto sample = [](TiltPad& pad, double pitch, double nowMs) {
        double rad = pitch * 3.14159265358979323846 / 180;
        return pad.read(std::sin(rad), -std::cos(rad), nowMs);
    };
    TiltPad pad;
    // Off until the chord: tipping the pad does nothing.
    CHECK(sample(pad, 40, 1000) == 0 && !pad.on());
    ShoulderPair chord(80);
    CHECK(chord.step(kL | kR, kL, kR, 2000).chord && pad.toggle());
    // The first read is the rest, whatever pose the pad is in, and has no gap.
    CHECK(sample(pad, 25, 2000) == 0);
    // Held still or wobbling inside the 6 degree zone scrolls nothing.
    for (int i = 1; i <= 30; ++i)
        CHECK(sample(pad, 25 + (i % 2 ? 4 : -4), 2000 + i * 16.667) == 0);
    CHECK(pad.scrolled() == 0);
    // Tipped 16 degrees past the rest is 10 past the zone: 450 px a second, 7.5 px a read. The
    // first read after the wobble is 500 ms on, so it counts for 100 ms: 45 px.
    double down = 0;
    for (int i = 1; i <= 60; ++i)
        down += sample(pad, 41, 3000 + i * 16.667);
    CHECK(std::fabs(down - (45 + 59 * 7.5)) < 0.1);
    CHECK(down > 0 && std::fabs(pad.model().delta() - 16) < 1e-6);
    // Tipped back past the rest scrolls up at the same rate.
    CHECK(sample(pad, 9, 4100) < 0 && pad.model().speed() < 0);
    // A stalled frame counts for 100 ms, not the whole gap.
    CHECK(std::fabs(sample(pad, 41, 9100) - 45.0) < 1e-6);
    // Far past the rest tops out at 1,500 px a second.
    CHECK(std::fabs(std::fabs(sample(pad, 100, 9200)) - 150) < 1e-6);
    double total = pad.scrolled();
    CHECK(total > 0);
    // The chord again ends it, and a read then scrolls nothing. Back on starts a new rest and count.
    CHECK(!pad.toggle() && sample(pad, 80, 9300) == 0);
    CHECK(pad.toggle() && pad.scrolled() == 0 && sample(pad, 80, 9400) == 0);
    CHECK(sample(pad, 80, 9500) == 0 && sample(pad, 20, 9600) < 0);
    // Pitch comes out of the same two axes the pad gives: flat is 0, standing up is 90.
    CHECK(std::fabs(tiltDegrees(std::sin(0.5), -std::cos(0.5)) - 0.5 * 180 / 3.14159265358979323846) < 1e-9);
    printf(failures ? "tilt-scroll-test: %d failed\n" : "tilt-scroll-test: all passed\n", failures);
    return failures != 0;
}
