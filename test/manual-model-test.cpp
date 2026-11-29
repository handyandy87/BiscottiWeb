// Checks of ManualModel.h: the headings read from manual.html, telling the manual's address, the
// jump scripts, and the contents list's cursor, scroll and thumb.
//   manual-model-test [manual.html]
#include "../src/ManualModel.h"

#include <cstdio>
#include <fstream>
#include <sstream>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

int main(int argc, char** argv)
{
    // Ids, markup inside a heading, entities, and the ones left out.
    auto headings = manualHeadings("<h1>Manual</h1><h2 id=\"keys\">GamePad <b>buttons</b></h2><p>x</p>"
                                   "<h2>No id</h2><h2 id=\"bad id\">Space</h2><h2 class=\"a\" id=\"tabs_2\">Tabs &amp; bookmarks</h2>"
                                   "<h2 id=\"q\">&lt;A&gt; &quot;B&quot; &#39;C&#39; &amp;lt;</h2>");
    CHECK(headings.size() == 3);
    if (headings.size() == 3) {
        CHECK((headings[0] == ManualHeading { "keys", "GamePad buttons" }));
        CHECK((headings[1] == ManualHeading { "tabs_2", "Tabs & bookmarks" }));
        CHECK((headings[2] == ManualHeading { "q", "<A> \"B\" 'C' &lt;" }));
    }
    CHECK(manualHeadings("<h2 id=\"open\">never closed").empty());
    CHECK(manualHeadings("").empty());

    // The real manual: every h2 has an id, so every one is in the contents.
    if (argc > 1) {
        std::ifstream file(argv[1]);
        std::stringstream html;
        html << file.rdbuf();
        std::string page = html.str();
        CHECK(!page.empty());
        size_t h2s = 0;
        for (size_t at = 0; (at = page.find("<h2", at)) != std::string::npos; ++at)
            ++h2s;
        auto real = manualHeadings(page);
        CHECK(real.size() == h2s);
        CHECK(real.size() >= 5);
        // The player's buttons and the Wii Remote have their own parts.
        bool player = false, remote = false;
        for (auto& heading : real) {
            player = player || heading.id == "player";
            remote = remote || heading.id == "remote";
        }
        CHECK(player && remote);
        for (auto& heading : real)
            std::printf("manual-model-test: %s \"%s\"\n", heading.id.c_str(), heading.text.c_str());
    }

    std::string manual = "data:text/html;charset=utf-8;base64,QUJD";
    CHECK(isManualAddress(manual, manual));
    CHECK(isManualAddress(manual + "#keys", manual));
    CHECK(!isManualAddress(manual + "RA==", manual));
    CHECK(!isManualAddress("data:text/html;charset=utf-8;base64,QUJ", manual));
    CHECK(!isManualAddress("https://example.com/", manual));
    CHECK(!isManualAddress(manual, ""));

    std::string jump = manualJumpScript("keys");
    CHECK(jump.find("getElementById('keys')") != std::string::npos);
    CHECK(jump.find("biscottiWebManualStack") != std::string::npos);
    CHECK(jump.find("-40") != std::string::npos);
    CHECK(manualBackScript().find("s.pop()") != std::string::npos);

    TocList list;
    CHECK(list.cursor() == -1);
    CHECK(!list.move(1));
    list.setCount(5);
    list.reset();
    CHECK(list.cursor() == 0 && list.top() == 0);
    CHECK(!list.move(-1));
    CHECK(list.move(1) && list.cursor() == 1);
    CHECK(list.move(10) && list.cursor() == 4);
    CHECK(!list.move(1));
    CHECK(!list.scroll(1));
    CHECK(list.thumbStart() == 0 && list.thumbLength() == 1);
    CHECK(list.pick(2) && list.cursor() == 2);
    CHECK(!list.pick(5) && !list.pick(-1) && list.cursor() == 2);

    // More than fit: the cursor drags the rows with it, a scroll stops at the ends.
    list.setCount(20);
    list.reset();
    for (int i = 0; i < TocList::kRows; ++i)
        list.move(1);
    CHECK(list.cursor() == TocList::kRows && list.top() == 1);
    CHECK(list.move(-TocList::kRows) && list.cursor() == 0 && list.top() == 0);
    CHECK(list.scroll(100) && list.top() == 20 - TocList::kRows);
    CHECK(!list.scroll(1));
    CHECK(list.thumbStart() > 0.5f && list.thumbLength() == TocList::kRows / 20.0f);
    CHECK(list.scroll(-100) && list.top() == 0);
    // Fewer rows later pull the cursor and the scroll back in.
    list.move(15);
    list.setCount(3);
    CHECK(list.cursor() == 2 && list.top() == 0);
    list.setCount(0);
    CHECK(list.cursor() == -1);

    CHECK(std::string(manualButtonName(ManualButton::Contents)) == "Contents");
    CHECK(std::string(manualButtonName(ManualButton::None)) == "none");

    if (failures)
        return 1;
    std::printf("manual-model-test: ok\n");
    return 0;
}
