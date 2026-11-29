// Mac checks of FindSession.h against a fake engine: a page of words, found ignoring case.
#include "../src/FindSession.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <vector>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

static std::string lower(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

class FakeEngine : public FindEngine {
public:
    std::vector<std::string> words;
    // The word selected, or -1.
    int selected { -1 };
    int clears { 0 };
    int counts { 0 };

    unsigned count(const std::string& term) override
    {
        ++counts;
        unsigned hits = 0;
        for (auto& word : words)
            hits += lower(word) == lower(term);
        return std::min(hits, FindSession::kMost);
    }
    bool next(const std::string& term, bool forward) override
    {
        int size = static_cast<int>(words.size());
        for (int step = 1; step <= size; ++step) {
            int at = ((forward ? selected + step : selected - step) % size + size) % size;
            if (lower(words[at]) == lower(term)) {
                selected = at;
                return true;
            }
        }
        return false;
    }
    void clear() override
    {
        selected = -1;
        ++clears;
    }
};

// A time a recount later than the last.
static double later()
{
    static double now = 0;
    return now += FindSession::kRecountMs;
}

int main()
{
    FakeEngine engine;
    engine.words = { "the", "Cat", "sat", "on", "THE", "mat", "the" };
    FindSession find;
    CHECK(!find.active() && find.label() == "0/0");

    CHECK(find.begin(engine, "the", later()));
    CHECK(find.active() && find.hits() == 3 && find.index() == 1 && find.label() == "1/3");
    CHECK(engine.selected == 0);
    CHECK(find.step(engine, true, later()) && find.index() == 2 && engine.selected == 4);
    CHECK(find.step(engine, true, later()) && find.index() == 3 && engine.selected == 6);
    CHECK(find.step(engine, true, later()) && find.index() == 1 && engine.selected == 0);
    CHECK(find.step(engine, false, later()) && find.index() == 3 && engine.selected == 6);
    CHECK(find.step(engine, false, later()) && find.index() == 2);
    CHECK(find.label() == "2/3");

    // A term that isn't there leaves the bar up with nothing to step to.
    CHECK(!find.begin(engine, "dog", later()));
    CHECK(find.active() && find.hits() == 0 && find.index() == 0 && find.label() == "0/0");
    CHECK(!find.step(engine, true, later()) && engine.selected == -1);

    // A new term starts over, taking the old one's selection off first.
    int clears = engine.clears;
    CHECK(find.begin(engine, "MAT", later()) && find.hits() == 1 && find.index() == 1 && engine.clears == clears + 1);
    CHECK(find.step(engine, true, later()) && find.index() == 1);

    CHECK(!find.begin(engine, "", later()));
    CHECK(!find.active());
    find.end(engine);
    CHECK(engine.selected == -1);
    int before = engine.clears;
    find.end(engine);
    CHECK(engine.clears == before);

    // Text that comes after the count is found by Next, and counted.
    engine.words = { "loading" };
    CHECK(!find.begin(engine, "cat", later()) && find.label() == "0/0");
    engine.words = { "a", "cat", "and", "a", "cat" };
    CHECK(find.step(engine, true, later()) && find.index() == 1 && find.hits() == 2 && engine.selected == 1);
    CHECK(find.step(engine, true, later()) && find.label() == "2/2");
    // and text that goes is too.
    engine.words = { "a", "cat" };
    CHECK(find.step(engine, false, later()) && find.hits() == 1 && find.label() == "1/1");
    engine.words = { "gone" };
    CHECK(!find.step(engine, true, later()) && find.label() == "0/0");

    // Held Next counts again once a kRecountMs, not on every press.
    engine.words = { "a", "cat", "and", "a", "cat", "cat" };
    double at = later();
    CHECK(find.begin(engine, "cat", at) && find.hits() == 3);
    int counts = engine.counts;
    CHECK(find.step(engine, true, at + 10) && find.label() == "2/3");
    CHECK(find.step(engine, true, at + 20) && find.label() == "3/3");
    CHECK(find.step(engine, true, at + 30) && find.label() == "1/3");
    CHECK(engine.counts == counts);
    CHECK(find.step(engine, true, at + FindSession::kRecountMs) && find.label() == "2/3" && engine.counts == counts + 1);
    // A place gone since the count counts again at once.
    engine.words = { "gone" };
    CHECK(!find.step(engine, true, at + FindSession::kRecountMs + 10) && find.label() == "0/0" && engine.counts == counts + 2);

    // The count runs out at 999 and says so.
    engine.words.assign(1200, "x");
    CHECK(find.begin(engine, "x", later()) && find.hits() == FindSession::kMost && find.label() == "1/999+");

    if (!failures)
        std::printf("find-test: ok\n");
    return failures ? 1 : 0;
}
