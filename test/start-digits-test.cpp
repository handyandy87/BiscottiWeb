// Mac checks of StartDigits.h on the kit's fonts and the start page's date and time panes: the
// glyph strips, where their glyphs sit, and the page's script. Run from wiiu/BiscottiWeb/.
#include "StartDigits.h"
#include "StartPage.h"

#include <cstdio>
#include <fstream>
#include <iterator>

using namespace BiscottiWeb;
using namespace browser_ui;

static int failures;
#define CHECK(x) do { if (!(x)) { std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static std::vector<uint8_t> read(const char* name)
{
    std::ifstream in(std::string("../../reference/browser-ui/vendor/fonts/") + name, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

static int inkInColumns(const DigitStrip& strip, int from, int to)
{
    int ink = 0;
    for (int y = 0; y < strip.height; ++y) {
        for (int x = from; x < to && x < strip.width; ++x)
            ink += strip.rgba[(static_cast<size_t>(y) * strip.width + x) * 4 + 3] > 127;
    }
    return ink;
}

int main()
{
    auto medium = read("initial_086000.bffnt");
    auto large = read("initial_09a000.bffnt");
    if (medium.empty() || large.empty()) {
        std::printf("start-digits-test: vendor digit fonts missing, skipped\n");
        return 0;
    }
    Bffnt m, l;
    std::string why;
    CHECK(m.load(medium.data(), medium.size(), why) && l.load(large.data(), large.size(), why));
    const auto& layout = StartPage::kLayout;
    const auto& timePane = layout.panes[StartPage::T_Time];
    const auto& timeText = layout.texts[timePane.text];
    const auto& datePane = layout.panes[StartPage::T_Date];
    const auto& dateText = layout.texts[datePane.text];
    const uint8_t dark[3] = { 50, 50, 50 };
    const uint8_t gray[3] = { 178, 178, 178 };

    // The spec the app uses is the layout's.
    for (const StartDigitsSpec& spec : kStartDigits) {
        bool isTime = std::string(spec.key) == "time";
        const auto& pane = isTime ? timePane : datePane;
        const auto& text = isTime ? timeText : dateText;
        CHECK(spec.font == text.bitmapFont && spec.origin == text.alignY && spec.paneHeight == pane.height);
        CHECK(std::fabs(spec.lineHeight - text.linePx) < 0.01f && spec.lineSpace == text.lineSpace && spec.charSpace == text.charSpace);
        CHECK(spec.color[0] == text.colorTop.r && spec.color[1] == text.colorTop.g && spec.color[2] == text.colorTop.b);
    }

    DigitStrip time = makeDigitStrip(l, "0123456789:", timeText.linePx, timeText.lineSpace, timeText.charSpace, timeText.alignY, timePane.height, dark);
    DigitStrip date = makeDigitStrip(m, "0123456789/", dateText.linePx, dateText.lineSpace, dateText.charSpace, dateText.alignY, datePane.height, gray);
    // 11 glyphs, each a cell wide enough for its advance, at twice the layout's size.
    CHECK(time.width > 11 * 30 * kDigitDensity && time.height > (3 + 117) * 0.42f * kDigitDensity);
    CHECK(date.width > 11 * 8 * kDigitDensity && date.height > (15 + 43) * 0.53f * kDigitDensity);
    CHECK(std::fabs(time.cssWidth * kDigitDensity - time.width) < 0.01f && std::fabs(time.cssHeight * kDigitDensity - time.height) < 0.01f);
    // Where the strips' tops are under the pane's top: the line centered. The strip holds the gap above the cell.
    CHECK(std::fabs(time.top - ((95 - 50.4f) / 2)) < 0.01f);
    CHECK(std::fabs(date.top - ((33 - 33.92f) / 2)) < 0.01f);
    // Each glyph is in the strip and has ink; the colon has less than the 0.
    for (const char* digits : { "\"0\":[", "\"9\":[", "\":\":[" })
        CHECK(time.glyphs.find(digits) != std::string::npos);
    CHECK(time.glyphs.find("\"/\"") == std::string::npos && date.glyphs.find("\"/\":[") != std::string::npos);
    CHECK(inkInColumns(time, 0, time.width) > 1000);
    // The first cell is the 0, the last the colon.
    Bffnt::Glyph zero;
    CHECK(l.glyph('0', zero));
    int zeroCell = static_cast<int>(std::ceil(std::max(zero.advance, zero.left + zero.width) * 0.42f * kDigitDensity)) + 1;
    CHECK(inkInColumns(time, 0, zeroCell) > 300);
    // Ink only in the pane's color.
    bool wrongColor = false;
    for (size_t at = 0; at + 3 < time.rgba.size(); at += 4) {
        if (time.rgba[at + 3] == 255 && (time.rgba[at] != 50 || time.rgba[at + 1] != 50 || time.rgba[at + 2] != 50))
            wrongColor = true;
    }
    CHECK(!wrongColor);
    // The margin after a glyph brings the next one to the pen: advance 0.42 and -4 spacing less the cell.
    float x, w, margin;
    CHECK(std::sscanf(time.glyphs.c_str(), "\"0\":[%f,%f,%f]", &x, &w, &margin) == 3);
    CHECK(x == 0 && std::fabs(w + margin - (zero.advance * 0.42f - 4)) < 0.01f);

    std::string script = startDigitsScript({ digitEntry("time", time, "data:image/png;base64,AA"), digitEntry("date", date, "data:image/png;base64,BB") });
    CHECK(script.rfind("<script>var consoleDigits = {\"time\":{\"url\":\"data:image/png;base64,AA\",\"w\":", 0) == 0);
    CHECK(script.find("\"date\":{") != std::string::npos && script.find("</script>") == script.size() - 9);
    CHECK(startDigitsScript({ }).empty());

    std::printf(failures ? "start-digits-test: %d failed\n" : "start-digits-test: ok\n", failures);
    return failures != 0;
}
