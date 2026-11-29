// The bookmark book's Add, Delete and SortEnd on a slot and the Sort of a bookmark picked up, posed by the real
// BookmarkScreen on the Mac: how long each runs (BtnBm's 25, 40, 15 and 12 frames), that the book is idle before and
// after, that a touch lands on the same slot while one plays, and that with the motion off none plays.
//   book-motion-test

#include "StockMessages.h"

#include "BookmarkScreen.h"

#include <cstdio>
#include <string>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition); \
            ++failures; \
        } \
    } while (0)

constexpr double kFrame = 1000.0 / 60;
constexpr double kOpened = 5000;
constexpr double kAt = 10000;

static BookState book(int used)
{
    BookState state;
    state.open = true;
    state.owner = "Mika";
    state.slots.assign(80, { });
    for (int slot = 0; slot < used; ++slot) {
        state.slots[slot].used = true;
        state.slots[slot].title = "Bookmark " + std::to_string(slot + 1);
    }
    return state;
}

// The book with its bookmarks, a Delete that took slot 2 out of them.
static BookState deleted()
{
    BookState state = book(5);
    state.slots[2] = { };
    state.event = BookEvent::Delete;
    state.eventSlot = 2;
    state.eventAt = kAt;
    state.eventEntry.used = true;
    state.eventEntry.title = "Bookmark 3";
    return state;
}

static size_t quadCount(BookmarkScreen& screen)
{
    std::vector<Quad> quads;
    screen.emit(quads);
    return quads.size();
}

// Opens the book at rest on state, then poses it at frames into the event.
static void settle(BookmarkScreen& screen, const BookState& state)
{
    screen.pose(state, 0);
    screen.pose(state, kOpened);
}

static void checkEvent(BookEvent event, int slot, float frames, const char* name)
{
    BookState state = book(5);
    state.event = event;
    state.eventSlot = slot;
    state.eventAt = kAt;
    BookmarkScreen screen;
    BookState before = book(5);
    settle(screen, before);
    CHECK(!screen.animating());
    screen.pose(state, kAt);
    CHECK(screen.animating());
    screen.pose(state, kAt + (frames - 1) * kFrame);
    CHECK(screen.animating());
    screen.pose(state, kAt + frames * kFrame);
    CHECK(!screen.animating());
    std::printf("%s: %.0f frames\n", name, frames);
}

int main()
{
    if (!loadStockMessages())
        return 0;
    checkEvent(BookEvent::Add, 2, 25, "Add");
    checkEvent(BookEvent::SortEnd, 2, 15, "SortEnd");

    // Delete: the slot is empty in the book, and still draws the bookmark that went for 40 frames.
    {
        BookmarkScreen empty;
        settle(empty, book(5));
        BookState plain = book(5);
        plain.slots[2] = { };
        empty.pose(plain, kAt);
        size_t rest = quadCount(empty);
        BookmarkScreen screen;
        settle(screen, book(5));
        BookState gone = deleted();
        screen.pose(gone, kAt);
        CHECK(screen.animating());
        CHECK(quadCount(screen) > rest);
        screen.pose(gone, kAt + 39 * kFrame);
        CHECK(screen.animating());
        screen.pose(gone, kAt + 40 * kFrame);
        CHECK(!screen.animating());
        CHECK(quadCount(screen) == rest);
        std::printf("Delete: 40 frames, %zu quads at rest\n", rest);
    }

    // A touch on the slot lands on the same thing while its event plays as after.
    {
        BookmarkScreen playing;
        settle(playing, book(5));
        BookState state = book(5);
        state.event = BookEvent::Add;
        state.eventSlot = 1;
        state.eventAt = kAt;
        playing.pose(state, kAt + 3 * kFrame);
        BookmarkScreen rest;
        settle(rest, book(5));
        int same = 0;
        int checked = 0;
        for (int y = 60; y < 420; y += 8) {
            for (int x = 40; x < 820; x += 8) {
                int slotA = -1;
                int slotB = -1;
                BookItem a = playing.hit(x, y, slotA);
                BookItem b = rest.hit(x, y, slotB);
                ++checked;
                if (a == b && slotA == slotB)
                    ++same;
            }
        }
        CHECK(same == checked);
        CHECK(playing.animating());
    }

    // Picking one up pops it over Sort's 12 frames, then it holds.
    {
        BookmarkScreen screen;
        settle(screen, book(5));
        BookState lifted = book(5);
        lifted.lifted = 1;
        lifted.liftX = 300;
        lifted.liftY = 200;
        screen.pose(lifted, kAt);
        CHECK(screen.animating());
        screen.pose(lifted, kAt + 11 * kFrame);
        CHECK(screen.animating());
        screen.pose(lifted, kAt + 12 * kFrame);
        CHECK(!screen.animating());
        // Put down and picked up again: it pops again.
        screen.pose(book(5), kAt + 20 * kFrame);
        screen.pose(lifted, kAt + 30 * kFrame);
        CHECK(screen.animating());
    }

    // With the motion off nothing plays.
    {
        BookmarkScreen screen;
        screen.setStateMotion(false);
        settle(screen, book(5));
        screen.pose(deleted(), kAt);
        CHECK(!screen.animating());
        BookState lifted = book(5);
        lifted.lifted = 1;
        screen.pose(lifted, kAt + 100);
        CHECK(!screen.animating());
    }

    std::printf("%s\n", failures ? "book-motion-test: failed" : "book-motion-test: ok");
    return failures ? 1 : 0;
}
