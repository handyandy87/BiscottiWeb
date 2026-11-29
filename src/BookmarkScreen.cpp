// BookmarkScreen.h's drawing: the panel, book, pages and bookmark buttons posed from the state, and
// the touch areas from their B_ panes.

#include "Messages.h"

#include "BookmarkScreen.h"

#include "BookCover.h"
#include "BookPageL.h"
#include "BookPageR.h"
#include "BetweenIndicator_00.h"
#include "BetweenIndicator_01.h"
#include "BookmarkPanel_01.h"
#include "BtnBm.h"
#include "BtnDeleteBm.h"
#include "BtnDialog_00.h"
#include "DEditBm.h"
#include "DialogBase.h"
#include "DialogTitle.h"
#include "MaskBlack.h"
#include "Mii.h"
#include "Shell.h"
#include "StartPage_2.h"
#include "ToolbarBm.h"
#include "WdwText1Line.h"
#include "WdwText2Line.h"

#include <cmath>
#include <cstdlib>

namespace BiscottiWeb {

namespace {

namespace P = browser_ui::BookmarkPanel_01;
namespace C = browser_ui::BookCover;
namespace G = browser_ui::BookPageL;
namespace T = browser_ui::ToolbarBm;
namespace E = browser_ui::DEditBm;

constexpr double kPi = 3.14159265358979323846;
constexpr double kFramesPerMs = 60 / 1000.0;
const char* const kEllipsis = "\xe2\x80\xa6";

// The panel's root sits at the GamePad's middle, where MainDrc's N_BookmarkPanel puts it.
constexpr float kRootX = 427;
constexpr float kRootY = 240;
constexpr int kSpreads = 8;
constexpr int kPages = 16;
constexpr int kSlotsPerPage = 5;
// OutYes, the longest way the book goes.
constexpr float kCloseFrames = 25;
constexpr float kOpenFrames = 20;
// InFirst and In_First.
constexpr float kFirstFrames = 80;

// The book's leaves: leaf k carries L_PageL_k on its front and L_PageR_k on its back. The first has
// no back and the last no front.
constexpr int kLeftPages[kSpreads] = { C::L_PageL_00, C::L_PageL_01, C::L_PageL_02, C::L_PageL_03, C::L_PageL_04, C::L_PageL_05,
    C::L_PageL_06, C::L_PageL_07 };
constexpr int kRightPages[kSpreads + 1] = { -1, C::L_PageR_01, C::L_PageR_02, C::L_PageR_03, C::L_PageR_04, C::L_PageR_05,
    C::L_PageR_06, C::L_PageR_07, C::L_PageR_08 };
// A page's slots from the top, the same panes in BookPageL and BookPageR.
constexpr int kSlotParts[kSlotsPerPage] = { G::L_Bm_00, G::L_Bm_01, G::L_Bm_02, G::L_Bm_03, G::L_Bm_04 };
constexpr int kSlotBlanks[kSlotsPerPage] = { G::N_Blank_00, G::N_Blank_01, G::N_Blank_02, G::N_Blank_03, G::N_Blank_04 };
constexpr int kSlotFrames[kSlotsPerPage] = { G::W_Blank_00, G::W_Blank_01, G::W_Blank_02, G::W_Blank_03, G::W_Blank_04 };
namespace R = browser_ui::BookPageR;
static_assert(int(G::N_BookPanel) == int(R::N_BookPanel) && int(G::L_Bm_00) == int(R::L_Bm_00) && int(G::N_Blank_04) == int(R::N_Blank_04)
    && int(G::T_PageNumber) == int(R::T_PageNumber) && int(G::B_BtnSlide) == int(R::B_BtnSlide)
    && int(G::Anim_Invalid) == int(R::Anim_Invalid) && int(G::Anim_Valid) == int(R::Anim_Valid) && int(G::P_BtnSlideInactive) == int(R::P_BtnSlideInactive) && int(G::W_Blank_00) == int(R::W_Blank_00));

// How far a turning leaf has swung after frames, in degrees: it starts still and each frame gains
// 0.2 degrees a frame, more as it goes, the console browser's page turn.
float swung(float frames)
{
    float angle = 0;
    float speed = 0;
    for (int frame = 1; frame <= frames && angle < 180; ++frame) {
        speed += 0.2f * (1 + angle / 180);
        angle += speed;
    }
    return std::min(angle, 180.0f);
}

// As much of text as fits in width in a pane's font, with an ellipsis after it when it's cut.
std::string cutText(const Scene& scene, int pane, const std::string& text, float width)
{
    if (scene.textWidth(pane, text) <= width)
        return text;
    std::vector<size_t> cuts { 0 };
    for (size_t at = 1; at < text.size() && at < 1024; ++at) {
        if ((static_cast<unsigned char>(text[at]) & 0xc0) != 0x80)
            cuts.push_back(at);
    }
    size_t low = 0;
    size_t high = cuts.size() - 1;
    while (low < high) {
        size_t middle = (low + high + 1) / 2;
        if (scene.textWidth(pane, text.substr(0, cuts[middle]) + kEllipsis) <= width)
            low = middle;
        else
            high = middle - 1;
    }
    return text.substr(0, cuts[low]) + kEllipsis;
}

// text in two lines no wider than width, broken at the last space that fits or else between
// characters, the second cut with an ellipsis.
std::string twoLines(const Scene& scene, int pane, const std::string& text, float width)
{
    if (scene.textWidth(pane, text) <= width)
        return text;
    size_t fits = 0;
    for (size_t at = 1; at <= text.size() && at < 1024; ++at) {
        if (at < text.size() && (static_cast<unsigned char>(text[at]) & 0xc0) == 0x80)
            continue;
        if (scene.textWidth(pane, text.substr(0, at)) > width)
            break;
        fits = at;
    }
    size_t space = text.rfind(' ', fits);
    size_t split = space != std::string::npos && space > 0 && space <= fits ? space : fits;
    std::string rest = text.substr(split);
    if (!rest.empty() && rest[0] == ' ')
        rest.erase(0, 1);
    return text.substr(0, split) + "\n" + cutText(scene, pane, rest, width);
}

// What m_press keys a button by: the bar's two first, then the Start Page, the edit dialog's four, and
// a slot's bookmark or edit button by its slot.
constexpr int kBookmarkKey = 100;
constexpr int kEditKey = 400;

int pressKey(BookItem item, int slot)
{
    switch (item) {
    case BookItem::Back:
        return 0;
    case BookItem::Add:
        return 1;
    case BookItem::StartPage:
        return 2;
    case BookItem::EditDelete:
        return 3;
    case BookItem::EditTitle:
        return 4;
    case BookItem::EditUrl:
        return 5;
    case BookItem::EditDone:
        return 6;
    case BookItem::Bookmark:
        return slot >= 0 ? kBookmarkKey + slot : -1;
    case BookItem::Edit:
        return slot >= 0 ? kEditKey + slot : -1;
    default:
        return -1;
    }
}

// What a button's part plays for the state its touch is in: Select while it's held, then Decide if
// it was used or Unselect if not. With the state motion off, Select holds on its last frame and
// nothing follows. A layout without one of the three passes -1 for it.
void playKey(Scene& part, const PressMotion& press, bool motion, bool held, int key, double now, int select, int unselect, int decide)
{
    using Kind = PressMotion::Kind;
    if (!motion) {
        if (held && select >= 0)
            part.animate(select);
        return;
    }
    auto animationOf = [&](Kind kind) { return kind == Kind::Select ? select : kind == Kind::Unselect ? unselect : decide; };
    auto pose = press.pose(key, now, [&](Kind kind) {
        int animation = animationOf(kind);
        return animation < 0 ? 0.0f : static_cast<float>(part.layout().animations[animation].frames);
    });
    if (pose && animationOf(pose->kind) >= 0)
        part.animate(animationOf(pose->kind), pose->frame);
}

} // namespace

BookmarkScreen::BookmarkScreen()
    : m_panel(browser_ui::BookmarkPanel_01::kLayout)
    , m_lifted(browser_ui::BtnBm::kLayout)
    , m_mask(browser_ui::MaskBlack::kLayout)
    , m_dialogBase(browser_ui::DialogBase::kLayout)
    , m_edit(browser_ui::DEditBm::kLayout)
    , m_icons(kPages * kSlotsPerPage + 2)
    , m_iconsFrom(m_icons.size())
    , m_slotRoots(kPages * kSlotsPerPage)
    , m_barMark(browser_ui::BetweenIndicator_00::kLayout)
    , m_frameMark(browser_ui::BetweenIndicator_01::kLayout)
{
}

BookmarkScreen::~BookmarkScreen() = default;

bool BookmarkScreen::visible() const
{
    return m_open || m_closing;
}

namespace {

// A bookmark event's animation in BtnBm, and the frames since it began.
int eventAnimation(BookEvent event)
{
    namespace B = browser_ui::BtnBm;
    return event == BookEvent::Add ? B::Anim_Add : event == BookEvent::Delete ? B::Anim_Delete : B::Anim_SortEnd;
}

float eventFrames(BookEvent event)
{
    return event == BookEvent::None ? 0 : static_cast<float>(browser_ui::BtnBm::kLayout.animations[eventAnimation(event)].frames);
}

float eventFrame(const BookState& state, double now)
{
    return static_cast<float>(std::max(0.0, now - state.eventAt) * kFramesPerMs);
}

} // namespace

bool BookmarkScreen::animating() const
{
    return m_closing || m_turnStart > 0 || m_pressMoving || m_eventMoving || m_liftMoving || (m_open && m_frame < (m_first ? kFirstFrames : kOpenFrames));
}

void BookmarkScreen::pose(const BookState& state, double now)
{
    if (state.open && !m_open) {
        m_open = true;
        m_closing = false;
        m_openedAt = now;
        m_first = state.first;
        m_spread = m_turnTo = state.spread;
        m_turnStart = 0;
    } else if (!state.open && m_open) {
        m_open = false;
        m_closing = true;
        m_closedAt = now;
        m_chose = state.chose;
    }
    m_areas.clear();
    m_mark = { };
    m_sliding = false;
    if (!m_open && !m_closing) {
        m_pressMoving = false;
        m_eventMoving = false;
        m_liftMoving = false;
        return;
    }
    float frame = static_cast<float>((now - (m_open ? m_openedAt : m_closedAt)) * kFramesPerMs);
    if (m_closing && frame >= kCloseFrames) {
        m_closing = false;
        m_pressMoving = false;
        return;
    }
    m_frame = frame;

    // What the bar's buttons play follows what the touch held and used since the last pose.
    if (m_motion) {
        int held = state.pressed == BookItem::Add && state.add != BookAdd::Add ? -1 : pressKey(state.pressed, state.pressedSlot);
        int decided = -1;
        if (state.decidedAt != m_decidedSeen) {
            m_decidedSeen = state.decidedAt;
            decided = pressKey(state.decided, state.decidedSlot);
        }
        m_press.update(held, decided, now);
        if (state.keyedAt != m_keyedSeen) {
            m_keyedSeen = state.keyedAt;
            if (pressKey(state.keyed, -1) >= 0)
                m_press.key(pressKey(state.keyed, -1), false, now);
        }
        m_pressMoving = m_press.running(now);
    }
    m_poseNow = now;
    m_eventMoving = m_motion && m_open && state.event != BookEvent::None && eventFrame(state, now) < eventFrames(state.event);

    // A new spread one away turns a leaf to it. One further, or one asked for mid-turn, shows at
    // once.
    if (m_open) {
        if (m_turnStart > 0 && state.spread != m_turnTo) {
            m_spread = m_turnTo;
            m_turnStart = 0;
        }
        if (m_turnStart == 0 && state.spread != m_spread) {
            m_turnTo = state.spread;
            if (std::abs(state.spread - m_spread) == 1)
                m_turnStart = now;
            else
                m_spread = state.spread;
        }
        if (m_turnStart > 0) {
            m_turnAngle = swung(static_cast<float>((now - m_turnStart) * kFramesPerMs));
            if (m_turnAngle >= 180) {
                m_spread = m_turnTo;
                m_turnStart = 0;
            }
        }
    }

    m_panel.reset();
    poseBook(state, frame);
    poseToolbar(state);
    m_editing = m_open && state.editing >= 0;
    if (m_editing)
        poseDialog(state);
    poseLifted(state);

    // The touch areas, the one on top first.
    auto add = [&](const Scene* scene, int pane, const PanePoint& at, BookItem item, int slot) {
        if (scene)
            m_areas.push_back({ scene->paneRect(pane, at), item, slot });
    };
    if (m_editing) {
        add(m_edit.part(E::L_BtnDeleteBm), browser_ui::BtnDeleteBm::B_BtnDialogClose, m_edit.origin(E::L_BtnDeleteBm, kRootX, kRootY), BookItem::EditDelete, state.editing);
        add(m_edit.part(E::L_PageName), browser_ui::WdwText2Line::B_WdwText, m_edit.origin(E::L_PageName, kRootX, kRootY), BookItem::EditTitle, state.editing);
        add(m_edit.part(E::L_Url), browser_ui::WdwText1Line::B_WdwText, m_edit.origin(E::L_Url, kRootX, kRootY), BookItem::EditUrl, state.editing);
        add(m_edit.part(E::L_BtnDialog), browser_ui::BtnDialog_00::B_BtnDialog, m_edit.origin(E::L_BtnDialog, kRootX, kRootY), BookItem::EditDone, state.editing);
        return;
    }
    if (!m_open)
        return;
    PanePoint coverAt = m_panel.origin(P::L_BookCover, kRootX, kRootY);
    Scene* cover = m_panel.part(P::L_BookCover);
    if (cover) {
        // Only the two pages on top take touches, and none while a leaf turns. The empty slots' frames reach
        // past what they draw, so they go after the arrows and the edges.
        std::vector<Area> blanks;
        if (m_turnStart == 0) {
            struct Top {
                int pane;
                int number;
                bool left;
            };
            const Top tops[] = { { kLeftPages[m_spread], 2 * m_spread + 1, true }, { kRightPages[m_spread + 1], 2 * m_spread + 2, false } };
            for (const auto& top : tops) {
                Scene* page = cover->part(top.pane);
                if (!page)
                    continue;
                PanePoint pageAt = cover->origin(top.pane, coverAt.x, coverAt.y);
                for (int index = 0; index < kSlotsPerPage; ++index) {
                    int slot = (top.number - 1) * kSlotsPerPage + index;
                    PanePoint buttonAt = page->origin(kSlotParts[index], pageAt.x, pageAt.y);
                    m_slotRoots[slot] = buttonAt;
                    if (slot >= static_cast<int>(state.slots.size()) || !state.slots[slot].used || slot == state.lifted) {
                        blanks.push_back({ page->paneRect(kSlotFrames[index], pageAt), BookItem::Blank, slot });
                        continue;
                    }
                    add(page->part(kSlotParts[index]), browser_ui::BtnBm::B_BtnEdit, buttonAt, BookItem::Edit, slot);
                    add(page->part(kSlotParts[index]), browser_ui::BtnBm::B_BtnBm, buttonAt, BookItem::Bookmark, slot);
                }
                if (top.left && m_spread > 0)
                    add(page, G::B_BtnSlide, pageAt, BookItem::TurnBack, -1);
                if (!top.left && m_spread < kSpreads - 1)
                    add(page, G::B_BtnSlide, pageAt, BookItem::TurnForward, -1);
            }
        }
        // The book's outer edges turn like the tabs do, a leaf turning included, and the pages' whole faces take a swipe.
        int at = m_turnStart == 0 ? m_spread : m_turnTo;
        if (at > 0)
            add(cover, C::B_TouchL, coverAt, BookItem::TurnBack, -1);
        if (at < kSpreads - 1)
            add(cover, C::B_TouchR, coverAt, BookItem::TurnForward, -1);
        m_areas.insert(m_areas.end(), blanks.begin(), blanks.end());
        if (m_turnStart == 0) {
            m_slideL = cover->paneRect(C::B_SlideL, coverAt);
            m_slideR = cover->paneRect(C::B_SlideR, coverAt);
            m_sliding = true;
        }
    }
    if (cover)
        add(cover->part(C::L_StartPage), browser_ui::StartPage_2::B_StartPage, cover->origin(C::L_StartPage, coverAt.x, coverAt.y), BookItem::StartPage, -1);
    PanePoint barAt = m_panel.origin(P::L_ToolbarBm, kRootX, kRootY);
    const Scene* bar = m_panel.part(P::L_ToolbarBm);
    add(bar, T::B_BtnQuit, barAt, BookItem::Back, -1);
    add(bar, T::B_BtnBmAdd, barAt, BookItem::Add, -1);
    poseMarks(state);
}

// The slot under the finger carrying a bookmark, from the touch areas just laid out, which leave
// the slots out while a leaf turns.
void BookmarkScreen::poseMarks(const BookState& state)
{
    m_mark = { };
    if (!m_marks || m_liftedSlot < 0)
        return;
    int hovered = -1;
    BookItem item = hit(static_cast<int>(m_liftX), static_cast<int>(m_liftY), hovered);
    if (item != BookItem::Bookmark && item != BookItem::Edit && item != BookItem::Blank)
        return;
    bool empty = hovered >= static_cast<int>(state.slots.size()) || !state.slots[hovered].used;
    m_mark = dropMark(hovered, empty, state.lifted, m_spread);
    if (m_mark.kind == DropMark::Kind::None)
        return;
    const PanePoint& at = m_slotRoots[m_mark.slot];
    m_markX = at.x;
    m_markY = at.y + (m_mark.kind == DropMark::Kind::Frame ? kFrameMarkY : m_mark.below ? kBarMarkBelowY : kBarMarkAboveY);
}

void BookmarkScreen::poseBook(const BookState& state, float frame)
{
    m_panel.animate(m_open ? (m_first ? P::Anim_InFirst : P::Anim_In) : P::Anim_Out, frame);
    // The console browser's string sets the title at half its font's size.
    m_panel.setText(P::T_Title, stockText("Bookmark_Title", { state.owner.empty() ? "???" : state.owner }));
    m_panel.setTextSize(P::T_Title, 0.5f);
    Scene* cover = m_panel.part(P::L_BookCover);
    if (!cover)
        return;
    cover->setText(C::TextBox_00, stockText("Bookmark_TitleFrontPage", { state.owner.empty() ? "???" : state.owner }));
    cover->animate(m_open ? (m_first ? C::Anim_In_First : C::Anim_In) : m_chose ? C::Anim_OutYes : C::Anim_OutNo, frame);
    if (Scene* start = cover->part(C::L_StartPage)) {
        start->setText(browser_ui::StartPage_2::T_Config, stockText("Bookmark_StartPage"));
        namespace S = browser_ui::StartPage_2;
        playKey(*start, m_press, m_motion, state.pressed == BookItem::StartPage, pressKey(BookItem::StartPage, -1), m_poseNow, S::Anim_Select, S::Anim_Unselect,
            S::Anim_Decide);
    }
    // Leaves up to the spread lie on the left and the rest on the right, the one turning in between.
    bool forward = m_turnTo > m_spread;
    int turning = m_turnStart == 0 ? -1 : forward ? m_turnTo : m_spread;
    for (int leaf = 0; leaf <= kSpreads; ++leaf) {
        float angle = leaf <= m_spread ? 0 : 180;
        if (leaf == turning)
            angle = forward ? 180 - m_turnAngle : m_turnAngle;
        if (leaf < kSpreads) {
            bool front = angle < 90;
            cover->setVisible(kLeftPages[leaf], front);
            if (front) {
                if (Scene* page = cover->part(kLeftPages[leaf]))
                    posePage(*page, true, 2 * leaf + 1, state, angle);
            }
        }
        if (leaf > 0) {
            bool back = angle >= 90;
            cover->setVisible(kRightPages[leaf], back);
            if (back) {
                if (Scene* page = cover->part(kRightPages[leaf]))
                    posePage(*page, false, 2 * leaf, state, angle);
            }
        }
    }
}

// number is the page's, 1 to 16. A leaf swinging about the spine shows its face narrowed by the
// cosine of its angle, with no perspective.
void BookmarkScreen::posePage(Scene& page, bool left, int number, const BookState& state, float angle)
{
    namespace B = browser_ui::BtnBm;
    page.setScaleX(G::N_BookPanel, static_cast<float>(std::fabs(std::cos(angle * kPi / 180))));
    page.setText(G::T_PageNumber, std::to_string(number));
    // The tab on the book's first page and on its last has nothing to turn to.
    bool inactive = left ? number == 1 : number == kPages;
    page.setVisible(G::P_BtnSlide, !inactive);
    page.setVisible(G::P_BtnSlideInactive, inactive);
    // The empty slots sit dimmed to 90, and come up to full while a bookmark is lifted to go in one.
    page.animate(state.lifted >= 0 ? G::Anim_Valid : G::Anim_Invalid);
    for (int index = 0; index < kSlotsPerPage; ++index) {
        size_t slot = static_cast<size_t>((number - 1) * kSlotsPerPage + index);
        bool used = slot < state.slots.size() && state.slots[slot].used && static_cast<int>(slot) != state.lifted;
        // A bookmark just deleted stays in its slot for its Delete.
        bool leaving = !used && m_eventMoving && state.event == BookEvent::Delete && state.eventSlot == static_cast<int>(slot);
        page.setVisible(kSlotParts[index], used || leaving);
        page.setVisible(kSlotBlanks[index], !used && !leaving);
        Scene* button = used || leaving ? page.part(kSlotParts[index]) : nullptr;
        if (!button)
            continue;
        const auto& entry = leaving ? state.eventEntry : state.slots[slot];
        button->setText(B::T_BtnBm, cutText(*button, B::T_BtnBm, entry.title, button->width(B::T_BtnBm)));
        button->setImage(B::P_Favicon, iconImage(m_icons, m_iconsFrom, slot, entry.icon));
        if (m_eventMoving && state.eventSlot == static_cast<int>(slot))
            button->animate(eventAnimation(state.event), eventFrame(state, m_poseNow));
        bool mine = state.pressedSlot == static_cast<int>(slot);
        playKey(*button, m_press, m_motion, mine && state.pressed == BookItem::Bookmark, kBookmarkKey + static_cast<int>(slot), m_poseNow, B::Anim_Select,
            B::Anim_Unselect, B::Anim_Decide);
        playKey(*button, m_press, m_motion, mine && state.pressed == BookItem::Edit, kEditKey + static_cast<int>(slot), m_poseNow, B::Anim_EditSelect,
            B::Anim_EditUnselect, B::Anim_EditDecide);
    }
}

void BookmarkScreen::poseToolbar(const BookState& state)
{
    Scene* bar = m_panel.part(P::L_ToolbarBm);
    if (!bar)
        return;
    bar->animate(m_open ? T::Anim_FrameIn : T::Anim_FrameOut, m_frame);
    bar->setText(T::T_Quit, stockText("Bookmark_Toolbar_Back"));
    // The add button's one line, the page's title cut to what its measuring pane holds. The other
    // text panes only measure.
    bar->setVisible(T::T_PageTitle00, false);
    bar->setVisible(T::T_Text00, false);
    bar->setVisible(T::T_PageTitle01, false);
    bar->setVisible(T::T_Text01, false);
    std::string text;
    bool icon = true;
    switch (state.add) {
    case BookAdd::Add:
        text = stockText("Bookmark_AddItem", { cutText(*bar, T::T_PageTitle00, state.addTitle, bar->width(T::T_PageTitle00)) });
        break;
    case BookAdd::SameUrl:
        text = stockText("Bookmark_AddButton_CanNotAddSameUrl", { cutText(*bar, T::T_PageTitle01, state.addTitle, bar->width(T::T_PageTitle01)) });
        break;
    case BookAdd::Full:
        text = stockText("Bookmark_AddButton_CanNotAddFull");
        icon = false;
        break;
    case BookAdd::InvalidUrl:
        text = stockText("Bookmark_AddButton_CanNotAddInvalidUrl");
        icon = false;
        break;
    }
    bar->setText(T::T_BtnAddBm, text);
    bar->setVisible(T::WdwFavicon, icon);
    bar->setVisible(T::P_Favicon, icon);
    bar->setImage(T::P_Favicon, icon ? iconImage(m_icons, m_iconsFrom, m_icons.size() - 2, state.addIcon) : nullptr);
    if (state.add != BookAdd::Add)
        bar->animate(T::Anim_Invalid);
    // The text starts 70 pixels into the contents after the star and the icon, 36 after the star
    // alone, and the contents center in the button.
    float textAt = icon ? 70 : 36;
    if (!icon)
        bar->setX(T::T_BtnAddBm, bar->x(T::T_BtnAddBm) - 34);
    float contents = textAt + bar->textWidth(T::T_BtnAddBm, text);
    bar->setX(T::N_Contents, bar->x(T::N_Contents) + std::floor((bar->width(T::N_CenteringBase) - contents) / 2));
    const std::vector<int> quit { T::W_BtnQuit, T::P_ShadowQuit, T::T_Quit };
    const std::vector<int> addButton { T::W_BtnBmAdd, T::P_ShadowBmAdd, T::N_CenteringBase, T::N_Contents };
    if (m_motion) {
        using Kind = PressMotion::Kind;
        auto animationOf = [](Kind kind) {
            return kind == Kind::Select ? T::Anim_Select : kind == Kind::Unselect ? T::Anim_Unselect : kind == Kind::Decide ? T::Anim_Decide : T::Anim_KeyDecide;
        };
        int key = 0;
        for (const auto& panes : { quit, addButton }) {
            auto pose = m_press.pose(key++, m_poseNow, [&](Kind kind) { return static_cast<float>(T::kLayout.animations[animationOf(kind)].frames); });
            if (pose)
                bar->animate(animationOf(pose->kind), pose->frame, panes);
        }
    } else if (state.pressed == BookItem::Back)
        bar->animate(T::Anim_Select, -1, quit);
    else if (state.pressed == BookItem::Add && state.add == BookAdd::Add)
        bar->animate(T::Anim_Select, -1, addButton);
}

void BookmarkScreen::poseDialog(const BookState& state)
{
    m_mask.reset();
    m_mask.animate(browser_ui::MaskBlack::Anim_In);
    m_dialogBase.reset();
    m_dialogBase.animate(browser_ui::DialogBase::Anim_In);
    m_dialogBase.animate(browser_ui::DialogBase::Anim_ContentsIn);
    m_edit.reset();
    if (Scene* title = m_edit.part(E::L_DialogTitle))
        title->setText(browser_ui::DialogTitle::T_DialogTitle, stockText("Bookmark_EditDialog_Title"));
    if (Scene* remove = m_edit.part(E::L_BtnDeleteBm)) {
        remove->setText(browser_ui::BtnDeleteBm::T_BtnDialogClose, stockText("Bookmark_EditDialog_DeleteItem"));
        namespace D = browser_ui::BtnDeleteBm;
        playKey(*remove, m_press, m_motion, state.pressed == BookItem::EditDelete, pressKey(BookItem::EditDelete, -1), m_poseNow, D::Anim_Select,
            D::Anim_Unselect, D::Anim_Decide);
    }
    if (Scene* name = m_edit.part(E::L_PageName)) {
        namespace W = browser_ui::WdwText2Line;
        name->setText(W::T_TWindow, twoLines(*name, W::T_TWindow, state.editTitle, name->width(W::T_TWindow)));
        name->setImage(W::P_Favicon, iconImage(m_icons, m_iconsFrom, m_icons.size() - 1, state.editIcon));
        playKey(*name, m_press, m_motion, state.pressed == BookItem::EditTitle, pressKey(BookItem::EditTitle, -1), m_poseNow, W::Anim_Select, W::Anim_Unselect, -1);
    }
    if (Scene* url = m_edit.part(E::L_Url)) {
        namespace W = browser_ui::WdwText1Line;
        url->setText(W::T_TWindow, cutText(*url, W::T_TWindow, state.editUrl, url->width(W::T_TWindow)));
        playKey(*url, m_press, m_motion, state.pressed == BookItem::EditUrl, pressKey(BookItem::EditUrl, -1), m_poseNow, W::Anim_Select, W::Anim_Unselect, -1);
    }
    if (Scene* done = m_edit.part(E::L_BtnDialog)) {
        done->setText(browser_ui::BtnDialog_00::T_BtnDialog, stockText("Common_Done"));
        namespace D = browser_ui::BtnDialog_00;
        playKey(*done, m_press, m_motion, state.pressed == BookItem::EditDone, pressKey(BookItem::EditDone, -1), m_poseNow, D::Anim_Select, D::Anim_Unselect,
            D::Anim_Decide);
    }
}

// A bookmark picked up keeps where the finger took it and grows, the first moment it's up.
void BookmarkScreen::poseLifted(const BookState& state)
{
    namespace B = browser_ui::BtnBm;
    bool lifted = m_open && state.lifted >= 0 && state.lifted < static_cast<int>(state.slots.size()) && state.slots[state.lifted].used;
    if (!lifted) {
        m_liftedSlot = -1;
        m_liftMoving = false;
        return;
    }
    if (m_liftedSlot != state.lifted) {
        m_liftedSlot = state.lifted;
        m_liftedAt = m_poseNow;
        m_liftDX = m_slotRoots[state.lifted].x - state.liftX;
        m_liftDY = m_slotRoots[state.lifted].y - state.liftY;
    }
    m_liftX = state.liftX;
    m_liftY = state.liftY;
    const auto& entry = state.slots[state.lifted];
    m_lifted.reset();
    // Picking it up pops it over Sort's 12 frames.
    float sortFrames = static_cast<float>(B::kLayout.animations[B::Anim_Sort].frames);
    float lifting = m_motion ? static_cast<float>(std::max(0.0, m_poseNow - m_liftedAt) * kFramesPerMs) : sortFrames;
    m_liftMoving = lifting < sortFrames;
    m_lifted.animate(B::Anim_Sort, lifting);
    m_lifted.setText(B::T_BtnBm, cutText(m_lifted, B::T_BtnBm, entry.title, m_lifted.width(B::T_BtnBm)));
    m_lifted.setImage(B::P_Favicon, iconImage(m_icons, m_iconsFrom, static_cast<size_t>(state.lifted), entry.icon));
}

const Image* BookmarkScreen::iconImage(std::vector<Image>& images, std::vector<std::shared_ptr<const TabIcon>>& from, size_t index,
    const std::shared_ptr<const TabIcon>& icon)
{
    if (index >= images.size())
        return nullptr;
    if (icon != from[index]) {
        from[index] = icon;
        images[index] = icon ? BiscottiWeb::iconImage(*icon) : Image { };
    }
    return images[index].width ? &images[index] : nullptr;
}

void BookmarkScreen::emit(std::vector<Quad>& quads)
{
    if (!visible())
        return;
    Scene::TextHold hold(m_closing || (m_open && m_frame < (m_first ? kFirstFrames : kOpenFrames)));
    m_panel.emit(quads, kRootX, kRootY);
    if (m_figure.texture >= 0)
        emitMiiFigure(quads, m_figure, m_miiAt);
    else if (m_mii && m_miiMoves)
        emitMiiForm(quads, *m_mii, m_miiAt, m_miiForm, m_miiBook ? &*m_miiBook : nullptr);
    else if (m_mii)
        emitMii(quads, *m_mii, m_miiAt, MiiPlace::Book, { }, m_miiBook ? &*m_miiBook : nullptr);
    if (m_mark.kind != DropMark::Kind::None)
        (m_mark.kind == DropMark::Kind::Frame ? m_frameMark : m_barMark).emit(quads, m_markX, m_markY);
    if (m_liftedSlot >= 0)
        m_lifted.emit(quads, m_liftX + m_liftDX, m_liftY + m_liftDY);
    if (m_editing) {
        m_mask.emit(quads, kRootX, kRootY);
        m_dialogBase.emit(quads, kRootX, kRootY);
        m_edit.emit(quads, kRootX, kRootY);
    }
}

BookTurn::Side BookmarkScreen::slideSide(int x, int y) const
{
    if (!m_sliding)
        return BookTurn::Side::None;
    if (m_slideL.contains(x, y))
        return BookTurn::Side::Left;
    if (m_slideR.contains(x, y))
        return BookTurn::Side::Right;
    return BookTurn::Side::None;
}

BookItem BookmarkScreen::hit(int x, int y, int& slot) const
{
    slot = -1;
    for (const auto& area : m_areas) {
        if (area.rect.contains(x, y)) {
            slot = area.slot;
            return area.item;
        }
    }
    return BookItem::None;
}

} // namespace BiscottiWeb
