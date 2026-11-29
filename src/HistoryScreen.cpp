// HistoryScreen.h's drawing: the rows posed from the list, each of three scenes (the button, its title and its
// address) or one for a heading, the scroll bar and corners from ConfigProxy's layout, and the touch areas.
// Nothing is clipped, as the layouts have no mask, so a row shows at the sides of the title's curved bottom
// above the list and runs off the bottom of the screen below it.

#include "Messages.h"

#include "HistoryScreen.h"
#include "OwnText.h"

#include "BtnBasic_00.h"
#include "BtnCornerLB.h"
#include "BtnCornerRB.h"
#include "BtnScrollBar_01.h"
#include "ConfigProxy.h"
#include "MainDrc.h"
#include "Title_00.h"

#include <algorithm>
#include <cmath>

namespace BiscottiWeb {

namespace {

namespace X = browser_ui::ConfigProxy;
namespace B = browser_ui::BtnBasic_00;
namespace L = browser_ui::BtnCornerLB;
namespace R = browser_ui::BtnCornerRB;
namespace S = browser_ui::BtnScrollBar_01;
namespace T = browser_ui::Title_00;
namespace M = browser_ui::MainDrc;

constexpr double kFramesPerMs = 60 / 1000.0;
constexpr float kRootX = 427;
constexpr float kRootY = 240;
constexpr float kInFrames = 20;
// Where the list's top is on the screen at scroll 0, under the title, and the room left under the last row.
constexpr float kListTop = 104;
constexpr float kListBottom = 16;
// A row's button is this wide, about the middle of the room between the corner and the bar.
constexpr float kRowX = 420;
constexpr float kRowWidth = 560;
// How far the scroll bar's ends sit from its middle, which has Clear under it.
constexpr float kBarEnd = 162;
// A row's text sits this far above and below its button's middle.
constexpr float kTitleLift = 10;
constexpr float kUrlDrop = 14;
constexpr float kTitleSize = 0.9f;
// The address is at TopBar's T_Url size, 16 to BtnBasic_00's 19.5.
constexpr float kUrlSize = 0.82f;
const char* const kEllipsis = "\xe2\x80\xa6";
// Keys for the press motion: the corners and the bar by item, a page by 100 and its row.
constexpr int kRowKey = 100;

float framesSince(double start, double now)
{
    return static_cast<float>(std::max(0.0, now - start) * kFramesPerMs);
}

// What a button's part plays for the state its touch is in: Select while it's held, then Decide if it was
// used or Unselect if not. With the state motion off, Select holds on its last frame and nothing follows.
// A layout without one of the three passes -1 for it.
void playPress(Scene& part, const PressMotion& press, bool motion, bool held, int key, double now, int select, int unselect, int decide)
{
    using Kind = PressMotion::Kind;
    if (!motion) {
        if (held)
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

// text as it fits width in a pane at size, cut with an ellipsis when it doesn't, and set on the scene.
void fitText(Scene& scene, int pane, const std::string& text, float size, float width)
{
    scene.setTextSize(pane, size);
    if (scene.textWidth(pane, text) <= width) {
        scene.setText(pane, text);
        return;
    }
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
    scene.setText(pane, text.substr(0, cuts[low]) + kEllipsis);
}

// A BtnBasic_00 with nothing drawn but its text pane.
void textOnly(Scene& scene)
{
    scene.reset();
    scene.setVisible(B::N_Btn, false);
    scene.setVisible(B::W_Invalid, false);
}

} // namespace

HistoryScreen::HistoryScreen()
    : m_backdrop(M::kLayout)
    , m_fixed(X::kLayout)
    , m_title(T::kLayout)
    , m_thumb(S::kLayout)
    , m_note(B::kLayout)
{
}

Scene& HistoryScreen::pooled(std::vector<std::unique_ptr<Scene>>& pool, size_t index)
{
    if (pool.size() < kPoolSize)
        pool.resize(kPoolSize);
    auto& scene = pool[index % kPoolSize];
    if (!scene)
        scene = std::make_unique<Scene>(B::kLayout);
    return *scene;
}

const std::vector<HistoryRow>& HistoryScreen::rows() const
{
    return m_view.rows ? *m_view.rows : m_none;
}

float HistoryScreen::maxScroll() const
{
    return std::max(0.0f, m_layout.height + kListBottom - kViewport);
}

float HistoryScreen::barTravel() const
{
    return 2 * kBarEnd - S::kLayout.panes[S::B_SlideButton].height;
}

bool HistoryScreen::animating() const
{
    return m_view.open && (m_frame < kInFrames || m_pressMoving);
}

void HistoryScreen::pose(const HistoryView& view, double now)
{
    if (view.open != m_view.open)
        m_start = now;
    float frame = std::min(framesSince(m_start, now), kInFrames);
    bool wasMoving = m_pressMoving;
    if (m_motion && view.open) {
        if (!m_view.open)
            m_press.clear();
        int decided = -1;
        if (view.decidedAt != m_decidedSeen) {
            m_decidedSeen = view.decidedAt;
            decided = view.decided == HistoryItem::Row ? kRowKey + view.decidedRow : view.decided == HistoryItem::None ? -1 : static_cast<int>(view.decided);
        }
        int held = view.pressed == HistoryItem::Row ? kRowKey + view.pressedRow : view.pressed == HistoryItem::None ? -1 : static_cast<int>(view.pressed);
        m_press.update(held, decided, now);
        m_pressMoving = m_press.running(now);
    } else {
        m_press.clear();
        m_pressMoving = false;
    }
    m_now = now;
    if (view == m_view && frame == m_frame && !m_pressMoving && !wasMoving)
        return;
    bool listChanged = view.rows != m_view.rows;
    m_view = view;
    m_frame = frame;
    m_areas.clear();
    m_buttonAt.clear();
    m_titleAt.clear();
    m_urlAt.clear();
    m_headingAt.clear();
    if (listChanged || m_layout.top.size() != rows().size())
        m_layout = historyLayout(rows());
    if (!view.open)
        return;

    m_backdrop.reset();
    for (int pane : { M::N_ScrollIndicators, M::N_Desk, M::N_TouchEffect, M::N_TopBar, M::N_BookmarkPanel, M::N_TabBalloon,
             M::N_Toolbar, M::N_ContextMenu })
        m_backdrop.setVisible(pane, false);

    m_title.reset();
    m_title.animate(T::Anim_In, frame);
    m_title.setText(T::T_Title_00, ownText("Own_History_Title"));

    m_fixed.reset();
    m_fixed.setVisible(X::N_Config, false);
    if (Scene* bar = m_fixed.part(X::L_BtnScrollBar)) {
        bar->animate(S::Anim__70);
        bar->animate(S::Anim_In, frame);
        bar->setVisible(S::N_SlideButton, false);
    }
    m_thumb.reset();
    m_thumb.animate(S::Anim_In, frame);
    playPress(m_thumb, m_press, m_motion, view.pressed == HistoryItem::ScrollBar, static_cast<int>(HistoryItem::ScrollBar), now, S::Anim_Select, S::Anim_Unselect, -1);
    m_thumb.setVisible(S::N_Root, false);
    m_thumb.setVisible(S::N_ScrollBar, false);
    if (Scene* back = m_fixed.part(X::L_BtnCornerLB)) {
        back->animate(L::Anim_In, frame);
        back->setText(L::T_BtnCorner, stockText("Bookmark_Toolbar_Back"));
        playPress(*back, m_press, m_motion, view.pressed == HistoryItem::Back, static_cast<int>(HistoryItem::Back), now, L::Anim_Select, L::Anim_Unselect, L::Anim_Decide);
    }
    if (Scene* clear = m_fixed.part(X::L_BtnCornerRB)) {
        clear->animate(R::Anim_In, frame);
        clear->setText(R::T_BtnCorner, ownText("Own_History_ClearBtn"));
        // The corner's arrow and A mark are Confirm's, and A opens a page here, so only the word stays.
        clear->setVisible(R::P_Forward, false);
        clear->setVisible(R::BtnKeyA_s, false);
        playPress(*clear, m_press, m_motion, view.pressed == HistoryItem::Clear, static_cast<int>(HistoryItem::Clear), now, R::Anim_Select, R::Anim_Unselect, R::Anim_Decide);
    }

    makeFixedAreas();
    const auto& list = rows();
    float scroll = std::clamp(view.scroll, 0.0f, maxScroll());
    for (size_t index = 0; index < list.size(); ++index) {
        float height = list[index].heading ? kHistoryHeadingHeight : kHistoryRowHeight;
        float top = kListTop + m_layout.top[index] - scroll;
        // Rows wholly above the title's bottom or below the screen aren't drawn.
        if (top + height < 60 || top > 480)
            continue;
        float center = top + height / 2;
        if (list[index].heading)
            poseHeading(index, list[index], center);
        else
            poseRow(static_cast<int>(index), list[index], center, static_cast<int>(index) == view.cursor, now);
    }
    m_areas.push_back({ m_fixed.paneRect(X::B_ScrollArea, kRootX, kRootY), HistoryItem::ScrollArea, -1 });
    if (list.empty()) {
        textOnly(m_note);
        m_note.setText(B::T_BtnBasic_00, ownText("Own_History_Empty"));
    }
}

void HistoryScreen::addArea(Scene& scene, int part, int bounds, HistoryItem item)
{
    Scene* inner = scene.part(part);
    if (!inner)
        return;
    PanePoint at = scene.origin(part, kRootX, kRootY);
    // paneRect places a part's panes at scale 1, so its rect is scaled about the part's root for the part's magnify.
    PaneRect rect = inner->paneRect(bounds, at.x, at.y);
    float left = at.x + (rect.x - at.x) * at.scaleX;
    float top = at.y + (rect.y - at.y) * at.scaleY;
    m_areas.push_back({ { static_cast<int>(std::lround(left)), static_cast<int>(std::lround(top)), static_cast<int>(std::lround(rect.width * at.scaleX)),
                            static_cast<int>(std::lround(rect.height * at.scaleY)) },
        item, -1 });
}

// The parts that stay put, in front of the rows: the title's banner, which a touch goes nowhere on, the
// corners and the bar, end to end and as wide as the thumb's touch box.
void HistoryScreen::makeFixedAreas()
{
    m_areas.push_back({ m_title.paneRect(T::B_Title_00, kRootX, kRootY), HistoryItem::None, -1 });
    addArea(m_fixed, X::L_BtnCornerLB, L::B_BtnCorner_00, HistoryItem::Back);
    addArea(m_fixed, X::L_BtnCornerLB, L::B_BtnCorner_01, HistoryItem::Back);
    addArea(m_fixed, X::L_BtnCornerRB, R::B_BtnCorner_00, HistoryItem::Clear);
    addArea(m_fixed, X::L_BtnCornerRB, R::B_BtnCorner_01, HistoryItem::Clear);
    const auto& box = S::kLayout.panes[S::B_SlideButton];
    PanePoint bar = m_fixed.origin(X::L_BtnScrollBar, kRootX, kRootY);
    m_areas.push_back({ { static_cast<int>(std::lround(bar.x + box.x - box.width / 2)), static_cast<int>(std::lround(bar.y - kBarEnd)),
                            static_cast<int>(box.width), static_cast<int>(2 * kBarEnd) },
        HistoryItem::ScrollBar, -1 });
}

void HistoryScreen::poseRow(int index, const HistoryRow& row, float center, bool lit, double now)
{
    float widen = kRowWidth - 350;
    Scene& button = pooled(m_buttons, index);
    button.reset();
    button.setVisible(B::N_Text, false);
    for (int pane : { int(B::W_BtnS), int(B::W_BtnL), int(B::W_Btn), int(B::W_Invalid) })
        button.setWidth(pane, button.width(pane) + widen);
    bool held = m_view.pressed == HistoryItem::Row && m_view.pressedRow == index;
    if (lit && !held)
        button.animate(B::Anim_Select);
    else
        playPress(button, m_press, m_motion, held, kRowKey + index, now, B::Anim_Select, B::Anim_Unselect, B::Anim_Decide);
    m_buttonAt.push_back({ &button, kRowX, center });

    float box = kRowWidth - 48;
    Scene& title = pooled(m_titles, index);
    textOnly(title);
    title.setWidth(B::T_BtnBasic_00, box);
    fitText(title, B::T_BtnBasic_00, row.label, kTitleSize, box);
    m_titleAt.push_back({ &title, kRowX, center - kTitleLift });

    Scene& url = pooled(m_urls, index);
    textOnly(url);
    url.setWidth(B::T_BtnBasic_00, box);
    fitText(url, B::T_BtnBasic_00, row.url, kUrlSize, box);
    m_urlAt.push_back({ &url, kRowX, center + kUrlDrop });

    // The button's touch box is the row's whole height, so a touch between two rows lands on one of them.
    m_areas.push_back({ { static_cast<int>(std::lround(kRowX - kRowWidth / 2)), static_cast<int>(std::lround(center - kHistoryRowHeight / 2)),
                            static_cast<int>(kRowWidth), static_cast<int>(kHistoryRowHeight) },
        HistoryItem::Row, index });
}

void HistoryScreen::poseHeading(size_t index, const HistoryRow& row, float center)
{
    Scene& heading = pooled(m_headings, index);
    textOnly(heading);
    float box = kRowWidth;
    heading.setWidth(B::T_BtnBasic_00, box);
    fitText(heading, B::T_BtnBasic_00, row.label, 1, box);
    // Left aligned with the rows' buttons: the text's pane is centered, so it goes half its width right.
    float left = kRowX - kRowWidth / 2 + 8;
    m_headingAt.push_back({ &heading, left + std::min(box, heading.textWidth(B::T_BtnBasic_00, row.label)) / 2, center });
}

void HistoryScreen::emit(std::vector<Quad>& quads)
{
    if (!m_view.open)
        return;
    Scene::TextHold hold(m_frame < kInFrames);
    m_backdrop.emit(quads, kRootX, kRootY);
    for (size_t row = 0; row < m_buttonAt.size(); ++row) {
        m_buttonAt[row].scene->emit(quads, m_buttonAt[row].x, m_buttonAt[row].y);
        m_titleAt[row].scene->emit(quads, m_titleAt[row].x, m_titleAt[row].y);
        m_urlAt[row].scene->emit(quads, m_urlAt[row].x, m_urlAt[row].y);
    }
    for (const Placed& heading : m_headingAt)
        heading.scene->emit(quads, heading.x, heading.y);
    if (rows().empty())
        m_note.emit(quads, kRootX - 30, kRootY);
    m_fixed.emit(quads, kRootX, kRootY);

    // The thumb runs from the bar's top end to its bottom one, its touch box meeting each end.
    const auto& box = S::kLayout.panes[S::B_SlideButton];
    float first = -kBarEnd + box.height / 2 - box.y;
    float last = kBarEnd - box.height / 2 - box.y;
    float travel = maxScroll() > 0 ? std::clamp(m_view.scroll / maxScroll(), 0.0f, 1.0f) : 0;
    PanePoint bar = m_fixed.origin(X::L_BtnScrollBar, kRootX, kRootY);
    m_thumb.emit(quads, bar.x, bar.y + first + (last - first) * travel);
    m_title.emit(quads, kRootX, kRootY);
}

HistoryItem HistoryScreen::hit(int x, int y, int& row) const
{
    row = -1;
    for (const Area& area : m_areas) {
        if (area.rect.contains(x, y)) {
            row = area.row;
            return area.item;
        }
    }
    return HistoryItem::None;
}

} // namespace BiscottiWeb
