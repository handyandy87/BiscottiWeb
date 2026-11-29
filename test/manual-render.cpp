// Poses the manual's parts the way the app does and writes each pose's quads to OUT/<name>.txt
// for test/tools/settings-render.py to draw: the toolbar alone and with Back, the contents open
// over manual.html's headings and over a long list scrolled to its end, and the TV's guide. Also
// checks the touch boxes land on the buttons and rows they say.
//   manual-render OUT manual.html

#include "StockMessages.h"

#include "QuadDump.h"
#include "ManualScreen.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

using namespace BiscottiWeb;

namespace {

int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

// Long after every animation.
constexpr double kLater = 100000;

bool write(const std::string& dir, const char* name, const std::vector<Quad>& quads)
{
    std::printf("manual-render: %s, %zu quads\n", name, quads.size());
    return writeQuads(dir, std::string(name) + ".txt", quads);
}

bool gamePad(const std::string& dir, const char* name, ManualScreen& manual)
{
    std::vector<Quad> quads;
    manual.emitGamePad(quads, kLater);
    return write(dir, name, quads);
}

} // namespace

int main(int argc, char** argv)
{
    if (!loadStockMessages())
        return 0;
    if (argc < 3) {
        std::fprintf(stderr, "usage: manual-render OUT manual.html\n");
        return 1;
    }
    std::string dir = argv[1];
    std::ifstream file(argv[2]);
    std::stringstream html;
    html << file.rdbuf();

    ManualScreen manual;
    manual.setHeadings(manualHeadings(html.str()));
    CHECK(manual.headings().size() == 5);
    manual.enter(0);
    bool ok = gamePad(dir, "toolbar", manual);
    // Close alone in the bottom corner, Contents at the top: the boxes say so once posed. Back comes in
    // to the right of Close.
    CHECK(manual.hit(30, 455) == ManualButton::Close);
    CHECK(manual.hit(30, 20) == ManualButton::Contents);
    CHECK(manual.hit(427, 240) == ManualButton::None);

    manual.setDepth(1, 0);
    ok = gamePad(dir, "toolbar-back", manual) && ok;
    CHECK(manual.hit(30, 455) == ManualButton::Close);
    CHECK(manual.hit(120, 455) == ManualButton::Back);
    manual.setPressed(ManualButton::Close, kLater);
    ok = gamePad(dir, "toolbar-close-held", manual) && ok;
    manual.setPressed(ManualButton::None, kLater);

    manual.openToc(0);
    manual.toc().move(1);
    ok = gamePad(dir, "toc", manual) && ok;
    CHECK(manual.tocHit(700, 240) == ManualScreen::kTocOutside);
    CHECK(manual.inTocScroll(150, 200));
    int first = manual.tocHit(150, 85);
    int second = manual.tocHit(150, 127);
    CHECK(first == 0);
    CHECK(second == 1);
    std::printf("manual-render: rows at y 85 and 127 hit %d and %d\n", first, second);

    std::vector<ManualHeading> many;
    for (int i = 0; i < 20; ++i)
        many.push_back({ "h" + std::to_string(i), "Heading " + std::to_string(i + 1) });
    ManualScreen longList;
    longList.setHeadings(many);
    longList.enter(0);
    longList.openToc(0);
    ok = gamePad(dir, "toc-long-top", longList) && ok;
    longList.toc().move(19);
    ok = gamePad(dir, "toc-long-end", longList) && ok;
    CHECK(longList.toc().top() == 20 - TocList::kRows);
    CHECK(longList.tocHit(150, 85 + 8 * 42) == 19);

    std::vector<Quad> tv;
    manual.emitTv(tv, 640, 360, kLater);
    ok = write(dir, "tv-guide", tv) && ok;
    CHECK(!tv.empty());
    tv.clear();
    manual.setGuide(false, 0);
    manual.emitTv(tv, 640, 360, kLater);
    CHECK(tv.empty());

    // Out of the manual, nothing draws once the toolbar is gone.
    manual.leave(0);
    std::vector<Quad> after;
    manual.emitGamePad(after, kLater);
    CHECK(after.empty());
    CHECK(!manual.moving(2 * kLater));

    if (failures || !ok)
        return 1;
    std::printf("manual-render: ok\n");
    return 0;
}
