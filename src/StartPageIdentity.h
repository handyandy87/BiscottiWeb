// What tells the start page's data: address from every other built-in page's. The built-in pages
// share their first lines, so the match runs through the start page's own title.
#pragma once

#include <cstddef>
#include <string>

namespace BiscottiWeb {

// How many leading bytes of the start page's HTML identify it: through its title, cut down to a
// multiple of three so they are whole base64 groups. 0 when the page has no title.
inline size_t startPageIdentityBytes(const std::string& html)
{
    size_t title = html.find("</title>");
    return title == std::string::npos ? 0 : title / 3 * 3;
}

// The same in base64 characters.
inline size_t startPageIdentityChars(const std::string& html)
{
    return startPageIdentityBytes(html) / 3 * 4;
}

} // namespace BiscottiWeb
