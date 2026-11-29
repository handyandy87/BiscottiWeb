// The media test pages, opened from the About page's link. The built-in pages are data: URLs, which
// can't follow a link to a file: address, so the link only puts #biscottiweb-testpages on the
// page's own address and the shell loads the pages when it sees that.
#pragma once

#include <string>

namespace BiscottiWeb {

inline constexpr const char* kTestPagesFragment = "#biscottiweb-testpages";
inline constexpr const char* kTestPagesURL = "file:///vol/content/testpages/media/index.html";

// url is the address the page changed to, was the one before. True when a data: page's address
// gains the fragment, not when Back comes to an entry that has it, since that one comes from
// another page.
inline bool testPagesTap(const std::string& url, const std::string& was)
{
    const std::string fragment = kTestPagesFragment;
    if (url.compare(0, 5, "data:") || url.size() <= fragment.size())
        return false;
    const size_t at = url.size() - fragment.size();
    return !url.compare(at, std::string::npos, fragment) && was == url.substr(0, at);
}

} // namespace BiscottiWeb
