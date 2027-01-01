// Mac checks of SearchSuggest.h: the addresses, reading both engines' answers, the paging and the
// boxes, the quiet time before asking, and the fetch thread.
#include "../src/SearchSuggest.h"

#include <chrono>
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

int main()
{
    CHECK(suggestEncode("a b&c/\xc3\xa9") == "a%20b%26c%2F%C3%A9");
    CHECK(suggestQuery("   ").empty());
    CHECK(suggestQuery("  cats  \n") == "cats");
    CHECK(suggestQuery(std::string(300, 'x')).size() == kSuggestQueryMax);
    // A cut in the middle of a character drops the character.
    std::string wide(kSuggestQueryMax - 1, 'a');
    wide += "\xc3\xa9\xc3\xa9";
    CHECK(suggestQuery(wide).size() == kSuggestQueryMax - 1);
    // One that ends right at the limit stays.
    std::string fits(kSuggestQueryMax - 2, 'a');
    fits += "\xc3\xa9";
    CHECK(suggestQuery(fits + "x") == fits);
    CHECK(suggestURL(false, "hello world") == "https://suggestqueries.google.com/complete/search?client=firefox&q=hello%20world");
    CHECK(suggestURL(true, "hi").find("https://search.yahoo.com/") == 0);
    CHECK(suggestURL(false, "  ").empty());

    // Google: the second element is the list. The typed text and repeats are left out.
    auto google = parseSuggestions(false, "[\"wii\",[\"wii u\",\"wii\",\"wii games\",\"wii u\",\"caf\\u00e9 \\ud83d\\ude00\"],[],{\"google:suggestsubtypes\":[[1],[2]]}]", "wii");
    CHECK(google.size() == 3);
    CHECK(google.size() == 3 && google[0] == "wii u" && google[1] == "wii games");
    CHECK(google.size() == 3 && google[2] == "caf\xc3\xa9 \xf0\x9f\x98\x80");
    CHECK(parseSuggestions(false, "", "x").empty());
    CHECK(parseSuggestions(false, "<html>no</html>", "x").empty());
    CHECK(parseSuggestions(false, R"(["a",["unterminated)", "a").empty());
    CHECK(parseSuggestions(false, R"(["a",[]])", "a").empty());

    // Yahoo: k values, wrapped in a call or not.
    auto yahoo = parseSuggestions(true, R"(YAHOO.sd1({"q":"ca","r":[{"k":"cats","m":1},{"k":"car","m":2},{"key":"cab"}]}))", "ca");
    CHECK(yahoo.size() == 3 && yahoo[0] == "cats" && yahoo[2] == "cab");
    CHECK(parseSuggestions(true, R"({"q":"k","r":[]})", "k").empty());
    // A value that happens to be called k's neighbor isn't taken.
    CHECK(parseSuggestions(true, R"({"kk":"no","r":[{"k":"yes"}]})", "").size() == 1);

    // More than kSuggestMax are cut, and a long one is shortened.
    std::string many = R"(["q",[)";
    for (int index = 0; index < 50; ++index)
        many += (index ? "," : "") + std::string("\"item ") + std::to_string(index) + "\"";
    many += "]]";
    CHECK(parseSuggestions(false, many, "q").size() == kSuggestMax);
    CHECK(parseSuggestions(false, R"(["q",[")" + std::string(500, 'z') + R"("]])", "q")[0].size() == kSuggestLength);
    CHECK(parseSuggestions(false, "[\"q\",[\"" + std::string(kSuggestLength - 1, 'z') + "\xc3\xa9\"]]", "q")[0] == std::string(kSuggestLength - 1, 'z'));
    CHECK(parseSuggestions(false, R"(["q",["a\ud800b","c\udc00","\ud83d\ude00"]])", "q") == (std::vector<std::string> { "a\xef\xbf\xbd" "b", "c\xef\xbf\xbd", "\xf0\x9f\x98\x80" }));
    std::string whole = std::string(kSuggestLength - 2, 'z') + "\xc3\xa9";
    CHECK(parseSuggestions(false, "[\"q\",[\"" + whole + "x\"]]", "q")[0] == whole);

    // Paging.
    SuggestPager pager;
    CHECK(pager.empty() && pager.pages() == 0 && !pager.hasNext() && !pager.step(1));
    std::vector<std::string> items;
    for (int index = 0; index < 23; ++index)
        items.push_back("s" + std::to_string(index));
    pager.set(items);
    CHECK(pager.pages() == 3 && pager.visible().size() == 10 && pager.hasNext() && !pager.hasPrev());
    CHECK(*pager.at(0) == "s0" && *pager.at(9) == "s9" && !pager.at(10) && !pager.at(-1));
    CHECK(pager.step(1) && *pager.at(0) == "s10");
    CHECK(pager.step(1) && pager.visible().size() == 3 && !pager.at(3) && !pager.hasNext());
    CHECK(!pager.step(1));
    CHECK(pager.step(-1) && pager.page() == 1);
    pager.set({ "only" });
    CHECK(pager.page() == 0 && pager.pages() == 1 && !pager.hasNext());

    // Slots run across then down, two to a row.
    CHECK(suggestBox(0).x < suggestBox(1).x && suggestBox(0).y == suggestBox(1).y);
    CHECK(suggestBox(2).y > suggestBox(0).y && suggestBox(2).x == suggestBox(0).x);
    CHECK(suggestBox(9).y + suggestBox(9).height <= kSuggestBand.height);
    CHECK(suggestBox(1).x + suggestBox(1).width <= kSuggestArrowUp.x + kSuggestArrowUp.width);
    pager.set(items);
    FormBox slot3 = suggestBox(3);
    CHECK((pager.hit(slot3.x + 5, slot3.y + 5) == SuggestHit { SuggestPart::Item, 3 }));
    CHECK(pager.hit(kSuggestDelete.x + 5, kSuggestDelete.y + 5).part == SuggestPart::Delete);
    CHECK(pager.hit(kSuggestSwitch.x + 5, kSuggestSwitch.y + 5).part == SuggestPart::Switch);
    // The up arrow is there only with a page before, the down one with a page after.
    CHECK(pager.hit(kSuggestArrowUp.x + 5, kSuggestArrowUp.y + 5).part == SuggestPart::None);
    CHECK(pager.hit(kSuggestArrowDown.x + 5, kSuggestArrowDown.y + 5).part == SuggestPart::ArrowDown);
    pager.step(1);
    CHECK(pager.hit(kSuggestArrowUp.x + 5, kSuggestArrowUp.y + 5).part == SuggestPart::ArrowUp);
    // A slot with nothing in it takes no touch.
    pager.set({ "one", "two" });
    FormBox slot5 = suggestBox(5);
    CHECK(pager.hit(slot5.x + 5, slot5.y + 5).part == SuggestPart::None);
    CHECK(pager.hit(500, 300).part == SuggestPart::None);

    // A press dragged off its part is let go of and stays let go of.
    SuggestHit item { SuggestPart::Item, 3 };
    CHECK(stillHeld(item, item) == item);
    CHECK(stillHeld(item, (SuggestHit { SuggestPart::Item, 4 })) == SuggestHit { });
    CHECK(stillHeld(item, SuggestHit { }) == SuggestHit { });
    CHECK(stillHeld(SuggestHit { }, item) == SuggestHit { });

    // The quiet time.
    SuggestSchedule schedule;
    uint64_t ask = 0;
    CHECK(schedule.typed("c", 1000));
    CHECK(schedule.due(1100, ask).empty());
    schedule.typed("ca", 1200);
    CHECK(schedule.due(1400, ask).empty());
    CHECK(schedule.due(1450, ask) == "ca" && ask == 1);
    CHECK(schedule.due(2000, ask).empty());
    CHECK(schedule.current(1));
    schedule.typed("cat", 3000);
    CHECK(!schedule.current(1));
    uint64_t second = 0;
    CHECK(schedule.due(3300, second) == "cat" && second == 2 && !schedule.current(1) && schedule.current(2));
    CHECK(!schedule.typed("cat", 4000));
    CHECK(schedule.due(5000, second).empty());
    schedule.reset();
    CHECK(!schedule.current(2) && schedule.text().empty());

    // The thread: the answer for what was asked, a failed one marked, and quitting while idle.
    {
        SuggestFetcher fetcher([](const std::string& url, std::string& body) {
            if (url.find("fail") != std::string::npos)
                return false;
            body = R"(["x",["one","two"]])";
            return true;
        });
        SuggestFetcher::Result result;
        CHECK(!fetcher.take(result));
        fetcher.ask(7, false, "good");
        for (int wait = 0; wait < 200 && !fetcher.take(result); ++wait)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        CHECK(result.ask == 7 && result.ok && result.typed == "good" && parseSuggestions(false, result.body, "x").size() == 2);
        result = { };
        fetcher.ask(8, true, "fail");
        for (int wait = 0; wait < 200 && !fetcher.take(result); ++wait)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        CHECK(result.ask == 8 && !result.ok);
        result = { };
        fetcher.ask(9, false, "   ");
        for (int wait = 0; wait < 200 && !fetcher.take(result); ++wait)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        CHECK(result.ask == 9 && !result.ok);
    }

    if (failures)
        std::printf("%d failed\n", failures);
    else
        std::printf("search-suggest-test: all passed\n");
    return failures ? 1 : 0;
}
