// The console browser's own text in the console's language. The message packs are MSBT files, a
// label for each text, one for each language, read from the browser title at start. The code asks
// for a text by its label and gets the language's pack's, or US English's when that pack lacks it.

#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace BiscottiWeb {

// Reads a big-endian UTF-16 MSBT: its label table and its texts, as UTF-8, a label to its text.
// False for anything else.
inline bool parseMsbt(const std::string& data, std::map<std::string, std::string>& out)
{
    auto u8 = [&](size_t at) { return at < data.size() ? static_cast<uint8_t>(data[at]) : 0; };
    auto u16 = [&](size_t at) { return static_cast<uint32_t>(u8(at) << 8 | u8(at + 1)); };
    auto u32 = [&](size_t at) { return u16(at) << 16 | u16(at + 2); };
    if (data.size() < 0x20 || data.compare(0, 10, "MsgStdBn\xfe\xff") != 0)
        return false;
    uint32_t sections = u16(0xe);
    std::map<std::string, uint32_t> labels;
    std::vector<std::string> texts;
    size_t at = 0x20;
    for (uint32_t section = 0; section < sections && at + 16 <= data.size(); ++section) {
        std::string magic = data.substr(at, 4);
        uint32_t size = u32(at + 4);
        size_t start = at + 16;
        if (start + size > data.size())
            return false;
        if (magic == "LBL1") {
            uint32_t groups = u32(start);
            for (uint32_t group = 0; group < groups; ++group) {
                uint32_t count = u32(start + 4 + 8 * group);
                size_t entry = start + u32(start + 8 + 8 * group);
                for (uint32_t index = 0; index < count && entry < start + size; ++index) {
                    size_t length = u8(entry);
                    labels[data.substr(entry + 1, length)] = u32(entry + 1 + length);
                    entry += 5 + length;
                }
            }
        } else if (magic == "TXT2") {
            uint32_t count = u32(start);
            for (uint32_t index = 0; index < count; ++index) {
                size_t from = start + u32(start + 4 + 4 * index);
                size_t to = index + 1 < count ? start + u32(start + 8 + 4 * index) : start + size;
                std::string text;
                for (size_t unit = from; unit + 1 < to + 0 && unit + 1 < data.size(); unit += 2) {
                    uint32_t code = u16(unit);
                    if (!code)
                        break;
                    if (code == 0xe) {
                        // A control code and its parameters. Group 1 is a value the browser fills
                        // in, like the Mii's name, and is kept as the one mark. The others set the
                        // size or color of what follows and are dropped.
                        if (u16(unit + 2) == 1)
                            text += '\x0e';
                        unit += 6 + u16(unit + 6);
                        continue;
                    }
                    if (code >= 0xd800 && code < 0xdc00 && unit + 3 < data.size()) {
                        uint32_t low = u16(unit + 2);
                        code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
                        unit += 2;
                    }
                    if (code < 0x80)
                        text += static_cast<char>(code);
                    else if (code < 0x800) {
                        text += static_cast<char>(0xc0 | code >> 6);
                        text += static_cast<char>(0x80 | (code & 0x3f));
                    } else if (code < 0x10000) {
                        text += static_cast<char>(0xe0 | code >> 12);
                        text += static_cast<char>(0x80 | (code >> 6 & 0x3f));
                        text += static_cast<char>(0x80 | (code & 0x3f));
                    } else {
                        text += static_cast<char>(0xf0 | code >> 18);
                        text += static_cast<char>(0x80 | (code >> 12 & 0x3f));
                        text += static_cast<char>(0x80 | (code >> 6 & 0x3f));
                        text += static_cast<char>(0x80 | (code & 0x3f));
                    }
                }
                texts.push_back(std::move(text));
            }
        }
        at = start + (size + 15) / 16 * 16;
    }
    for (auto& [label, index] : labels) {
        if (index < texts.size())
            out[label] = texts[index];
    }
    return !out.empty();
}

// The pack the console's language and region read: the file's name without .msbt. A language the
// browser has no pack for gets the region's own: US_English, EU_English or JP_Japanese.
inline std::string messagePackName(const std::string& language, const std::string& region)
{
    if (language == "ja")
        return "JP_Japanese";
    static const struct {
        const char* language;
        const char* name;
        bool both;
    } packs[] = {
        { "en", "English", true },
        { "fr", "French", true },
        { "es", "Spanish", true },
        { "pt", "Portuguese", true },
        { "de", "German", false },
        { "it", "Italian", false },
        { "nl", "Dutch", false },
        { "ru", "Russian", false },
    };
    for (auto& pack : packs) {
        if (language != pack.language)
            continue;
        // The US pack where there is one, unless the console is a European one.
        bool europe = region == "EU" || !pack.both;
        return std::string(europe ? "EU_" : "US_") + pack.name;
    }
    if (region == "EU")
        return "EU_English";
    if (region == "JP")
        return "JP_Japanese";
    return "US_English";
}

class Messages {
public:
    // english is the US English pack and local the language's, empty for none. False when english
    // isn't a pack, and then every text is its label.
    bool load(const std::string& english, const std::string& local)
    {
        m_english.clear();
        m_local.clear();
        if (!parseMsbt(english, m_english))
            return false;
        if (!local.empty() && local != english)
            parseMsbt(local, m_local);
        return true;
    }

    // label's text in the language, or US English's when the language's pack lacks it, or the
    // label itself when neither has it.
    std::string text(const std::string& label) const
    {
        auto found = m_local.find(label);
        if (found != m_local.end())
            return found->second;
        found = m_english.find(label);
        return found == m_english.end() ? label : found->second;
    }

    bool has(const std::string& label) const { return m_english.count(label) || m_local.count(label); }
    // The texts in US English and in the language's own pack.
    size_t englishSize() const { return m_english.size(); }
    size_t localSize() const { return m_local.size(); }

    // The one the app reads, empty until Browser.cpp loads it.
    static Messages& active()
    {
        static Messages messages;
        return messages;
    }

private:
    std::map<std::string, std::string> m_english;
    std::map<std::string, std::string> m_local;
};

// The text with each of its blanks filled from values in order: %ls, %s, %d, %0<width>d (padded
// with zeros to width when the value is digits) and the mark of a value the browser fills in. A
// blank past values stays empty, and %% is a %.
inline std::string fillText(const std::string& text, const std::vector<std::string>& values)
{
    std::string out;
    size_t next = 0;
    auto value = [&]() { return next < values.size() ? values[next++] : std::string(); };
    for (size_t at = 0; at < text.size(); ++at) {
        char c = text[at];
        if (c == '\x0e') {
            out += value();
            continue;
        }
        if (c != '%' || at + 1 >= text.size()) {
            out += c;
            continue;
        }
        if (text[at + 1] == '%') {
            out += '%';
            ++at;
            continue;
        }
        size_t spec = at + 1;
        size_t width = 0;
        bool zeros = spec < text.size() && text[spec] == '0';
        while (spec < text.size() && text[spec] >= '0' && text[spec] <= '9')
            width = width * 10 + (text[spec++] - '0');
        if (spec < text.size() && text[spec] == 'l')
            ++spec;
        if (spec >= text.size() || (text[spec] != 's' && text[spec] != 'd')) {
            out += c;
            continue;
        }
        std::string filled = value();
        bool digits = !filled.empty() && filled.find_first_not_of("0123456789") == std::string::npos;
        if (zeros && digits && filled.size() < width)
            filled.insert(0, width - filled.size(), '0');
        out += filled;
        at = spec;
    }
    return out;
}

inline std::string stockText(const std::string& label)
{
    return Messages::active().text(label);
}

// label's text with its blanks filled, as fillText does.
inline std::string stockText(const std::string& label, const std::vector<std::string>& values)
{
    return fillText(Messages::active().text(label), values);
}

// The console browser's error number as its heading, in the pack's language, like
// "Error Code: 112-1211".
inline std::string errorCodeText(int code)
{
    return stockText("ErrorMessage_TitlePrefix") + stockText("ErrorMessage_TitleCode", { "112", std::to_string(code) });
}

} // namespace BiscottiWeb
