// A refused file's type in words for the balloon: an accept list ("image/png,.jpg") or one MIME
// type, as short names. Apart from the session so the Mac can test it.
#pragma once

#include "OwnText.h"

#include <cctype>
#include <string>
#include <vector>

namespace BiscottiWeb {

namespace FileTypesDetail {

inline std::string upper(std::string text)
{
    for (char& c : text)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

inline std::string trimmed(const std::string& text)
{
    size_t start = text.find_first_not_of(" \t");
    if (start == std::string::npos)
        return { };
    return text.substr(start, text.find_last_not_of(" \t") + 1 - start);
}

// ".jpg" is JPG, "image/*" is images, "application/pdf" is PDF, "application/x-zip-compressed" is
// ZIP-COMPRESSED. A parameter after a ";" is dropped.
inline std::string nameOf(std::string entry)
{
    entry = trimmed(entry.substr(0, entry.find(';')));
    if (entry.empty())
        return { };
    if (entry[0] == '.')
        return upper(entry.substr(1));
    size_t slash = entry.find('/');
    if (slash == std::string::npos)
        return upper(entry);
    std::string kind = entry.substr(0, slash);
    std::string sub = entry.substr(slash + 1);
    if (sub == "*") {
        if (kind == "image")
            return ownText("Own_FileType_Images");
        if (kind == "audio")
            return ownText("Own_FileType_Audio");
        if (kind == "video")
            return ownText("Own_FileType_Video");
        if (kind == "text")
            return ownText("Own_FileType_Text");
        return ownText("Own_FileType_Files", { upper(kind) });
    }
    if (!sub.compare(0, 2, "x-"))
        sub.erase(0, 2);
    if (size_t plus = sub.rfind('+'); plus != std::string::npos)
        sub.erase(0, plus + 1);
    if (size_t dot = sub.rfind('.'); dot != std::string::npos)
        sub.erase(0, dot + 1);
    return upper(sub);
}

} // namespace FileTypesDetail

// The names from a comma list, each once, the first four and "more" after. Empty when the list is.
inline std::string fileTypeNames(const std::string& list)
{
    std::vector<std::string> names;
    size_t start = 0;
    while (start <= list.size()) {
        size_t end = list.find(',', start);
        if (end == std::string::npos)
            end = list.size();
        std::string name = FileTypesDetail::nameOf(list.substr(start, end - start));
        bool seen = false;
        for (const auto& each : names)
            seen = seen || each == name;
        if (!name.empty() && !seen)
            names.push_back(name);
        start = end + 1;
    }
    std::string out;
    for (size_t i = 0; i < names.size() && i < 4; ++i)
        out += (i ? ", " : "") + names[i];
    if (names.size() > 4)
        out = ownText("Own_FileType_More", { out });
    return out;
}

// The balloon line that follows the refusal, with its blank line, or nothing for no type.
inline std::string fileTypeLine(const std::string& list)
{
    std::string names = fileTypeNames(list);
    return names.empty() ? std::string() : ownText("Own_FileType_Line", { names });
}

} // namespace BiscottiWeb
