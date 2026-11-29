// The console browser's long-press menu, the parts that need nothing of the console: which of its
// three rows a point on the page lights, where its rows sit on the GamePad, the cursor over them
// and what a touch or a button picks. ContextMenu's three rows of BtnBasic_00, 70 px apart, in a
// window around the GamePad's middle.
#pragma once

#include "Messages.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace BiscottiWeb {

enum class MenuEntry {
    // ContextMenu_AddNewTab, ContextMenu_OpenImage and ContextMenu_PlayInline.
    NewTab,
    ImagePreview,
    PlayInline,
};

inline std::string menuText(MenuEntry entry)
{
    switch (entry) {
    case MenuEntry::NewTab:
        return stockText("ContextMenu_AddNewTab");
    case MenuEntry::ImagePreview:
        return stockText("ContextMenu_OpenImage");
    case MenuEntry::PlayInline:
        return stockText("ContextMenu_PlayInline");
    }
    return "";
}

inline const char* menuName(MenuEntry entry)
{
    switch (entry) {
    case MenuEntry::NewTab:
        return "new tab";
    case MenuEntry::ImagePreview:
        return "image preview";
    case MenuEntry::PlayInline:
        return "play in page";
    }
    return "";
}

// What's under the press, from the engine's hit test.
struct MenuTarget {
    bool link { false };
    bool image { false };
    bool video { false };
};

struct MenuItem {
    MenuEntry entry;
    bool enabled { true };
};

// The menu's three rows, always, in the console browser's order. The ones that don't fit what was
// held are dimmed. Image Preview needs the viewer on, and a new tab can't be opened with every tab in
// use. Nothing at all for a point with no link, image or video.
inline std::vector<MenuItem> menuItems(const MenuTarget& target, bool viewer, bool tabFree)
{
    if (!target.link && !target.image && !target.video)
        return { };
    return {
        { MenuEntry::NewTab, target.link && tabFree },
        { MenuEntry::ImagePreview, target.image && viewer },
        { MenuEntry::PlayInline, target.video },
    };
}

struct MenuBox {
    int x { 0 };
    int y { 0 };
    int width { 0 };
    int height { 0 };
    bool contains(int px, int py) const { return px >= x && px < x + width && py >= y && py < y + height; }
};

class ContextMenu {
public:
    // The layout's numbers on the 854x480 GamePad: rows 70 px apart about its middle, each row's
    // touch box BtnBasic_00's 350x55 at the rows' 0.9 magnify across, and the window's touch box 375
    // wide and 99 px taller than the rows' span.
    static constexpr int kCenterX = 427;
    static constexpr int kCenterY = 240;
    static constexpr int kPitch = 70;
    static constexpr int kRowWidth = 315;
    static constexpr int kRowHeight = 55;
    static constexpr int kWindowWidth = 375;
    static constexpr int kWindowExtra = 99;

    enum class Pick {
        None,
        // An entry was chosen: chosen() says which.
        Chosen,
        Closed,
    };

    void open(std::vector<MenuItem> items)
    {
        m_items = std::move(items);
        m_cursor = -1;
        m_pressed = -1;
        move(1);
    }
    void close() { m_items.clear(); }
    bool isOpen() const { return !m_items.empty(); }
    const std::vector<MenuItem>& items() const { return m_items; }
    int cursor() const { return m_cursor; }
    // The row a touch is down on, -1 for none.
    int pressed() const { return m_pressed; }
    MenuEntry chosen() const { return m_chosen; }

    // A row's middle, y only, since they all share x.
    int rowY(int row) const { return kCenterY + (2 * row - static_cast<int>(m_items.size()) + 1) * kPitch / 2; }
    MenuBox rowBox(int row) const { return { kCenterX - kRowWidth / 2, rowY(row) - kRowHeight / 2, kRowWidth, kRowHeight }; }
    MenuBox window() const
    {
        int height = (static_cast<int>(m_items.size()) - 1) * kPitch + kRowHeight + kWindowExtra;
        return { kCenterX - kWindowWidth / 2, kCenterY - height / 2, kWindowWidth, height };
    }
    int rowAt(int x, int y) const
    {
        for (int row = 0; row < static_cast<int>(m_items.size()); ++row) {
            if (rowBox(row).contains(x, y))
                return row;
        }
        return -1;
    }

    // The cursor to the next row that can be picked that way, staying put at the ends.
    void move(int direction)
    {
        for (int row = m_cursor + direction; row >= 0 && row < static_cast<int>(m_items.size()); row += direction) {
            if (m_items[row].enabled) {
                m_cursor = row;
                return;
            }
        }
    }

    Pick press(bool a, bool b)
    {
        if (b) {
            close();
            return Pick::Closed;
        }
        if (a && m_cursor >= 0 && m_items[m_cursor].enabled)
            return choose(m_cursor);
        return Pick::None;
    }

    void touchDown(int x, int y)
    {
        m_pressed = rowAt(x, y);
        m_downOutside = !window().contains(x, y);
        m_touchX = x;
        m_touchY = y;
    }
    // The finger moved to x, y.
    void touchMove(int x, int y)
    {
        m_touchX = x;
        m_touchY = y;
    }
    // The row the finger is holding down: the one it went down on, while it's still on it. -1 for none.
    int held() const { return m_pressed >= 0 && rowAt(m_touchX, m_touchY) == m_pressed ? m_pressed : -1; }
    // A touch that lifts on the row it went down on picks it. One that went down and lifted outside
    // the window closes the menu.
    Pick touchUp(int x, int y)
    {
        int row = rowAt(x, y);
        int pressed = std::exchange(m_pressed, -1);
        if (row >= 0 && row == pressed && m_items[row].enabled)
            return choose(row);
        if (m_downOutside && !window().contains(x, y)) {
            close();
            return Pick::Closed;
        }
        return Pick::None;
    }

private:
    Pick choose(int row)
    {
        m_chosen = m_items[row].entry;
        m_cursor = row;
        close();
        return Pick::Chosen;
    }

    std::vector<MenuItem> m_items;
    int m_cursor { -1 };
    int m_pressed { -1 };
    int m_touchX { 0 };
    int m_touchY { 0 };
    bool m_downOutside { false };
    MenuEntry m_chosen { MenuEntry::NewTab };
};

} // namespace BiscottiWeb
