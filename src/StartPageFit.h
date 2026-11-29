// The page zoom a page is laid out with. Pages lay out 980 px wide, which takes a page zoom of the
// view's width over 980. The start page sizes itself from the view's width in vw, and WebKit gives
// vw in view pixels and then zooms the result, so on the layout zoom it comes out that much too
// big. It stays at zoom 1, where 854 rem fill the view, unless BISCOTTI_WEB_START_PAGE_FIT=0 gives
// it the layout zoom like every other page.
#pragma once

namespace BiscottiWeb {

inline bool startPageFits(const char* value)
{
    return !value || value[0] != '0' || value[1];
}

// The page zoom for a page, given the layout zoom every other page takes.
inline double pageZoomFor(bool onStartPage, bool fits, double layoutZoom)
{
    return onStartPage && fits ? 1 : layoutZoom;
}

// How many view pixels the start page's 854 rem take: 854 rem are vw / 854 each in view pixels,
// times the zoom the page has.
inline double startPageWidthInView(int viewWidth, double pageZoom)
{
    return viewWidth * pageZoom;
}

}
