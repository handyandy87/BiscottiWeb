// A Wii U BFFNT bitmap font read from its bytes: the metrics, the character to glyph maps, each
// glyph's widths and the glyph sheet decoded to coverage. The browser's two digit fonts are the
// ones it's for: BC4 sheets in GX2's 2D macro tiling, stored upside down, with a scan CMAP. Plain
// C++, so the Mac checks it against the kit's copy of the fonts.

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace BiscottiWeb {

class Bffnt {
public:
    struct Glyph {
        int index { 0 };
        // The glyph's left edge from the pen, the width of its picture, and how far the pen moves,
        // all in the font's own pixels.
        int left { 0 };
        int width { 0 };
        int advance { 0 };
    };

    // False with why when bytes isn't a BFFNT this reads. Keeps nothing from a failed load.
    bool load(const uint8_t* bytes, size_t size, std::string& why)
    {
        Bffnt next;
        if (!next.parse(bytes, size, why))
            return false;
        *this = std::move(next);
        return true;
    }

    bool loaded() const { return !m_sheets.empty(); }
    // The font's size, its baseline from the top of a line and the line's height.
    int height() const { return m_height; }
    int ascent() const { return m_ascent; }
    int lineFeed() const { return m_lineFeed; }
    int cellWidth() const { return m_cellWidth; }
    int cellHeight() const { return m_cellHeight; }
    // Where the glyph's picture starts under the line's top, to draw it on the line's baseline.
    int cellTop() const { return m_ascent - m_baseline; }

    bool glyph(uint32_t code, Glyph& out) const
    {
        int index = indexOf(code);
        if (index < 0 || index < m_firstWidth || index >= m_firstWidth + static_cast<int>(m_widths.size()))
            return false;
        const uint8_t* entry = &m_widths[(index - m_firstWidth) * 3];
        out.index = index;
        out.left = static_cast<int8_t>(entry[0]);
        out.width = entry[1];
        out.advance = entry[2];
        return true;
    }

    // Coverage 0 to 255 at x, y in the glyph's cell, which is cellWidth by cellHeight with the
    // picture at its left. 0 outside the cell and for a glyph with no picture.
    uint8_t coverage(const Glyph& glyph, int x, int y) const
    {
        if (x < 0 || y < 0 || x >= m_cellWidth || y >= m_cellHeight || m_columns <= 0 || m_rows <= 0)
            return 0;
        int perSheet = m_columns * m_rows;
        int sheet = glyph.index / perSheet;
        int slot = glyph.index % perSheet;
        if (sheet >= static_cast<int>(m_sheets.size()))
            return 0;
        int px = (slot % m_columns) * (m_cellWidth + 1) + x;
        int py = (slot / m_columns) * (m_cellHeight + 1) + y;
        if (px >= m_sheetWidth || py >= m_sheetHeight)
            return 0;
        return m_sheets[sheet][static_cast<size_t>(py) * m_sheetWidth + px];
    }

private:
    static uint32_t be16(const uint8_t* p) { return p[0] << 8 | p[1]; }
    static uint32_t be32(const uint8_t* p) { return static_cast<uint32_t>(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

    int indexOf(uint32_t code) const
    {
        for (const Map& map : m_maps) {
            if (code < map.first || code > map.last)
                continue;
            if (map.method == 0)
                return map.offset + static_cast<int>(code - map.first);
            if (map.method == 1) {
                int index = static_cast<int>(map.table[code - map.first]);
                if (index != 0xffff)
                    return index;
            } else {
                auto found = std::lower_bound(map.pairs.begin(), map.pairs.end(), std::make_pair(code, 0u));
                if (found != map.pairs.end() && found->first == code)
                    return static_cast<int>(found->second);
            }
        }
        return -1;
    }

    // The element's place in a 2D macro tiled surface of 64 bit elements, with no swizzle, as the
    // kit's gx2tex.py works it out. x and y count BC4 blocks.
    static size_t macroAddress(uint32_t x, uint32_t y, uint32_t pitch)
    {
        uint32_t bits[6] = { x & 1, y & 1, x >> 1 & 1, x >> 2 & 1, y >> 1 & 1, y >> 2 & 1 };
        uint32_t index = 0;
        for (int bit = 0; bit < 6; ++bit)
            index |= bits[bit] << bit;
        uint32_t pipe = ((y >> 3) ^ (x >> 3)) & 1;
        uint32_t bank = ((y / 32 ^ x >> 3) & 1) | 2 * ((y / 16 ^ x >> 4) & 1);
        uint32_t bankPipe = (pipe + 2 * bank) % 8;
        pipe = bankPipe % 2;
        bank = bankPipe / 2;
        size_t tileOffset = (static_cast<size_t>(x / 32) + static_cast<size_t>(pitch / 32) * (y / 16)) * 4096;
        size_t total = index * 8 + (tileOffset >> 3);
        return static_cast<size_t>(bank) << 9 | static_cast<size_t>(pipe) << 8 | (total & 255) | (total & ~static_cast<size_t>(255)) << 3;
    }

    static void bc4(const uint8_t* block, uint8_t out[16])
    {
        uint32_t a0 = block[0], a1 = block[1];
        uint32_t palette[8] = { a0, a1 };
        if (a0 > a1) {
            for (uint32_t i = 1; i < 7; ++i)
                palette[i + 1] = ((7 - i) * a0 + i * a1) / 7;
        } else {
            for (uint32_t i = 1; i < 5; ++i)
                palette[i + 1] = ((5 - i) * a0 + i * a1) / 5;
            palette[6] = 0;
            palette[7] = 255;
        }
        uint64_t bits = 0;
        for (int i = 0; i < 6; ++i)
            bits |= static_cast<uint64_t>(block[2 + i]) << (8 * i);
        for (int i = 0; i < 16; ++i)
            out[i] = static_cast<uint8_t>(palette[bits >> (3 * i) & 7]);
    }

    bool parse(const uint8_t* bytes, size_t size, std::string& why)
    {
        if (size < 0x14 || memcmp(bytes, "FFNT\xfe\xff", 6)) {
            why = "not a BFFNT";
            return false;
        }
        size_t at = be16(bytes + 6);
        size_t end = std::min<size_t>(size, be32(bytes + 12));
        bool info = false, glyphs = false;
        uint32_t sheetCount = 0, sheetSize = 0, format = 0, dataOffset = 0;
        while (at + 8 <= end) {
            const uint8_t* block = bytes + at;
            size_t blockSize = be32(block + 4);
            if (blockSize < 8 || blockSize > end - at) {
                why = "a block runs past the file";
                return false;
            }
            const uint8_t* body = block + 8;
            size_t bodySize = blockSize - 8;
            if (!memcmp(block, "FINF", 4) && bodySize >= 12) {
                m_height = body[1];
                m_ascent = body[3];
                m_lineFeed = static_cast<int>(be16(body + 4));
                info = true;
            } else if (!memcmp(block, "TGLP", 4) && bodySize >= 24) {
                m_cellWidth = body[0];
                m_cellHeight = body[1];
                sheetCount = body[2];
                sheetSize = be32(body + 4);
                m_baseline = static_cast<int>(be16(body + 8));
                format = be16(body + 10);
                m_columns = static_cast<int>(be16(body + 12));
                m_rows = static_cast<int>(be16(body + 14));
                m_sheetWidth = static_cast<int>(be16(body + 16));
                m_sheetHeight = static_cast<int>(be16(body + 18));
                dataOffset = be32(body + 20);
                glyphs = true;
            } else if (!memcmp(block, "CWDH", 4) && bodySize >= 8) {
                int first = static_cast<int>(be16(body)), last = static_cast<int>(be16(body + 2));
                size_t count = last >= first ? last - first + 1 : 0;
                if (count * 3 > bodySize - 8) {
                    why = "a width table runs past its block";
                    return false;
                }
                // A font in this reader has one table, which is all the browser's do.
                if (m_widths.empty()) {
                    m_firstWidth = first;
                    m_widths.assign(body + 8, body + 8 + count * 3);
                }
            } else if (!memcmp(block, "CMAP", 4) && bodySize >= 12) {
                Map map;
                map.first = be16(body);
                map.last = be16(body + 2);
                map.method = be16(body + 4);
                const uint8_t* data = body + 12;
                size_t room = bodySize - 12;
                if (map.method == 0 && room >= 2) {
                    map.offset = static_cast<int>(be16(data));
                } else if (map.method == 1 && map.last >= map.first && (map.last - map.first + 1) * 2 <= room) {
                    for (uint32_t code = map.first; code <= map.last; ++code)
                        map.table.push_back(static_cast<uint16_t>(be16(data + (code - map.first) * 2)));
                } else if (map.method == 2 && room >= 2 && be16(data) * 4 + 2 <= room) {
                    for (uint32_t i = 0; i < be16(data); ++i)
                        map.pairs.emplace_back(be16(data + 2 + i * 4), be16(data + 4 + i * 4));
                    std::sort(map.pairs.begin(), map.pairs.end());
                } else {
                    why = "a character map this reader doesn't know";
                    return false;
                }
                m_maps.push_back(std::move(map));
            }
            at += blockSize;
        }
        if (!info || !glyphs || m_widths.empty() || m_maps.empty()) {
            why = "a block is missing";
            return false;
        }
        if (format != 0x0c) {
            why = "sheet format " + std::to_string(format) + " isn't BC4";
            return false;
        }
        if (!sheetCount || m_sheetWidth <= 0 || m_sheetHeight <= 0 || m_sheetWidth % 4 || m_sheetHeight % 4 || m_sheetWidth > 2048 || m_sheetHeight > 2048
            || m_columns <= 0 || m_rows <= 0 || m_cellWidth <= 0 || m_cellHeight <= 0
            || m_columns * (m_cellWidth + 1) > m_sheetWidth || m_rows * (m_cellHeight + 1) > m_sheetHeight) {
            why = "sheet sizes that don't fit";
            return false;
        }
        uint32_t across = m_sheetWidth / 4, down = m_sheetHeight / 4;
        uint32_t pitch = (across + 31) / 32 * 32;
        // The surface's height pads up to a whole macro tile row of 16 blocks.
        uint32_t paddedDown = (down + 15) / 16 * 16;
        size_t needed = static_cast<size_t>(pitch) * paddedDown * 8;
        if (needed > sheetSize || static_cast<uint64_t>(dataOffset) + static_cast<uint64_t>(sheetCount) * sheetSize > size) {
            why = "sheet data runs past the file";
            return false;
        }
        for (uint32_t sheet = 0; sheet < sheetCount; ++sheet) {
            const uint8_t* data = bytes + dataOffset + static_cast<size_t>(sheet) * sheetSize;
            std::vector<uint8_t> pixels(static_cast<size_t>(m_sheetWidth) * m_sheetHeight);
            for (uint32_t by = 0; by < down; ++by) {
                for (uint32_t bx = 0; bx < across; ++bx) {
                    size_t where = macroAddress(bx, by, pitch);
                    if (where + 8 > sheetSize) {
                        why = "sheet data runs past its sheet";
                        return false;
                    }
                    uint8_t block[16];
                    bc4(data + where, block);
                    for (int i = 0; i < 16; ++i) {
                        // The sheet is stored upside down.
                        size_t row = static_cast<size_t>(m_sheetHeight - 1 - (by * 4 + i / 4));
                        pixels[row * m_sheetWidth + bx * 4 + i % 4] = block[i];
                    }
                }
            }
            m_sheets.push_back(std::move(pixels));
        }
        return true;
    }

    struct Map {
        uint32_t first { 0 }, last { 0 }, method { 0 };
        int offset { 0 };
        std::vector<uint16_t> table;
        std::vector<std::pair<uint32_t, uint32_t>> pairs;
    };

    int m_height { 0 }, m_ascent { 0 }, m_lineFeed { 0 };
    int m_cellWidth { 0 }, m_cellHeight { 0 }, m_baseline { 0 };
    int m_columns { 0 }, m_rows { 0 }, m_sheetWidth { 0 }, m_sheetHeight { 0 };
    int m_firstWidth { 0 };
    std::vector<uint8_t> m_widths;
    std::vector<Map> m_maps;
    std::vector<std::vector<uint8_t>> m_sheets;
};

} // namespace BiscottiWeb
