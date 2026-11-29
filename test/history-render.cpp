// Poses the history list the way the app does and writes its quads to OUT/quads.txt for
// test/tools/settings-render.py to draw.
//   history-render OUT [scroll] [cursor] [full|few|empty] [press] [row] [hits]
// press names what is held down (back, clear, thumb, row), with the row's index in the rows, and hits prints what a touch
// at x 400 lands on down the screen.

#include "StockMessages.h"

#include "HistoryScreen.h"
#include "QuadDump.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace BiscottiWeb;

int main(int argc, char** argv)
{
    if (!loadStockMessages())
        return 0;
    if (argc < 2) {
        fprintf(stderr, "usage: history-render OUT [scroll] [cursor] [full|few|empty] [press] [row]\n");
        return 1;
    }
    std::string dir = argv[1];
    std::string amount = argc > 4 ? argv[4] : "full";
    int64_t now = 1345923000;
    int zone = -300;
    int64_t startOfToday = historyDay(now, zone) * 86400 - zone * 60;
    std::vector<HistoryEntry> entries;
    if (amount != "empty") {
        entries = {
            { "https://www.google.com/search?q=wii+u+homebrew", "wii u homebrew - Google Search", now },
            { "https://wiiubrew.org/wiki/Main_Page", "WiiUBrew", startOfToday + 20000 },
            { "https://en.wikipedia.org/wiki/Wii_U", "Wii U - Wikipedia", startOfToday + 10000 },
            { "https://example.com/a/very/long/path/that/keeps/going/and/going/until/it/has/to/be/cut/with/an/ellipsis/somewhere?x=1&y=2",
                "A page whose title is long enough that it has to be cut with an ellipsis to fit the row", startOfToday + 100 },
            { "https://www.nintendo.com/", "Nintendo - Official Site", startOfToday - 600 },
            { "https://news.ycombinator.com/", "Hacker News", startOfToday - 86400 - 600 },
            { "https://dtext.example/\xe6\x97\xa5\xe6\x9c\xac", "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e\xe3\x81\xae\xe3\x83\x9a\xe3\x83\xbc\xe3\x82\xb8", startOfToday - 86400 * 2 },
            { "http://neverssl.com/", "", startOfToday - 86400 * 5 },
            { "https://www.youtube.com/", "YouTube", startOfToday - 86400 * 5 - 100 },
            { "https://reddit.com/", "reddit: the front page of the internet", startOfToday - 86400 * 9 },
        };
        if (amount == "few")
            entries.resize(3);
    }
    HistoryView view;
    view.open = true;
    view.rows = std::make_shared<const std::vector<HistoryRow>>(historyRows(entries, now, zone, StartClockFormat::fromPack(true)));
    view.scroll = argc > 2 ? static_cast<float>(atof(argv[2])) : 0;
    view.cursor = argc > 3 ? atoi(argv[3]) : -1;

    HistoryScreen screen;
    screen.pose(view, 0);
    screen.pose(view, 10000);
    if (argc > 5 && strcmp(argv[5], "none")) {
        view.pressed = !strcmp(argv[5], "back") ? HistoryItem::Back : !strcmp(argv[5], "clear") ? HistoryItem::Clear
            : !strcmp(argv[5], "thumb") ? HistoryItem::ScrollBar : HistoryItem::Row;
        view.pressedRow = argc > 6 ? atoi(argv[6]) : -1;
        screen.pose(view, 10000);
        screen.pose(view, 10100);
    }
    // The list as posed, for the touch checks.
    if (argc > 7 && !strcmp(argv[7], "hits")) {
        int row = -1;
        for (int y = 100; y < 480; y += 10) {
            auto item = screen.hit(400, y, row);
            printf("hit 400,%d: item %d row %d\n", y, static_cast<int>(item), row);
        }
    }
    std::vector<Quad> quads;
    screen.emit(quads);

    if (!dumpQuads(dir, quads))
        return 1;
    printf("history-render: %zu quads in %s/quads.txt, max scroll %.0f\n", quads.size(), dir.c_str(), screen.maxScroll());
    return 0;
}
