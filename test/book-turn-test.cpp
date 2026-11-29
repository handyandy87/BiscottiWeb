// Mac checks of BookTurn.h: which swipes turn the book and which way.
#include "../src/BookTurn.h"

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

using Side = BookTurn::Side;

int main()
{
    // The right page dragged left turns forward, the left page dragged right turns back.
    CHECK(BookTurn::swipe(Side::Right, -100, 0) == 1);
    CHECK(BookTurn::swipe(Side::Left, 100, 0) == -1);
    // The stock capture's drag, 700,250 to 150,250.
    CHECK(BookTurn::swipe(Side::Right, -550, 0) == 1);
    // The wrong way for the page it started on does nothing.
    CHECK(BookTurn::swipe(Side::Right, 100, 0) == 0);
    CHECK(BookTurn::swipe(Side::Left, -100, 0) == 0);
    // Short of the distance waits, at it turns.
    CHECK(BookTurn::swipe(Side::Right, -(BookTurn::kSwipe - 1), 0) == 0);
    CHECK(BookTurn::swipe(Side::Right, -BookTurn::kSwipe, 0) == 1);
    CHECK(BookTurn::swipe(Side::Left, BookTurn::kSwipe, 0) == -1);
    // More up and down than across, or level with it, is no swipe.
    CHECK(BookTurn::swipe(Side::Right, -100, 150) == 0);
    CHECK(BookTurn::swipe(Side::Right, -100, -100) == 0);
    CHECK(BookTurn::swipe(Side::Right, -100, 99) == 1);
    // A tap that wanders turns nothing: the 13 px a touch can move and still be a tap is far short of a swipe.
    for (int dx = -13; dx <= 13; ++dx) {
        for (int dy = -13; dy <= 13; ++dy) {
            CHECK(BookTurn::swipe(Side::Left, dx, dy) == 0);
            CHECK(BookTurn::swipe(Side::Right, dx, dy) == 0);
        }
    }
    // A touch that started off the pages turns nothing.
    CHECK(BookTurn::swipe(Side::None, -300, 0) == 0);
    CHECK(BookTurn::swipe(Side::None, 300, 0) == 0);
    // The distance can be set.
    CHECK(BookTurn::swipe(Side::Right, -30, 0, 30) == 1);
    CHECK(BookTurn::swipe(Side::Right, -30, 0, 31) == 0);

    // The spread stays between the first and the last of 8.
    CHECK(BookTurn::turned(0, 1, 8) == 1);
    CHECK(BookTurn::turned(0, -1, 8) == 0);
    CHECK(BookTurn::turned(7, 1, 8) == 7);
    CHECK(BookTurn::turned(7, -1, 8) == 6);
    CHECK(BookTurn::turned(3, 0, 8) == 3);

    if (failures)
        return 1;
    std::printf("book-turn-test: ok\n");
    return 0;
}
