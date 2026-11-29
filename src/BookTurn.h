// How a touch turns the book's pages: a swipe that starts on one page and is dragged toward the spine,
// and a tap on the edge of the book. Plain numbers, so the Mac checks it.

#pragma once

#include <algorithm>
#include <cstdlib>

namespace BiscottiWeb {

struct BookTurn {
    // Which page a touch started on: B_SlideL and B_SlideR in BookCover, 340x340 either side of the spine.
    enum class Side {
        None,
        Left,
        Right,
    };

    // How far a swipe has to travel along the page before it turns, GamePad pixels. The stock browser's
    // distance isn't known, so this sits well past the 35 px a tap can wander, and BISCOTTI_WEB_BOOK_SWIPE_PX
    // sets it.
    static constexpr int kSwipe = 70;

    // The turn a drag of dx, dy from where it began asks for: -1 for the page before, 1 for the one
    // after, 0 for none yet. The left page is dragged right and the right page left, and a drag that
    // is more up and down than across is a scroll or a bookmark being moved.
    static int swipe(Side from, int dx, int dy, int distance = kSwipe)
    {
        if (std::abs(dx) < distance || std::abs(dx) <= std::abs(dy))
            return 0;
        if (from == Side::Left && dx > 0)
            return -1;
        if (from == Side::Right && dx < 0)
            return 1;
        return 0;
    }

    // The spread after turning one way, kept to the book's first and last. spreads is how many there are.
    static int turned(int spread, int direction, int spreads) { return std::clamp(spread + direction, 0, spreads - 1); }
};

} // namespace BiscottiWeb
