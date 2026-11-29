// The history list on the GamePad, built from the console browser's own pieces since it has no history
// screen of its own: ConfigProxy's scroll bar and corners under Title_00 over MainDrc's backdrop, as
// Settings has them, with the pages as BtnBasic_00 rows, a title and an address on each, and a heading
// above each day's. Back is the left corner and Clear the right one.

#pragma once

#include "HistoryModel.h"
#include "Scene.h"
#include "StateMotion.h"

#include <memory>
#include <string>
#include <vector>

namespace BiscottiWeb {

// What a touch lands on while the list is up.
enum class HistoryItem {
    None,
    Back,
    Clear,
    // A page's row, with its index in the rows.
    Row,
    // Anywhere else in the list, which a drag scrolls.
    ScrollArea,
    // The scroll bar along the right, where a drag moves the thumb with the finger.
    ScrollBar,
};

struct HistoryView {
    bool open { false };
    // Shared, so a pose that finds the same list has nothing to compare.
    std::shared_ptr<const std::vector<HistoryRow>> rows;
    // How far down the list is scrolled, 0 to maxScroll().
    float scroll { 0 };
    // The row the D-pad is on, -1 for none, which shows pressed.
    int cursor { -1 };
    // What a touch is holding down, and its row for a page.
    HistoryItem pressed { HistoryItem::None };
    int pressedRow { -1 };
    // What a touch last used, and when, in milliseconds. A button used goes on from Select to Decide, one let go
    // unused to Unselect.
    HistoryItem decided { HistoryItem::None };
    int decidedRow { -1 };
    double decidedAt { 0 };

    bool operator==(const HistoryView&) const = default;
};

class HistoryScreen {
public:
    HistoryScreen();

    // Poses the list for the view; now is in milliseconds, for the way in, which starts when it opens.
    void pose(const HistoryView&, double now);
    bool animating() const;
    // Off, a button held down holds Select and snaps back. BISCOTTI_WEB_STATE_MOTION.
    void setStateMotion(bool on) { m_motion = on; }
    // Adds the quads for the list as last posed, back to front, nothing for one that isn't open.
    void emit(std::vector<Quad>&);
    // What a GamePad touch lands on as last posed, with the row for a page, -1 for the others.
    HistoryItem hit(int x, int y, int& row) const;
    // How far the list as last posed scrolls, its height less the 380 pixels it shows.
    float maxScroll() const;
    // How far the thumb's middle moves from one end of the bar to the other, in GamePad pixels.
    float barTravel() const;
    // How much of the list shows at once.
    static constexpr float kViewport = 380;

private:
    struct Area {
        PaneRect rect;
        HistoryItem item;
        int row;
    };

    void addArea(Scene&, int part, int bounds, HistoryItem);
    void makeFixedAreas();
    void poseRow(int index, const HistoryRow&, float center, bool lit, double now);
    void poseHeading(size_t index, const HistoryRow&, float center);
    Scene& pooled(std::vector<std::unique_ptr<Scene>>&, size_t index);
    const std::vector<HistoryRow>& rows() const;

    Scene m_backdrop;
    Scene m_fixed;
    Scene m_title;
    Scene m_thumb;
    // A row's scenes are the pool's one at its index modulo the pool's size, so a row that stays on screen keeps its
    // text images as the list scrolls. No more than 11 items show at once, which the 46 pixel headings set.
    static constexpr size_t kPoolSize = 16;
    // The pools: the button, its title, its address, and a heading's text.
    std::vector<std::unique_ptr<Scene>> m_buttons;
    std::vector<std::unique_ptr<Scene>> m_titles;
    std::vector<std::unique_ptr<Scene>> m_urls;
    std::vector<std::unique_ptr<Scene>> m_headings;
    Scene m_note;
    HistoryView m_view;
    HistoryLayout m_layout;
    std::vector<HistoryRow> m_none;
    // Each shown scene and where it goes, in the order they were posed.
    struct Placed {
        Scene* scene;
        float x;
        float y;
    };
    std::vector<Placed> m_buttonAt;
    std::vector<Placed> m_titleAt;
    std::vector<Placed> m_urlAt;
    std::vector<Placed> m_headingAt;
    PressMotion m_press;
    bool m_motion { true };
    bool m_pressMoving { false };
    double m_decidedSeen { 0 };
    double m_now { 0 };
    double m_start { 0 };
    float m_frame { -1 };
    std::vector<Area> m_areas;
};

} // namespace BiscottiWeb
