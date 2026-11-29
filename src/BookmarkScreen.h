// The bookmark book on the GamePad, drawn from the console browser's own layouts: BookmarkPanel_01
// darkening the page with the owner's title over it, the book with a spread of two pages of five
// slots each, the Start Page button in the corner and ToolbarBm along the bottom with Back and the
// add button. A page turns with a leaf swinging about the spine, drawn flat. Editing a bookmark puts
// DEditBm up over it on the dialog base.

#pragma once

#include "BookTurn.h"
#include "Mii.h"
#include "Scene.h"
#include "StateMotion.h"
#include "Stock.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace BiscottiWeb {

struct TabIcon;

// What the add button says about the page showing.
enum class BookAdd {
    Add,
    SameUrl,
    Full,
    InvalidUrl,
};

// What a touch lands on while the book is up.
enum class BookItem {
    None,
    Bookmark,
    Edit,
    // An empty slot, which only a bookmark being moved lands on.
    Blank,
    TurnBack,
    TurnForward,
    StartPage,
    Back,
    Add,
    EditDelete,
    EditTitle,
    EditUrl,
    EditDone,
};

// A slot as the book shows it, empty for none.
struct BookEntry {
    bool used { false };
    std::string title;
    std::shared_ptr<const TabIcon> icon;

    bool operator==(const BookEntry&) const = default;
};

// A bookmark that just came, went or was set down, which plays its slot's Add, Delete or SortEnd.
enum class BookEvent {
    None,
    Add,
    Delete,
    SortEnd,
};

struct BookState {
    bool open { false };
    // Opening the long way, InFirst and In_First, set as it opens.
    bool first { false };
    // Whether it closed on something chosen, a bookmark or the Start Page, which drops the book
    // one way, or on Back, which drops it another.
    bool chose { false };
    // Whose book it is, the Mii's name.
    std::string owner;
    // Every slot, 5 a page, 16 pages.
    std::vector<BookEntry> slots;
    // The spread showing, 0 to 7: pages 2 spread + 1 and 2 spread + 2.
    int spread { 0 };
    // The page showing, for the add button.
    BookAdd add { BookAdd::Add };
    std::string addTitle;
    std::shared_ptr<const TabIcon> addIcon;
    // The slot the edit dialog is up for, -1 for none, and its title and address as edited.
    int editing { -1 };
    std::string editTitle;
    std::string editUrl;
    std::shared_ptr<const TabIcon> editIcon;
    // What a touch is holding down, which shows pressed, and its slot for a bookmark.
    BookItem pressed { BookItem::None };
    int pressedSlot { -1 };
    // The bar button a touch last used, and a GamePad button pressed in its place, with when, for
    // the Decide and KeyDecide each plays.
    BookItem decided { BookItem::None };
    int decidedSlot { -1 };
    double decidedAt { 0 };
    BookItem keyed { BookItem::None };
    double keyedAt { 0 };
    // The slot of a bookmark picked up to move, -1 for none, and where the finger holding it is.
    int lifted { -1 };
    int liftX { 0 };
    int liftY { 0 };
    // The last bookmark to come, go or be set down, its slot and when, in milliseconds. A Delete keeps
    // the bookmark that went, which the slot draws leaving.
    BookEvent event { BookEvent::None };
    int eventSlot { -1 };
    double eventAt { 0 };
    BookEntry eventEntry;

    bool operator==(const BookState&) const = default;
};

class BookmarkScreen {
public:
    BookmarkScreen();
    ~BookmarkScreen();

    // Poses everything for the state; now is in milliseconds, for the animations a change starts.
    void pose(const BookState&, double now);
    // Whether it shows at all, open or still going away.
    bool visible() const;
    bool animating() const;
    // Adds the quads for the book and anything over it, back to front.
    void emit(std::vector<Quad>&);
    // What a GamePad touch lands on as last posed, with the slot for a bookmark or its edit end.
    BookItem hit(int x, int y, int& slot) const;
    // The console user's Mii at the bottom left, over Back, standing at, null for none. It has to
    // stay while the book draws.
    void setMii(const Image* mii, const PanePoint& at)
    {
        m_mii = mii;
        m_miiAt = at;
    }
    // The 3D Mii's picture in place of the 2D one, standing at the same point. A texture of -1
    // goes back to the 2D one.
    void setMiiFigure(const MiiFigureQuad& figure) { m_figure = figure; }
    // The 2D Mii between the toolbar and the book, or null for the book's own place. Set each draw.
    void setMiiForm(const MiiForm* form)
    {
        m_miiMoves = form != nullptr;
        if (form)
            m_miiForm = *form;
    }
    // The 2D Mii holds an open book with a cover in this favorite color, 0 to 11.
    void setMiiBook(int favoriteColor) { m_miiBook = MiiBookStyle { favoriteColor, true }; }
    // Which page a point is over for a swipe, the pages' whole 340x340 each side of the spine, whatever is
    // on top of it. None while a leaf turns, the book isn't up or the edit dialog is.
    BookTurn::Side slideSide(int x, int y) const;
    // Off, a bookmark being moved marks nothing. BISCOTTI_WEB_BOOK_MARKS.
    void setMarks(bool on) { m_marks = on; }
    // Off, the bar's Back and Add play Select and nothing after it. BISCOTTI_WEB_STATE_MOTION.
    void setStateMotion(bool on) { m_motion = on; }

private:
    struct Area {
        PaneRect rect;
        BookItem item;
        int slot;
    };

    void poseBook(const BookState&, float openFrame);
    void posePage(Scene& page, bool left, int number, const BookState&, float angle);
    void poseToolbar(const BookState&);
    void poseDialog(const BookState&);
    void poseLifted(const BookState&);
    void poseMarks(const BookState&);
    const Image* iconImage(std::vector<Image>& images, std::vector<std::shared_ptr<const TabIcon>>& from, size_t index,
        const std::shared_ptr<const TabIcon>&);

    Scene m_panel;
    // The bookmark being moved, drawn under the finger.
    Scene m_lifted;
    Scene m_mask;
    Scene m_dialogBase;
    Scene m_edit;
    bool m_motion { true };
    PressMotion m_press;
    double m_poseNow { 0 };
    double m_decidedSeen { 0 };
    double m_keyedSeen { 0 };
    bool m_pressMoving { false };
    // A bookmark's Add, Delete or SortEnd still running, and the lifted one's Sort, and when that began.
    bool m_eventMoving { false };
    bool m_liftMoving { false };
    double m_liftedAt { 0 };
    bool m_open { false };
    bool m_closing { false };
    bool m_chose { false };
    bool m_first { false };
    bool m_editing { false };
    double m_openedAt { 0 };
    double m_closedAt { 0 };
    float m_frame { 0 };
    // The spread at rest, and a turn going on: which way, and when it began, 0 for none.
    int m_spread { 0 };
    int m_turnTo { 0 };
    double m_turnStart { 0 };
    float m_turnAngle { 0 };
    // Each slot's icon as the book draws it, then the add button's and the edit dialog's, with what
    // they were made from.
    std::vector<Image> m_icons;
    std::vector<std::shared_ptr<const TabIcon>> m_iconsFrom;
    const Image* m_mii { nullptr };
    std::optional<MiiBookStyle> m_miiBook;
    PanePoint m_miiAt;
    bool m_miiMoves { false };
    MiiForm m_miiForm;
    MiiFigureQuad m_figure;
    std::vector<Area> m_areas;
    PaneRect m_slideL;
    PaneRect m_slideR;
    bool m_sliding { false };
    // Where each slot on the pages on top has its button's root, and how far from the finger the
    // one being moved keeps it.
    std::vector<PanePoint> m_slotRoots;
    int m_liftedSlot { -1 };
    float m_liftX { 0 };
    float m_liftY { 0 };
    float m_liftDX { 0 };
    float m_liftDY { 0 };
    // The mark where the bookmark being moved would go, and where it's drawn.
    bool m_marks { true };
    Scene m_barMark;
    Scene m_frameMark;
    DropMark m_mark;
    float m_markX { 0 };
    float m_markY { 0 };
};

} // namespace BiscottiWeb
