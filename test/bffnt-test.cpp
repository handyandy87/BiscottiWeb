// Reads the kit's two digit fonts with Bffnt and checks their metrics, characters and a few
// glyphs' pictures. Run from wiiu/BiscottiWeb/: build/bffnt-test [fonts folder].

#include "Bffnt.h"

#include <cstdio>
#include <fstream>
#include <iterator>

using namespace BiscottiWeb;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static std::vector<uint8_t> read(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// Rows of the glyph's cell with a mark where it is lit past half.
static std::vector<std::string> picture(const Bffnt& font, const Bffnt::Glyph& glyph)
{
    std::vector<std::string> rows;
    for (int y = 0; y < font.cellHeight(); ++y) {
        std::string row;
        for (int x = 0; x < font.cellWidth(); ++x)
            row += font.coverage(glyph, x, y) > 127 ? '#' : '.';
        rows.push_back(row);
    }
    return rows;
}

static int lit(const std::vector<std::string>& rows)
{
    int count = 0;
    for (const auto& row : rows)
        count += static_cast<int>(std::count(row.begin(), row.end(), '#'));
    return count;
}

int main(int argc, char** argv)
{
    std::string folder = argc > 1 ? argv[1] : "../../reference/browser-ui/vendor/fonts";
    auto bytesM = read(folder + "/initial_086000.bffnt");
    auto bytesL = read(folder + "/initial_09a000.bffnt");
    if (bytesM.empty() || bytesL.empty()) {
        std::printf("bffnt-test: vendor digit fonts missing, skipped\n");
        return 0;
    }
    Bffnt m, l;
    std::string why;
    CHECK(m.load(bytesM.data(), bytesM.size(), why));
    CHECK(l.load(bytesL.data(), bytesL.size(), why));
    CHECK(m.height() == 64 && m.ascent() == 53 && m.lineFeed() == 64 && m.cellWidth() == 31 && m.cellHeight() == 43);
    CHECK(l.height() == 120 && l.ascent() == 116 && l.lineFeed() == 120 && l.cellWidth() == 85 && l.cellHeight() == 117);

    Bffnt::Glyph space, zero, one, slash, colon, dot;
    for (Bffnt* font : { &m, &l }) {
        CHECK(font->glyph(' ', space) && font->glyph('0', zero) && font->glyph('1', one) && font->glyph('/', slash) && font->glyph(':', colon)
            && font->glyph('.', dot));
        // The digits run in order from the first, and the others are letters this font doesn't have.
        Bffnt::Glyph nine, letter;
        CHECK(font->glyph('9', nine) && nine.index == zero.index + 9);
        CHECK(!font->glyph('A', letter) && !font->glyph(0x3042, letter));
        CHECK(zero.advance > 0 && zero.width > 0 && zero.width <= font->cellWidth());
        CHECK(space.width == 0 && lit(picture(*font, space)) == 0);
        // A 0 has a hole: the middle of its row is dark with the sides lit. A 1 is lit in the middle.
        auto rows = picture(*font, zero);
        int middleRow = font->cellHeight() / 2;
        int left = zero.width / 6, center = zero.width / 2;
        CHECK(rows[middleRow][left] == '#' && rows[middleRow][center] == '.');
        CHECK(lit(rows) > 100);
        CHECK(lit(picture(*font, one)) < lit(rows));
        CHECK(lit(picture(*font, colon)) > 0 && lit(picture(*font, dot)) > 0 && lit(picture(*font, dot)) < lit(picture(*font, colon)));
        if (argc > 2) {
            for (const auto& row : picture(*font, zero))
                printf("%s\n", row.c_str());
        }
    }
    // The two fonts' digits are the same shapes at two sizes: L's is the wider.
    Bffnt::Glyph a, b;
    CHECK(m.glyph('0', a) && l.glyph('0', b) && b.advance > a.advance);

    // Damaged bytes fail with a reason and leave the font as it was.
    std::vector<uint8_t> cut(bytesM.begin(), bytesM.begin() + 0x3000);
    Bffnt other;
    CHECK(!other.load(cut.data(), cut.size(), why) && !why.empty() && !other.loaded());
    CHECK(!other.load(bytesM.data(), 10, why));
    std::vector<uint8_t> wrongFormat = bytesM;
    wrongFormat[0x34 + 8 + 11] = 0x0b;
    CHECK(!other.load(wrongFormat.data(), wrongFormat.size(), why) && why.find("BC4") != std::string::npos);
    CHECK(m.loaded() && m.glyph('0', a));

    printf(failures ? "bffnt-test: %d failed\n" : "bffnt-test: all passed\n", failures);
    return failures != 0;
}
