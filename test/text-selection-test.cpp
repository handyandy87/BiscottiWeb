// Mac checks of TextSelection.h and Clipboard.h, against a fake engine: a line of four words, 50 px
// each, then a link that can't be selected.
#include "../src/Clipboard.h"
#include "../src/TextSelection.h"

#include <algorithm>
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

class FakeEngine : public SelectionEngine {
public:
    bool selectAt(int x, int y, bool extend) override
    {
        ++asks;
        int word = std::clamp(x / 50, 0, 4);
        if (!extend) {
            if (y < 0 || y >= 20 || word >= 4)
                return false;
            anchor = first = last = word;
            return true;
        }
        if (anchor < 0)
            return false;
        word = std::min(word, 3);
        first = std::min(anchor, word);
        last = std::max(anchor, word);
        return true;
    }
    void clearSelection() override
    {
        ++clears;
        anchor = first = last = -1;
    }
    std::string selectedText() override
    {
        static const char* const words[] = { "alpha", "beta", "gamma", "delta" };
        std::string text;
        for (int word = first; word >= 0 && word <= last; ++word)
            text += (text.empty() ? "" : " ") + std::string(words[word]);
        return text;
    }

    int anchor { -1 };
    int first { -1 };
    int last { -1 };
    int asks { 0 };
    int clears { 0 };
};

static void selecting()
{
    FakeEngine engine;
    TextSelection selection;
    // Holding on the link starts nothing.
    CHECK(!selection.held(engine, 220, 10));
    CHECK(selection.state() == TextSelection::State::None);

    // Holding on "beta" selects it, and sliding right takes in words up to the finger.
    CHECK(selection.held(engine, 60, 10));
    CHECK(selection.state() == TextSelection::State::Sliding);
    CHECK(engine.selectedText() == "beta");
    selection.slide(engine, 160, 12);
    CHECK(engine.selectedText() == "beta gamma delta");
    // Back left past where it started, it runs the other way from the first word.
    selection.slide(engine, 10, 12);
    CHECK(engine.selectedText() == "alpha beta");
    // The same point again doesn't ask the engine.
    int asks = engine.asks;
    selection.slide(engine, 10, 12);
    CHECK(engine.asks == asks);

    // Lifting brings Copy and Search up, and Copy takes the text and ends it.
    selection.lifted(engine);
    CHECK(selection.state() == TextSelection::State::Shown);
    CHECK(selection.take(engine) == "alpha beta");
    CHECK(selection.state() == TextSelection::State::None);
    CHECK(engine.anchor < 0);

    // Sliding does nothing once the finger lifted.
    CHECK(selection.held(engine, 110, 10));
    selection.lifted(engine);
    selection.slide(engine, 180, 10);
    CHECK(engine.selectedText() == "gamma");
    // B, a touch elsewhere or a load end it, clearing the page's selection.
    int clears = engine.clears;
    selection.end(engine);
    CHECK(engine.clears == clears + 1 && engine.selectedText().empty());
    // Ending again asks nothing of the engine.
    selection.end(engine);
    CHECK(engine.clears == clears + 1);
    // Nothing to take with nothing up.
    CHECK(selection.take(engine).empty());

    // A selection the page took away while the finger was down comes to nothing on the lift.
    CHECK(selection.held(engine, 60, 10));
    engine.anchor = engine.first = engine.last = -1;
    selection.lifted(engine);
    CHECK(selection.state() == TextSelection::State::None);
}

static void clipboard()
{
    Clipboard clipboard;
    CHECK(clipboard.empty());
    CHECK(!clipboard.set(""));
    CHECK(clipboard.set("alpha\nbeta"));
    CHECK(clipboard.text() == "alpha\nbeta");
    CHECK(!clipboard.set(""));
    CHECK(clipboard.text() == "alpha\nbeta");
    // Past the most, it's cut, never inside a character.
    std::string big(Clipboard::kMost - 1, 'a');
    big += "\xc3\xa9";
    CHECK(clipboard.set(big));
    CHECK(clipboard.text().size() == Clipboard::kMost - 1);

    CHECK(utf8Cut("caf\xc3\xa9", 4) == "caf");
    CHECK(utf8Cut("caf\xc3\xa9", 5) == "caf\xc3\xa9");
    CHECK(utf8Cut("abc", 10) == "abc");

    // Search terms put each run of blanks down to one space, none at the ends.
    CHECK(searchTerms("  alpha\n\n beta\t\xc2\xa0gamma \r\n", 100) == "alpha beta gamma");
    CHECK(searchTerms("\xc3\xa9t\xc3\xa9 caf\xc3\xa9", 9) == "\xc3\xa9t\xc3\xa9 caf");
    CHECK(searchTerms(" \n ", 100).empty());
}

int main()
{
    selecting();
    clipboard();
    if (failures) {
        std::printf("text-selection-test: %d failed\n", failures);
        return 1;
    }
    std::printf("text-selection-test: ok\n");
    return 0;
}
