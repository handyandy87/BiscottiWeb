// Mac checks of InputEdges.h.
#include "../src/InputEdges.h"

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

static void remoteEdges()
{
    constexpr uint32_t kUp = 1, kB = 2;
    RemoteEdges remote;
    remote.begin();
    remote.press(kUp);
    CHECK(remote.held() == kUp);
    CHECK(remote.trigger() == kUp);
    CHECK(remote.release() == 0);
    // Held: no trigger again, no release.
    remote.begin();
    CHECK(remote.held() == kUp);
    CHECK(remote.trigger() == 0);
    CHECK(remote.release() == 0);
    // A second press of a held button isn't a new edge.
    remote.press(kUp);
    CHECK(remote.trigger() == 0);
    remote.begin();
    remote.release(kUp);
    CHECK(remote.held() == 0);
    CHECK(remote.release() == kUp);
    CHECK(remote.trigger() == 0);
    // A release with nothing held makes no edge.
    remote.begin();
    remote.release(kB);
    CHECK(remote.release() == 0);
    // A tap inside one read has both edges and holds nothing.
    remote.begin();
    remote.press(kB);
    remote.release(kB);
    CHECK(remote.trigger() == kB);
    CHECK(remote.release() == kB);
    CHECK(remote.held() == 0);
}

static void touchOwner()
{
    enum class Mode { Page, Dialog, Book };
    TouchOwner<Mode> owner;
    owner.begin(Mode::Book);
    CHECK(owner.owns(Mode::Book));
    CHECK(!owner.lose(Mode::Book));
    // A dialog comes up under the finger: the book lets go once.
    CHECK(!owner.owns(Mode::Dialog));
    CHECK(owner.lose(Mode::Dialog));
    CHECK(owner.mode() == Mode::Book);
    CHECK(!owner.lose(Mode::Dialog));
    // The dialog closes with the finger still down: the touch stays lost.
    CHECK(!owner.owns(Mode::Book));
    CHECK(!owner.lose(Mode::Book));
    // The next touch begins clean.
    owner.begin(Mode::Page);
    CHECK(owner.owns(Mode::Page));
    CHECK(owner.lose(Mode::Book));
    // The GamePad goes with the finger down: the page lets go once, and not again as a screen changes.
    owner.begin(Mode::Page);
    CHECK(owner.drop());
    CHECK(!owner.drop());
    CHECK(!owner.owns(Mode::Page));
    CHECK(!owner.lose(Mode::Dialog));
    // A touch the screen already let go of isn't let go of again.
    owner.begin(Mode::Book);
    CHECK(owner.lose(Mode::Dialog));
    CHECK(!owner.drop());
}

static void zoomReset()
{
    // A load of another address is a new document.
    CHECK(newDocument(true, "https://a.test/b", "https://a.test/a"));
    CHECK(newDocument(true, "https://a.test/a?x=2", "https://a.test/a?x=1"));
    // A fragment change is the same document, loading or not.
    CHECK(!newDocument(true, "https://a.test/a#top", "https://a.test/a"));
    CHECK(!newDocument(false, "https://a.test/a#top", "https://a.test/a"));
    // A pushState on a loaded page, as a map or a single page app does while you pan.
    CHECK(!newDocument(false, "https://a.test/map/@1,2,3z", "https://a.test/map/@1,2,2z"));
    // The same address reported again.
    CHECK(!newDocument(false, "https://a.test/a", "https://a.test/a"));
    CHECK(!newDocument(true, "https://a.test/a", "https://a.test/a"));
}

static void loginFill()
{
    CHECK(fillsSavedLogin(true, ""));
    CHECK(!fillsSavedLogin(true, "second.account"));
    CHECK(!fillsSavedLogin(true, " "));
    // No field to look at: the fill goes as it did.
    CHECK(fillsSavedLogin(false, ""));
}

static void loginPick()
{
    // The user's own tap on the field.
    LoginPick tapped;
    CHECK(tapped.reported(true));
    CHECK(!tapped.waiting());
    CHECK(!tapped.picked(true));

    // The page focused it: nothing until the user picks a field of that form, and then once.
    LoginPick byPage;
    CHECK(!byPage.reported(false));
    CHECK(!byPage.picked(false));
    CHECK(byPage.waiting());
    CHECK(byPage.picked(true));
    CHECK(!byPage.waiting());
    CHECK(!byPage.picked(true));

    // A new document's form, picked by the user, after one that never was.
    CHECK(!byPage.reported(false));
    CHECK(byPage.reported(true));
    CHECK(!byPage.picked(true));
}

static void dialogRun()
{
    DialogRun run;
    for (int i = 0; i < kDialogsPerScript; ++i)
        CHECK(run.shows(7));
    CHECK(!run.shows(7));
    CHECK(run.firstRefused());
    CHECK(!run.shows(7));
    CHECK(!run.firstRefused());
    // The loop got a turn, so the script returned.
    CHECK(run.shows(8));
}

static void padTouch()
{
    using Kind = PadTouchFold::Kind;
    PadTouchFold pad;
    // A touch that goes down, moves and lifts across reads.
    pad.begin();
    pad.event(Kind::Down, 10, 20);
    CHECK(pad.down() && pad.x() == 10 && pad.y() == 20);
    pad.begin();
    pad.event(Kind::Move, 30, 40);
    CHECK(pad.down() && pad.x() == 30);
    pad.begin();
    pad.event(Kind::Up, 30, 40, 1.5, 2.5);
    CHECK(!pad.down());
    CHECK(pad.speedX() == 1.5 && pad.speedY() == 2.5);
    // Down and up in one read: down for the read, up on the next.
    pad.begin();
    pad.event(Kind::Down, 5, 6);
    pad.event(Kind::Up, 5, 6);
    CHECK(pad.down() && pad.x() == 5);
    pad.begin();
    CHECK(!pad.down());
    // Up and then Down in one read, with the finger down before it: the lift shows, and the second
    // touch is down on the next read.
    pad.begin();
    pad.event(Kind::Down, 1, 1);
    pad.begin();
    pad.event(Kind::Up, 1, 1);
    pad.event(Kind::Down, 70, 80);
    CHECK(!pad.down());
    pad.begin();
    CHECK(pad.down() && pad.x() == 70 && pad.y() == 80);
    // And the moves after it go on from there.
    pad.event(Kind::Move, 71, 81);
    CHECK(pad.down() && pad.x() == 71);
    pad.begin();
    pad.event(Kind::Up, 71, 81);
    CHECK(!pad.down());
    // Down, up, down in one read from nothing: the first shows, lifts, and the second follows.
    pad.begin();
    pad.event(Kind::Down, 2, 2);
    pad.event(Kind::Up, 2, 2);
    pad.event(Kind::Down, 9, 9);
    CHECK(pad.down() && pad.x() == 2);
    pad.begin();
    CHECK(!pad.down());
    pad.begin();
    CHECK(pad.down() && pad.x() == 9);
    pad.begin();
    pad.event(Kind::Up, 9, 9);
    // A tap that begins and ends after a lift in one read isn't lost: the lift shows, then the tap
    // is down for a frame and lifts on the next, with no stuck touch.
    pad.begin();
    pad.event(Kind::Down, 3, 3);
    pad.begin();
    pad.event(Kind::Up, 3, 3);
    pad.event(Kind::Down, 4, 4);
    pad.event(Kind::Up, 4, 4);
    CHECK(!pad.down());
    pad.begin();
    CHECK(pad.down() && pad.x() == 4);
    pad.begin();
    CHECK(!pad.down());
    pad.begin();
    CHECK(!pad.down());
    // Two quick taps in one read from nothing: down, up, down, up over four frames.
    pad.begin();
    pad.event(Kind::Down, 5, 5);
    pad.event(Kind::Up, 5, 5);
    pad.event(Kind::Down, 6, 6);
    pad.event(Kind::Up, 6, 6);
    CHECK(pad.down() && pad.x() == 5);
    pad.begin();
    CHECK(!pad.down());
    pad.begin();
    CHECK(pad.down() && pad.x() == 6);
    pad.begin();
    CHECK(!pad.down());
    // A third touch in the frame the second shows waits behind the second's lift.
    pad.begin();
    pad.event(Kind::Down, 1, 1);
    pad.begin();
    pad.event(Kind::Up, 1, 1);
    pad.event(Kind::Down, 2, 2);
    pad.event(Kind::Up, 2, 2);
    pad.begin();
    pad.event(Kind::Down, 7, 7);
    CHECK(pad.down() && pad.x() == 2);
    pad.begin();
    CHECK(!pad.down());
    pad.begin();
    CHECK(pad.down() && pad.x() == 7);
    pad.event(Kind::Up, 7, 7);
    pad.begin();
    CHECK(!pad.down());
}

static void frameWithoutPad()
{
    // The curtain takes the GamePad's X, and a Pro Controller's X still opens the address field.
    {
        constexpr uint32_t kX = 0x8, kA = 0x1;
        CHECK(pressedPastCurtain(kX | kA, 0, kX) == kA);
        CHECK(pressedPastCurtain(kX | kA, kX, kX) == (kX | kA));
        CHECK(pressedPastCurtain(kA, kX | kA, kX) == kA);
    }
    CHECK(inputFrame(true, 0, false));
    CHECK(inputFrame(true, 0, true));
    CHECK(!inputFrame(false, 0, false));
    {
        // A GamePad gone with a finger down drops the touch, so the remotes' buttons run, and the
        // lift it queued finds nothing down when it's back.
        using Kind = PadTouchFold::Kind;
        PadTouchFold pad;
        pad.begin();
        pad.event(Kind::Down, 10, 20);
        CHECK(!inputFrame(false, 0x8000, pad.down()));
        pad.cancel();
        CHECK(!pad.down());
        CHECK(inputFrame(false, 0x8000, pad.down()));
        pad.begin();
        pad.event(Kind::Up, 10, 20);
        CHECK(!pad.down());
        pad.begin();
        CHECK(!pad.down());
        // One cut off in the middle of a read's down and up leaves nothing for the next read.
        pad.begin();
        pad.event(Kind::Down, 1, 1);
        pad.begin();
        pad.event(Kind::Up, 1, 1);
        pad.event(Kind::Down, 5, 5);
        pad.cancel();
        pad.begin();
        CHECK(!pad.down());
    }
    CHECK(inputFrame(false, 0x8000, false));
    CHECK(!inputFrame(false, 0x8000, true));
}

int main()
{
    remoteEdges();
    touchOwner();
    zoomReset();
    loginFill();
    loginPick();
    dialogRun();
    padTouch();
    frameWithoutPad();
    if (failures)
        std::printf("%d failed\n", failures);
    else
        std::printf("input-edges-test ok\n");
    return failures ? 1 : 0;
}
