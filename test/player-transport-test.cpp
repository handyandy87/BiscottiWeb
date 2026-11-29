// Mac checks for PlayerTransport.h: which of previous, back, on and next show for a video, where
// they sit with the bar at either edge, where a skip lands, the page's marked lists and the media
// session handlers previous and next go to, and a Wii Remote's place on the TV in the bar's pixels.
//   player-transport-test

#include "PlayerTransport.h"

#include <cstdio>

using namespace BiscottiWeb::PlayerTransport;

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    printf("%s %s\n", ok ? "  ok  " : "  FAIL", what);
    if (!ok)
        ++failures;
}

Biscotti::MediaElement video(uint64_t id, const char* list = "")
{
    Biscotti::MediaElement element;
    element.id = id;
    element.video = true;
    element.duration = 100;
    element.currentTime = 50;
    element.playlist = list;
    return element;
}

void shownButtons()
{
    printf("shown\n");
    auto alone = video(1);
    std::vector<Biscotti::MediaElement> page { alone };
    auto row = shown(alone, page);
    check(row.button[1] && row.button[2] && !row.button[0] && !row.button[3], "a lone video gets the skips only");
    alone.duration = INFINITY;
    check(!shown(alone, { alone }).any(), "live gets none");
    alone.duration = NAN;
    alone.sessionNext = true;
    row = shown(alone, { alone });
    check(row.button[3] && !row.button[0] && !row.button[1], "a nexttrack handler gives next, with no length yet no skips");

    std::vector<Biscotti::MediaElement> list { video(5, "songs"), video(3, "songs"), video(9, "other"), video(7, "songs") };
    check(shown(list[1], list).button[3] && !shown(list[1], list).button[0], "the first of a list has next, not previous");
    check(shown(list[3], list).button[0] && !shown(list[3], list).button[3], "the last has previous, not next");
    check(!shown(list[2], list).button[0] && !shown(list[2], list).button[3], "one alone in its list has neither");
    check(shoulderButton(shown(list[1], list), true) == 3 && shoulderButton(shown(list[1], list), false) == -1, "ZR is next on the first of a list, ZL has nothing");
    check(shoulderButton(shown(list[3], list), false) == 0 && shoulderButton(shown(list[3], list), true) == -1, "ZL is previous on the last, ZR has nothing");
    check(shoulderButton(shown(list[2], list), false) == -1 && shoulderButton(shown(list[2], list), true) == -1 && shoulderButton(row, true) == 3,
        "a video alone leaves both to the page, a nexttrack handler gives ZR");
}

void boxes()
{
    printf("boxes\n");
    Shown all;
    for (auto& on : all.button)
        on = true;
    check(buttonAt(all, false, 10, 400) == 0 && buttonAt(all, false, 90, 400) == 1 && buttonAt(all, false, 300, 420) == 3, "along the bottom, left to right");
    check(buttonAt(all, false, 78, 400) == -1, "the gap between is none");
    check(buttonAt(all, true, 10, 60) == 0 && buttonAt(all, true, 10, 400) == -1, "at the top they sit under the bar");
    check(box(Button::Next, false).x + kWidth < 778, "clear of CC at the right end");
    Shown skips;
    skips.button[1] = skips.button[2] = true;
    check(buttonAt(skips, false, 10, 400) == -1, "a hidden button takes no touch");
}

void skips()
{
    printf("skips\n");
    auto element = video(1);
    check(skipTarget(element, -kSkip) == 40 && skipTarget(element, kSkip) == 60, "10 s each way");
    element.currentTime = 4;
    check(skipTarget(element, -kSkip) == 0, "not before the start");
    element.currentTime = 95;
    check(skipTarget(element, kSkip) == 100, "not past the end");
}

void steps()
{
    printf("steps\n");
    std::vector<Biscotti::MediaElement> list { video(5, "songs"), video(3, "songs"), video(7, "songs") };
    check(step(list[0], list, 1).element == 7 && step(list[0], list, -1).element == 3, "the list goes by the order the elements were made");
    check(step(list[2], list, 1).element == 0 && !step(list[2], list, 1).session, "past the end is nothing");
    auto session = list[0];
    session.sessionNext = true;
    auto next = step(session, list, 1);
    check(next.session && next.element == 0, "a nexttrack handler wins over the list");
    check(!step(session, list, -1).session && step(session, list, -1).element == 3, "previous still takes the list with no handler for it");
}

void sessionSeeks()
{
    printf("session seeks\n");
    auto element = video(1);
    check(!skipsBySession(element, -10) && !skipsBySession(element, 10) && !clickSeeksBySession(element), "no handler, no routing");
    element.sessionSeekBack = true;
    check(skipsBySession(element, -10) && !skipsBySession(element, 10), "seekbackward takes the back skip only");
    element.sessionSeekForward = true;
    check(skipsBySession(element, 10), "seekforward takes the skip on");
    element.sessionSeekTo = true;
    check(clickSeeksBySession(element), "seekto takes a tap on the timeline");
    element.duration = INFINITY;
    check(!clickSeeksBySession(element), "but not on media that doesn't seek");
}

void pointer()
{
    printf("pointer\n");
    double x, y;
    fromTv(0.5, 0.95, x, y);
    check(x == 427 && y == 456, "the TV's middle bottom is the bar's knob row");
}

} // namespace

int main()
{
    shownButtons();
    boxes();
    skips();
    steps();
    sessionSeeks();
    pointer();
    printf("%s\n", failures ? "player-transport-test: FAILED" : "player-transport-test: all passed");
    return failures ? 1 : 0;
}
