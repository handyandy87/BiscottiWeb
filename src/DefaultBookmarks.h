// The bookmarks a new save starts with: the console browser's Google, Nintendo, Yahoo!, Image Share
// and About ones. The last two have addresses the browser answers itself, ImageShare.h's. The amiibo
// page is gone, so it isn't here. The site icons are fetched like any other bookmark's.
#pragma once

#include "Messages.h"

#include "Bookmarks.h"
#include "ImageShare.h"

#include <array>

namespace BiscottiWeb {

inline std::array<Bookmark, 5> defaultBookmarks()
{
    return { {
        { stockText("DefaultBookmark_Title_Google"), "https://www.google.com/", 0, 0 },
        { stockText("DefaultBookmark_Title_Nintendo"), "https://www.nintendo.com/", 0, 0 },
        { stockText("DefaultBookmark_Title_Yahoo"), "https://www.yahoo.com/", 0, 0 },
        { stockText("DefaultBookmark_Title_ImageShare"), kImageShareBookmarkURL, 0, 0 },
        { stockText("DefaultBookmark_Title_BrowserInfo"), kAboutBookmarkURL, 0, 0 },
    } };
}

// Puts the defaults in a book with nothing in it. Returns how many went in, 0 for a book with
// bookmarks already, which stays as it is.
inline int seedDefaultBookmarks(Bookmarks& book)
{
    if (book.count())
        return 0;
    int added = 0;
    for (const auto& bookmark : defaultBookmarks()) {
        if (book.add(bookmark) >= 0)
            ++added;
    }
    return added;
}

// A first start has no bookmarks.txt. A book that was read, even an empty one, is the user's, so
// emptying it doesn't bring the defaults back.
inline int seedFirstStart(Bookmarks& book, bool loaded)
{
    return loaded ? 0 : seedDefaultBookmarks(book);
}

} // namespace BiscottiWeb
