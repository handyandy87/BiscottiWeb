// Shell.h's drawing: the console browser's own layouts for the bars and the TV, posed from the
// state, and Cairo for the dialogs, lists and the strip of tabs.

#include "Shell.h"

#include "Messages.h"
#include "PadNav.h"

#include "BtnDialog_00.h"
#include "BtnTab.h"
#include "BtnTabAdd.h"
#include "DialogKinds.h"
#include "SearchSuggest.h"
#include "SuspendedBalloon.h"
#include "DummyTopBarDrc.h"
#include "InformationBoard.h"
#include "MainDrc.h"
#include "MainTv.h"
#include "FieldCaretModel.h"
#include "Mii.h"
#include "PaneBlend.h"
#include "ProgBarTv.h"
#include "Tab.h"
#include "Toolbar.h"
#include "TopBar.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <limits>

namespace BiscottiWeb {

namespace {

constexpr double kPi = 3.14159265358979323846;
const char* const kEllipsis = "\xe2\x80\xa6";

void setColor(cairo_t* cr, uint32_t rgb, double alpha = 1)
{
    cairo_set_source_rgba(cr, ((rgb >> 16) & 0xff) / 255.0, ((rgb >> 8) & 0xff) / 255.0, (rgb & 0xff) / 255.0, alpha);
}

void setGradient(cairo_t* cr, double top, double bottom, uint32_t from, uint32_t to)
{
    cairo_pattern_t* pattern = cairo_pattern_create_linear(0, top, 0, bottom);
    cairo_pattern_add_color_stop_rgb(pattern, 0, ((from >> 16) & 0xff) / 255.0, ((from >> 8) & 0xff) / 255.0, (from & 0xff) / 255.0);
    cairo_pattern_add_color_stop_rgb(pattern, 1, ((to >> 16) & 0xff) / 255.0, ((to >> 8) & 0xff) / 255.0, (to & 0xff) / 255.0);
    cairo_set_source(cr, pattern);
    cairo_pattern_destroy(pattern);
}

// A rectangle with each corner rounded by its own radius, clockwise from the top left.
void roundedRect(cairo_t* cr, double x, double y, double width, double height, double topLeft, double topRight, double bottomRight, double bottomLeft)
{
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + width - topRight, y + topRight, topRight, -kPi / 2, 0);
    cairo_arc(cr, x + width - bottomRight, y + height - bottomRight, bottomRight, 0, kPi / 2);
    cairo_arc(cr, x + bottomLeft, y + height - bottomLeft, bottomLeft, kPi / 2, kPi);
    cairo_arc(cr, x + topLeft, y + topLeft, topLeft, kPi, 3 * kPi / 2);
    cairo_close_path(cr);
}

void roundedRect(cairo_t* cr, double x, double y, double width, double height, double radius)
{
    roundedRect(cr, x, y, width, height, radius, radius, radius, radius);
}

// Empties part of an overlay, so the page shows through there.
void clear(cairo_t* cr, double x, double y, double width, double height)
{
    cairo_save(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_rectangle(cr, x, y, width, height);
    cairo_fill(cr);
    cairo_restore(cr);
}

// Text in the console's own font, which fontconfig hands out for sans-serif once the engine has
// started.
void setFont(cairo_t* cr, double size, bool bold = false)
{
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
}

double textWidth(cairo_t* cr, const std::string& text)
{
    cairo_text_extents_t extents;
    cairo_text_extents(cr, text.c_str(), &extents);
    return extents.x_advance;
}

// The start of the UTF-8 character at, or the one it's inside.
size_t characterStart(const std::string& text, size_t at)
{
    if (at >= text.size())
        return text.size();
    while (at > 0 && (static_cast<unsigned char>(text[at]) & 0xc0) == 0x80)
        --at;
    return at;
}

// As much of text as fits in width with an ellipsis after it, found by halves since each try
// measures the text again.
std::string withEllipsis(cairo_t* cr, const std::string& text, double width)
{
    // Each place the text can be cut: before it, and after each whole character.
    std::vector<size_t> cuts { 0 };
    for (size_t at = 1; at <= text.size(); ++at) {
        if (at == text.size() || (static_cast<unsigned char>(text[at]) & 0xc0) != 0x80)
            cuts.push_back(at);
    }
    size_t low = 0;
    size_t high = cuts.size() - 1;
    while (low < high) {
        size_t middle = (low + high + 1) / 2;
        if (textWidth(cr, text.substr(0, cuts[middle]) + kEllipsis) <= width)
            low = middle;
        else
            high = middle - 1;
    }
    return text.substr(0, cuts[low]) + kEllipsis;
}

// text, or as much of it as fits in width with an ellipsis, when it doesn't.
std::string fitText(cairo_t* cr, const std::string& text, double width)
{
    if (textWidth(cr, text) <= width)
        return text;
    // Nothing longer than this fits across either screen.
    return withEllipsis(cr, text.substr(0, characterStart(text, 240)), width);
}

// Draws text with its left end at x and its middle at middle.
void drawText(cairo_t* cr, const std::string& text, double x, double middle)
{
    cairo_font_extents_t font;
    cairo_font_extents(cr, &font);
    cairo_move_to(cr, x, middle + (font.ascent - font.descent) / 2);
    cairo_show_text(cr, text.c_str());
}

void drawCentered(cairo_t* cr, const std::string& text, double center, double middle)
{
    drawText(cr, text, center - textWidth(cr, text) / 2, middle);
}

// text in lines no wider than width: broken at spaces, between characters inside a word too wide
// for a line, and at the line breaks it has. At most maxLines, the last one ending in an ellipsis
// when that cuts it short.
std::vector<std::string> wrapText(cairo_t* cr, const std::string& text, double width, size_t maxLines)
{
    std::vector<std::string> lines;
    std::string line;
    auto addLongWord = [&](const std::string& word) {
        size_t at = 0;
        while (at < word.size()) {
            size_t next = at + 1;
            while (next < word.size() && (static_cast<unsigned char>(word[next]) & 0xc0) == 0x80)
                ++next;
            std::string character = word.substr(at, next - at);
            if (!line.empty() && textWidth(cr, line + character) > width) {
                lines.push_back(line);
                line.clear();
            }
            line += character;
            at = next;
        }
    };
    size_t at = 0;
    while (at <= text.size()) {
        size_t paragraphEnd = text.find('\n', at);
        if (paragraphEnd == std::string::npos)
            paragraphEnd = text.size();
        size_t wordStart = at;
        while (wordStart < paragraphEnd) {
            size_t wordEnd = text.find(' ', wordStart);
            if (wordEnd == std::string::npos || wordEnd > paragraphEnd)
                wordEnd = paragraphEnd;
            std::string word = text.substr(wordStart, wordEnd - wordStart);
            if (!word.empty()) {
                std::string candidate = line.empty() ? word : line + " " + word;
                if (textWidth(cr, candidate) <= width)
                    line = candidate;
                else {
                    if (!line.empty()) {
                        lines.push_back(line);
                        line.clear();
                    }
                    if (textWidth(cr, word) <= width)
                        line = word;
                    else
                        addLongWord(word);
                }
            }
            wordStart = wordEnd + 1;
        }
        lines.push_back(line);
        line.clear();
        at = paragraphEnd + 1;
    }
    if (lines.size() > maxLines) {
        lines.resize(maxLines);
        lines.back() = withEllipsis(cr, lines.back(), width);
    }
    return lines;
}

bool sameItems(const std::vector<Biscotti::PopupItem>& a, const std::vector<Biscotti::PopupItem>& b)
{
    if (a.size() != b.size())
        return false;
    for (size_t index = 0; index < a.size(); ++index) {
        if (a[index].kind != b[index].kind || a[index].text != b[index].text || a[index].enabled != b[index].enabled)
            return false;
    }
    return true;
}

// Layout animations move a frame each 60th of a second.
constexpr double kFramesPerMs = 60 / 1000.0;

float frames(const Scene& scene, int animation)
{
    return static_cast<float>(scene.layout().animations[animation].frames);
}

// Whether the button does anything for a touch that lets go on it.
bool usable(const ShellState& state, Target target)
{
    switch (target) {
    case Target::Back:
        return state.canGoBack;
    case Target::Forward:
        return state.canGoForward;
    case Target::ZoomOut:
        return state.canZoomOut;
    case Target::ZoomIn:
        return state.canZoomIn;
    default:
        return true;
    }
}

bool onTopBar(Target target)
{
    return target == Target::Close || target == Target::Settings || target == Target::StartPage || target == Target::PageInfo
        || target == Target::Address || target == Target::StopReload;
}

bool onStrip(Target target)
{
    return target == Target::StripTab || target == Target::StripClose || target == Target::StripAdd;
}

bool onToolbar(Target target)
{
    return target == Target::Bookmarks || target == Target::Back || target == Target::Forward || target == Target::ZoomOut
        || target == Target::ZoomIn || target == Target::Tabs || target == Target::Search;
}

} // namespace

static bool s_premultipliedIcons = false;

void setPremultipliedIcons(bool premultiplied)
{
    s_premultipliedIcons = premultiplied;
}

Image iconImage(const TabIcon& icon)
{
    Image image;
    image.width = icon.width;
    image.height = icon.height;
    image.serial = newImageSerial();
    image.premultiplied = s_premultipliedIcons;
    image.rgba.resize(icon.pixels.size() * 4);
    iconBytes(icon.pixels.data(), icon.pixels.size(), image.premultiplied, image.rgba.data());
    return image;
}

Shell::Shell(Present::Screen& screen, ChromeLayer& layer, int tvWidth, int tvHeight)
    : m_screen(screen)
    , m_layer(layer)
    , m_tvWidth(tvWidth)
    , m_tvHeight(tvHeight)
    , m_topBar(browser_ui::TopBar::kLayout)
    , m_toolbar(browser_ui::Toolbar::kLayout)
    , m_balloon(browser_ui::Tab::kLayout)
    , m_progress(browser_ui::ProgBarTv::kLayout)
    , m_board(browser_ui::InformationBoard::kLayout)
    , m_dialogButton(browser_ui::BtnDialog_00::kLayout)
{
    m_gamePad = cairo_image_surface_create_for_data(reinterpret_cast<unsigned char*>(screen.overlayPixels(false)),
        CAIRO_FORMAT_ARGB32, kGamePadWidth, kGamePadHeight, screen.overlayStride(false));
    // The bars go where the GamePad screen's layout has its parts, and the TV's bar where the TV
    // screen's has its.
    Scene gamePad(browser_ui::MainDrc::kLayout);
    // The top bar goes where the console browser's stand-in for it, the one it shows while the
    // real one loads, has its N_Trans, which is higher than MainDrc's L_TopBar, the band flush with
    // the screen's top edge.
    m_topBarAt = Scene(browser_ui::DummyTopBarDrc::kLayout).origin(browser_ui::DummyTopBarDrc::N_Trans, kGamePadWidth / 2.0f, kGamePadHeight / 2.0f);
    m_toolbarAt = gamePad.origin(browser_ui::MainDrc::L_Toolbar, kGamePadWidth / 2.0f, kGamePadHeight / 2.0f);
    m_balloonAt = gamePad.origin(browser_ui::MainDrc::N_TabBalloon, kGamePadWidth / 2.0f, kGamePadHeight / 2.0f);
    Scene tv(browser_ui::MainTv::kLayout);
    m_progressAt = tv.origin(browser_ui::MainTv::L_ProgBar, tvWidth / 2.0f, tvHeight / 2.0f);
}

Shell::~Shell()
{
    cairo_surface_destroy(m_gamePad);
}

void Shell::setMii(const Image* mii)
{
    m_mii = mii;
    // The book's Mii stands where the toolbar's does at rest.
    Scene toolbar(browser_ui::Toolbar::kLayout);
    m_book.setMii(mii, toolbar.origin(browser_ui::Toolbar::N_AnimMii, m_toolbarAt.x, m_toolbarAt.y));
}

void Shell::setMiiBook(int favoriteColor)
{
    m_miiBook = MiiBookStyle { favoriteColor, false };
    m_book.setMiiBook(favoriteColor);
}

void Shell::setMiiFigure(const MiiFigureQuad& figure, std::function<void(bool)> shown)
{
    if (m_figureOn && m_figureShown)
        m_figureShown(false);
    m_figureOn = false;
    m_figure = figure;
    m_figureShown = std::move(shown);
    m_book.setMiiFigure(figure);
    m_figureChanged = true;
}

bool Shell::animating() const
{
    return sliding() || miiMoving() || m_loading.moving(m_drawn.loading) || m_figureChanged || m_drawn.addressEditing || m_padMoving || m_dialogPressMoving || m_stripMoving || m_tvMoving;
}

bool Shell::miiMoving() const
{
    if (!m_mii || !m_miiSway || m_figure.texture >= 0)
        return false;
    // With the motion on the book's Mii repeats while the book is open.
    if (m_miiMotion && m_book.visible())
        return true;
    return !m_drawn.toolbarHidden && !m_book.visible();
}

bool Shell::sliding() const
{
    return (m_slideStart > 0 && m_slideFrame < m_topBar.layout().animations[browser_ui::TopBar::Anim_BtnIn].frames) || m_book.animating() || m_settings.animating() || m_history.animating()
        || m_dialogMotion.moving() || m_curtain.animating() || m_curtain.showing() || m_toolbarSliding || m_dropdownMoving;
}

void Shell::setStockDropdown(bool on)
{
    m_dropdown = on ? std::make_unique<Dropdown>() : nullptr;
    if (m_dropdown)
        m_dropdown->setStateMotion(m_motionOn);
}

void Shell::draw(const ShellState& state, double now)
{
    bool first = !m_drawnOnce;
    bool pressChanged = state.pressed != m_drawn.pressed;
    m_now = now;
    // What a button plays is decided by what the touch held and used since the last draw. A button
    // that can't be used goes on to Unselect, not Decide.
    float tabIn = frames(m_balloon, browser_ui::Tab::Anim_In);
    float tabOut = frames(m_balloon, browser_ui::Tab::Anim_Out);
    float tabTips = frames(m_toolbar, browser_ui::Toolbar::Anim_TabOpen);
    float tabTipsDecide = frames(m_toolbar, browser_ui::Toolbar::Anim_TabOpenDecide);
    bool padDraw = false;
    bool stripDraw = false;
    bool stripShown = state.tabStrip;
    if (m_motionOn) {
        int decided = -1;
        if (state.decidedAt != m_drawn.decidedAt && (onTopBar(state.decided) || onToolbar(state.decided) || state.decided == Target::StripAdd)
            && usable(state, state.decided))
            decided = static_cast<int>(state.decided);
        // A tab closed takes its close button's press with it, so the next one doesn't play it.
        if (state.tabs.size() != m_drawn.tabs.size())
            m_press.drop(static_cast<int>(Target::StripClose));
        m_press.update(state.pressed == Target::None ? -1 : static_cast<int>(state.pressed), decided, now);
        // A GamePad button pressing a toolbar button plays KeyDecide, or KeyInvalid when it can't act.
        if (state.keyedAt != m_drawn.keyedAt && onToolbar(state.keyed))
            m_press.key(static_cast<int>(state.keyed), state.keyedInvalid, now);
        // A strip that came up from a touch on the tab button flips its mark over TabOpenDecide, the
        // button's Decide landing as it starts.
        if (state.tabStrip && !m_drawn.tabStrip)
            m_tipsDecided = decided == static_cast<int>(Target::Tabs);
        m_padMoving = m_press.running(now);
        padDraw = m_padMoving || m_padMoved;
        m_padMoved = m_padMoving;
        m_stripMotion.update(state.tabStrip, now, first);
        m_tipsMotion.update(state.tabStrip, now, first);
        stripShown = m_stripMotion.visible(now, tabIn, tabOut);
        bool spinning = stripShown && std::any_of(state.tabs.begin(), state.tabs.end(), [](const TabInfo& tab) { return tab.loading; });
        m_stripMoving = m_stripMotion.moving(now, tabIn, tabOut, false) || m_tipsMotion.moving(now, m_tipsDecided ? tabTipsDecide : tabTips, tabTips, false) || spinning;
        stripDraw = m_stripMoving || m_stripMoved;
        m_stripMoved = m_stripMoving;
    }
    // A dialog's buttons play Select while a finger holds one and Unselect when it slides off.
    if (m_motionOn && !state.dialog.empty()) {
        if (state.dialog != m_drawn.dialog || state.dialogButtons != m_drawn.dialogButtons)
            m_dialogPress.clear();
        m_dialogPress.update(state.dialogPressed, -1, now);
        m_dialogPressMoving = m_dialogPress.running(now);
    } else {
        m_dialogPress.clear();
        m_dialogPressMoving = false;
    }
    bool dialogPressDraw = m_dialogPressMoving || m_dialogPressMoved || state.dialogPressed != m_drawn.dialogPressed;
    m_dialogPressMoved = m_dialogPressMoving;
    // Going between the start page and a web page slides one pair of corner buttons out and the
    // other in, from the start again when it turns back partway.
    bool sliding = this->sliding();
    // The top bar's own slide, which a draw runs one more frame past the last. The rest of what
    // slides doesn't move it, so it isn't posed again for them.
    bool barSliding = m_slideStart > 0 && m_slideFrame < m_topBar.layout().animations[browser_ui::TopBar::Anim_BtnIn].frames;
    bool addressSwitched = !first && state.address.empty() != m_drawn.address.empty();
    if (addressSwitched) {
        m_slideStart = now;
        sliding = true;
    }
    if (sliding)
        m_slideFrame = static_cast<float>((now - m_slideStart) * kFramesPerMs);
    bool loadMoving = m_loading.moving(state.loading);
    m_loading.step(state.loading, now, m_motionOn);
    bool topBar = first || barSliding || loadMoving || addressSwitched || state.addressEditing || state.addressEditing != m_drawn.addressEditing || state.address != m_drawn.address || state.loading != m_drawn.loading || state.progress != m_drawn.progress
        || state.security != m_drawn.security || state.icon != m_drawn.icon
        || (pressChanged && (onTopBar(state.pressed) || onTopBar(m_drawn.pressed))) || padDraw;
    bool toolbar = first || state.canGoBack != m_drawn.canGoBack || state.canGoForward != m_drawn.canGoForward
        || state.canZoomOut != m_drawn.canZoomOut || state.canZoomIn != m_drawn.canZoomIn || state.tabs.size() != m_drawn.tabs.size()
        || state.tabStrip != m_drawn.tabStrip || (pressChanged && (onToolbar(state.pressed) || onToolbar(m_drawn.pressed)))
        || state.toolbarHidden != m_drawn.toolbarHidden || m_toolbarSliding || padDraw || stripDraw;
    if (!first && state.toolbarHidden != m_drawn.toolbarHidden)
        m_toolbarSince = now;
    if (m_toolbarSince > 0) {
        auto& slide = m_toolbar.layout().animations[state.toolbarHidden ? browser_ui::Toolbar::Anim_FrameOut : browser_ui::Toolbar::Anim_FrameIn];
        m_toolbarFrame = std::min<float>((now - m_toolbarSince) * kFramesPerMs, slide.frames);
        m_toolbarSliding = m_toolbarFrame < slide.frames;
    }
    bool strip = state.tabStrip != m_drawn.tabStrip || stripDraw || (padDraw && stripShown)
        || (state.tabStrip
            && (state.tabs != m_drawn.tabs || state.currentTab != m_drawn.currentTab || state.canAddTab != m_drawn.canAddTab
                || (pressChanged && (onStrip(state.pressed) || onStrip(m_drawn.pressed)))));
    bool newDialog = first || state.dialog != m_drawn.dialog || state.dialogButtons != m_drawn.dialogButtons || state.dialogTitle != m_drawn.dialogTitle
        || state.dialogCheck != m_drawn.dialogCheck;
    bool dialogChanged = newDialog || state.dialogField != m_drawn.dialogField || state.promptCursor != m_drawn.promptCursor || state.promptScroll != m_drawn.promptScroll || state.form != m_drawn.form
        || (!state.dialog.empty() && (state.dialogCursor != m_drawn.dialogCursor || dialogPressDraw));
    bool middle = dialogChanged || !sameItems(state.list, m_drawn.list) || state.listChosen != m_drawn.listChosen || state.listHighlight != m_drawn.listHighlight
        || state.listTop != m_drawn.listTop || state.balloon != m_drawn.balloon || state.search != m_drawn.search || m_dialogMotion.moving();
    // A new question comes up, and one answered goes the way its answer says.
    if (newDialog && !state.dialog.empty())
        m_dialogMotion.start(DialogMotion::Kind::In, now);
    else if (newDialog && !m_drawn.dialog.empty()) {
        bool yes = state.dialogAnswer >= 0 && state.dialogAnswer + 1 == static_cast<int>(m_drawn.dialogButtons.size());
        m_dialogMotion.start(yes ? DialogMotion::Kind::OutYes : DialogMotion::Kind::OutNo, now);
    }
    bool book = state.book != m_drawn.book || m_book.animating();
    bool settings = state.settings != m_drawn.settings || m_settings.animating();
    bool history = state.history != m_drawn.history || m_history.animating();
    bool tv = first || state.loading != m_drawn.loading || state.progress != m_drawn.progress || state.tvNotice != m_drawn.tvNotice
        || state.title != m_drawn.title || state.address != m_drawn.address;
    bool overlay = state.pageOverlay != m_drawn.pageOverlay || state.player != m_drawn.player || state.viewer != m_drawn.viewer || state.manual != m_drawn.manual;
    // The stock list draws with the shell's layer, not in the middle.
    bool list = false;
    if (m_dropdown) {
        list = !sameItems(state.list, m_drawn.list) || state.listChosen != m_drawn.listChosen || state.listHighlight != m_drawn.listHighlight
            || state.listTop != m_drawn.listTop || state.listPressed != m_drawn.listPressed || state.listThumb != m_drawn.listThumb || m_dropdownMoving;
        if (list)
            m_dropdown->update(state.list, state.listChosen, state.listHighlight, state.listTop, state.listPicked, state.listPressed, state.listThumb, now);
        m_dropdownMoving = m_dropdown->moving(now);
        DropdownGeometry geometry(static_cast<int>(state.list.size()));
        auto window = geometry.window();
        auto rows = geometry.rowsBox();
        m_listBox = state.list.empty() ? Box { } : Box { double(window.x), double(window.y), double(window.width), double(window.height) };
        m_listRowsBox = state.list.empty() ? Box { } : Box { double(rows.x), double(rows.y), double(rows.width), double(rows.height) };
    }
    bool player = state.player != ShellState::Player::None && m_player;
    // The TV's load bar and notice board slide in and out, and the board's sheen repeats.
    float barIn = frames(m_progress, browser_ui::ProgBarTv::Anim_In);
    float barOut = frames(m_progress, browser_ui::ProgBarTv::Anim_Out);
    float boardIn = frames(m_board, browser_ui::InformationBoard::Anim_In);
    float boardOut = frames(m_board, browser_ui::InformationBoard::Anim_Out);
    if (m_motionOn) {
        m_barMotion.update(state.loading && !player, now, first);
        m_boardMotion.update(!state.tvNotice.empty(), now, first);
        m_tvMoving = m_barMotion.moving(now, barIn, barOut, false) || m_boardMotion.moving(now, boardIn, boardOut, true);
        tv = tv || m_tvMoving || m_tvMoved;
        m_tvMoved = m_tvMoving;
    }
    if (state.curtain != m_drawn.curtain)
        m_curtain.set(state.curtain, now, state.curtainAtRest);
    bool show = state.curtainShowAt >= 0;
    bool showChanged = state.curtainShowAt != m_drawn.curtainShowAt;
    if (show || showChanged) {
        double released = state.curtainShowReleasedAt >= 0 ? (state.curtainShowReleasedAt - state.curtainShowAt) * kFramesPerMs : -1;
        m_curtain.poseShow(show ? (now - state.curtainShowAt) * kFramesPerMs : -1, released);
    }
    bool curtain = m_curtain.animating() || show || showChanged;
    if (m_curtain.animating())
        m_curtain.pose(now);
    // What hit() goes by from here on: what's on the screen.
    m_drawn = state;
    m_drawnOnce = true;

    // The GamePad's layer: the page's overlay, the balloon of tabs, the toolbar over its base, and
    // the top bar. The book goes over the top bar, its panel darkening it with the page, and in the
    // toolbar's place.
    if (topBar || toolbar || strip || book || settings || history || overlay || curtain || miiMoving() || m_figureChanged || list) {
        m_figureChanged = false;
        if (topBar)
            poseTopBar(state, m_slideStart > 0 ? m_slideFrame : -1);
        if (toolbar)
            poseToolbar(state);
        m_stripTabRects.clear();
        m_stripCloseRect = { };
        m_stripAddRect = { };
        m_stripRect = { };
        std::vector<Quad> quads;
        if (m_pageOverlay)
            m_pageOverlay(false, quads);
        if (stripShown) {
            poseStrip(state);
            // Going out, it takes no touches.
            if (!state.tabStrip) {
                m_stripTabRects.clear();
                m_stripCloseRect = { };
                m_stripAddRect = { };
                m_stripRect = { };
            }
            m_balloon.emit(quads, m_balloonAt.x, m_balloonAt.y);
        }
        if (book)
            m_book.pose(state.book, now);
        MiiForm miiForm = m_miiMove.form(now, m_miiTapped);
        m_book.setMiiForm(m_miiMotion && m_miiSway ? &miiForm : nullptr);
        if (!m_book.visible() && !state.manual) {
            m_toolbarQuads.emit(quads, m_toolbar, m_toolbarAt.x, m_toolbarAt.y);
            PanePoint miiAt = m_toolbar.origin(browser_ui::Toolbar::N_AnimMii, m_toolbarAt.x, m_toolbarAt.y);
            if (m_figure.texture >= 0)
                emitMiiFigure(quads, m_figure, miiAt);
            else if (m_mii && m_miiMotion && m_miiSway)
                emitMiiForm(quads, *m_mii, miiAt, miiForm, m_miiBook ? &*m_miiBook : nullptr);
            else if (m_mii)
                emitMii(quads, *m_mii, miiAt, MiiPlace::Toolbar, m_miiSway ? miiPose(now, m_miiTapped) : MiiPose { },
                    m_miiBook ? &*m_miiBook : nullptr);
        }
        m_topBarQuads.emit(quads, m_topBar, m_topBarAt.x, m_topBarAt.y);
        if (state.addressEditing)
            emitAddressCaret(quads, state, now);
        m_curtain.emitGamePad(quads);
        m_book.emit(quads);
        if (settings)
            m_settings.pose(state.settings, now);
        if (state.settings.page != SettingsPage::None || m_settings.leaving()) {
            quads.clear();
            m_settings.emit(quads);
        }
        if (history)
            m_history.pose(state.history, now);
        if (state.history.open) {
            quads.clear();
            m_history.emit(quads);
        }
        // The player's bar goes over the page and the shell, or alone over its picture.
        if (state.player == ShellState::Player::Both || state.viewer)
            quads.clear();
        if (player)
            m_player(false, quads);
        if (m_dropdown)
            m_dropdown->emit(quads, now);
        if (m_gamePadCover)
            m_gamePadCover(quads);
        m_layer.show(false, quads);
        // The 3D Mii is on the GamePad with the toolbar, slid in or sliding, or with the book.
        bool figure = m_figure.texture >= 0 && state.settings.page == SettingsPage::None && !m_settings.leaving() && !state.history.open && state.player != ShellState::Player::Both
            && (m_book.visible() || (!state.toolbarHidden && !state.manual) || m_toolbarSliding);
        if (figure != m_figureOn) {
            m_figureOn = figure;
            if (m_figureShown)
                m_figureShown(figure);
        }
    }

    if (middle) {
        m_screen.lockOverlay(false);
        cairo_t* cr = cairo_create(m_gamePad);
        drawMiddle(cr, state, now, dialogChanged);
        cairo_destroy(cr);
        cairo_surface_flush(m_gamePad);
        m_screen.unlockOverlay(false, { 0, 0, kGamePadWidth, kGamePadHeight });
    }

    // Over the page's overlay, the TV has one band along its top: the notice board while there's a
    // notice, and the load's bar while a page loads. With the player up, the picture takes the
    // page's place and the board says how the video's doing.
    if (tv || overlay || curtain) {
        if (tv)
            poseTv(state);
        std::vector<Quad> quads;
        if (player)
            m_player(true, quads);
        else if (m_pageOverlay)
            m_pageOverlay(true, quads);
        if (m_motionOn ? m_boardMotion.visible(now, boardIn, boardOut) : !state.tvNotice.empty())
            m_board.emit(quads, m_tvWidth / 2.0f, m_tvHeight / 2.0f);
        else if (m_motionOn ? m_barMotion.visible(now, barIn, barOut) : state.loading && !player)
            m_progress.emit(quads, m_progressAt.x, m_progressAt.y);
        m_curtain.emitTv(quads, m_tvWidth / 2.0f, m_tvHeight / 2.0f);
        m_curtain.emitShow(quads, m_tvWidth / 2.0f, m_tvHeight / 2.0f);
        if (m_tvCover)
            m_tvCover(quads);
        m_layer.show(true, quads);
    }
}

// The caret after the typed address, centered on the field's text line, solid for a moment after
// each change. It stops at the field's right edge, where the text would scroll.
void Shell::emitAddressCaret(std::vector<Quad>& quads, const ShellState& state, double now)
{
    namespace T = browser_ui::TopBar;
    PaneRect field = m_topBar.paneRect(T::T_Url, m_topBarAt);
    float reach = std::min(m_topBar.textWidth(T::T_Url, state.addressTyped), static_cast<float>(field.width - kCaretWidth));
    float middle = field.y + field.height / 2.0f;
    m_caret.moved(state.addressMovedAt);
    m_caret.emit(quads, field.x + reach, middle + m_caret.height() / 2.0f, now);
}

// slideFrame is how far the corner buttons are into their slide, negative for at rest.
void Shell::poseTopBar(const ShellState& state, float slideFrame)
{
    namespace T = browser_ui::TopBar;
    m_topBarQuads.stale();
    m_topBar.reset();
    // Close and Settings in the corners on the start page, and the start page button and stop or
    // reload on any other. The pair that's out sits past the screen's edges, or under the other.
    bool onStartPage = state.address.empty();
    std::vector<int> startPagePair { T::N_AnimQuit, T::N_AnimConfig };
    std::vector<int> webPagePair { T::N_AnimStartPage, T::N_AnimStopReload };
    m_topBar.animate(T::Anim_BtnIn, slideFrame, onStartPage ? startPagePair : webPagePair);
    m_topBar.animate(T::Anim_BtnOut, slideFrame, onStartPage ? webPagePair : startPagePair);
    // The app icon over Close is for going back to the app that opened the browser, and Biscotti
    // Web starts on its own, so Close shows its cross.
    m_topBar.setVisible(T::P_Vino, false);
    m_topBar.setText(T::T_Quit, stockText("TopBar_Shutdown"));
    m_topBar.setText(T::T_Config, stockText("TopBar_Config"));
    // On the start page the field's text moves clear of Close and pales, the page info button
    // under it; on any other it starts after the page info button.
    if (onStartPage)
        m_topBar.animate(T::Anim_N_UrlTrans, slideFrame);
    else
        m_topBar.animate(T::Anim_N_Url);
    // An http address shows without its scheme, and an https one with it.
    bool plain = !state.address.compare(0, 7, "http://");
    std::string shown = onStartPage ? stockText("TopBar_EnterUrl") : plain ? state.address.substr(7) : state.address;
    if (state.addressEditing)
        shown = state.addressTyped;
    m_topBar.setText(T::T_Url, shown);
    // The field fills with the load, the fill multiplying what's under it, and goes when it's done.
    // InProgBar and OutProgBar take 5 frames each way, and the fill keeps its last width while it goes.
    if (state.loading) {
        m_heldProgress = std::clamp(state.progress, 0.0, 1.0);
        m_topBar.animate(T::Anim_InProgBar, m_loading.bar());
        m_topBar.animate(T::Anim_ProgBar, m_heldProgress * 100);
    } else {
        m_topBar.animate(T::Anim_ProgBar, m_heldProgress * 100);
        m_topBar.animate(T::Anim_OutProgBar, LoadingMotion::kFrames - m_loading.bar());
    }
    // The first frame of each of these has the mark hidden and the last has it showing.
    m_topBar.animate(T::Anim_SSL, state.security == Biscotti::Security::Secure ? -1 : 0);
    bool doubtful = state.security == Biscotti::Security::Unverified || state.security == Biscotti::Security::InsecureContent;
    m_topBar.animate(T::Anim_SSLError, doubtful ? -1 : 0);
    m_topBar.animate(T::Anim_Toggle, m_loading.toggle());
    if (state.icon != m_faviconFrom) {
        m_faviconFrom = state.icon;
        m_favicon = state.icon ? iconImage(*state.icon) : Image { };
    }
    m_topBar.setImage(T::P_Favicon, m_favicon.width ? &m_favicon : nullptr);
    // A corner button held down comes forward, and the field and page info button darken.
    PressAnims corner { T::Anim_Select, T::Anim_Unselect, T::Anim_Decide };
    playPress(m_topBar, state, Target::Close, corner, { T::N_AnimQuit });
    playPress(m_topBar, state, Target::Settings, corner, { T::N_AnimConfig });
    playPress(m_topBar, state, Target::StartPage, corner, { T::N_AnimStartPage });
    playPress(m_topBar, state, Target::StopReload, corner, { T::N_AnimStopReload });
    playPress(m_topBar, state, Target::PageInfo, { T::Anim_SelectPageInfo, T::Anim_UnselectPageInfo, T::Anim_DecidePageInfo }, { });
    playPress(m_topBar, state, Target::Address, { T::Anim_SelectUrl, T::Anim_UnselectUrl, T::Anim_DecideUrl }, { });
}

// What a button plays for the state its touch is in: Select while it's held, then Decide if it was
// used or Unselect if not. With the state motion off, Select holds on its last frame and nothing
// follows. panes picks the buttons out of an animation that covers several, none for all of it,
// and Decide leaves out decideSkips.
void Shell::playPress(Scene& scene, const ShellState& state, Target target, const PressAnims& anims, const std::vector<int>& panes, int decideSkips)
{
    auto play = [&](int animation, float frame) {
        if (panes.empty())
            scene.animate(animation, frame);
        else if ((animation == anims.decide || animation == anims.keyDecide) && decideSkips >= 0) {
            std::vector<int> kept;
            std::copy_if(panes.begin(), panes.end(), std::back_inserter(kept), [&](int pane) { return pane != decideSkips; });
            scene.animate(animation, frame, kept);
        } else
            scene.animate(animation, frame, panes);
    };
    if (!m_motionOn) {
        if (state.pressed == target)
            play(anims.select, -1);
        return;
    }
    using Kind = PressMotion::Kind;
    auto animationOf = [&](Kind kind) {
        switch (kind) {
        case Kind::Select:
            return anims.select;
        case Kind::Unselect:
            return anims.unselect;
        case Kind::Decide:
            return anims.decide;
        case Kind::KeyDecide:
            return anims.keyDecide;
        case Kind::KeyInvalid:
            return anims.keyInvalid;
        }
        return -1;
    };
    auto pose = m_press.pose(static_cast<int>(target), m_now, [&](Kind kind) {
        int animation = animationOf(kind);
        return animation < 0 ? 0.0f : frames(scene, animation);
    });
    if (!pose || animationOf(pose->kind) < 0)
        return;
    play(animationOf(pose->kind), pose->frame);
}

float Shell::dialogButtonScale(int index, const ShellState& state)
{
    namespace B = browser_ui::BtnDialog_00;
    int animation = -1;
    float frame = -1;
    if (!m_motionOn) {
        if (state.dialogPressed != index)
            return 1;
        animation = B::Anim_Select;
    } else {
        using Kind = PressMotion::Kind;
        auto animationOf = [](Kind kind) { return kind == Kind::Select ? B::Anim_Select : kind == Kind::Unselect ? B::Anim_Unselect : B::Anim_Decide; };
        auto pose = m_dialogPress.pose(index, m_now, [&](Kind kind) { return frames(m_dialogButton, animationOf(kind)); });
        if (!pose)
            return 1;
        animation = animationOf(pose->kind);
        frame = pose->frame;
    }
    m_dialogButton.reset();
    m_dialogButton.animate(animation, frame);
    return m_dialogButton.scaleX(B::W_Btn);
}

void Shell::poseToolbar(const ShellState& state)
{
    namespace B = browser_ui::Toolbar;
    m_toolbarQuads.stale();
    m_toolbar.reset();
    // Invalid fades one button's picture, the first frame leaving it as it is.
    auto invalid = [&](int picture, bool usable) { m_toolbar.animate(B::Anim_Invalid, usable ? 0 : -1, std::vector<int> { picture }); };
    invalid(B::N_PictBack, state.canGoBack);
    invalid(B::N_PictFwd, state.canGoForward);
    invalid(B::N_PictMinus, state.canZoomOut);
    invalid(B::N_PictPlus, state.canZoomIn);
    m_toolbar.setText(B::T_TabNum, std::to_string(std::max<size_t>(1, state.tabs.size())));
    if (!m_motionOn)
        m_toolbar.animate(state.tabStrip ? B::Anim_TabOpen : B::Anim_TabClose);
    else {
        // The mark flips over TabOpen's frames as the strip comes and TabClose's as it goes.
        int opens = m_tipsDecided ? B::Anim_TabOpenDecide : B::Anim_TabOpen;
        auto tips = m_tipsMotion.pose(m_now, frames(m_toolbar, opens), frames(m_toolbar, B::Anim_TabClose));
        using Phase = PresenceMotion::Phase;
        m_toolbar.animate(tips.phase == Phase::In || tips.phase == Phase::Shown ? opens : B::Anim_TabClose,
            tips.phase == Phase::In || tips.phase == Phase::Out ? tips.frame : -1);
    }
    if (m_toolbarSince > 0)
        m_toolbar.animate(state.toolbarHidden ? B::Anim_FrameOut : B::Anim_FrameIn, m_toolbarFrame);
    // A button held down rises with its shadow under it, and drops back as it's used or let go.
    // The Mii's hop on Decide is the one MiiMotion gives the bookmarks button, so Decide leaves
    // the Mii's pane out.
    PressAnims buttons { B::Anim_Select, B::Anim_Unselect, B::Anim_Decide, B::Anim_KeyDecide, B::Anim_KeyInvalid };
    struct Held {
        Target target;
        std::vector<int> panes;
        int decideSkips { -1 };
    };
    const Held helds[] = {
        { Target::Bookmarks, { B::W_BtnMenu, B::P_ShadowMenu, B::N_AnimMii }, B::N_AnimMii },
        { Target::Back, { B::W_BtnBack, B::P_ShadowBack, B::P_InvalidBack, B::P_PictBack } },
        { Target::Forward, { B::W_BtnFwd, B::P_ShadowFwd, B::P_InvalidFwd, B::P_PictFwd } },
        { Target::ZoomOut, { B::W_BtnMinus, B::P_ShadowMinus, B::P_InvalidMinus, B::P_PictMinus } },
        { Target::ZoomIn, { B::W_BtnPlus, B::P_ShadowPlus, B::P_InvalidPlus, B::P_PictPlus } },
        { Target::Tabs, { B::W_BtnTab, B::P_ShadowTab, B::P_PictTab } },
        { Target::Search, { B::W_BtnSearch, B::P_ShadowSearch, B::P_PictSearch } },
    };
    for (const auto& held : helds)
        playPress(m_toolbar, state, held.target, buttons, held.panes, held.decideSkips);
}

// The tabs share the row from the screen's left edge to the new tab button evenly, in the order
// they opened, as the console browser lays them out: each one's share plus the window's margins
// wide, its window 23 pixels left of its share. The anchors the balloon places them from sit at
// the screen's middle.
constexpr float kTabRow = 804;
constexpr float kTabMargins = 47;
constexpr float kTabLeft = -kTabRow / 2 - 48;

void Shell::poseStrip(const ShellState& state)
{
    namespace TB = browser_ui::Tab;
    namespace BT = browser_ui::BtnTab;
    m_balloon.reset();
    // The balloon comes up over In and goes over Out, and the tabs' names fade with it.
    using Phase = PresenceMotion::Phase;
    auto motion = m_stripMotion.pose(m_now, frames(m_balloon, TB::Anim_In), frames(m_balloon, TB::Anim_Out));
    bool going = m_motionOn && motion.phase == Phase::Out;
    float frame = m_motionOn && (going || motion.phase == Phase::In) ? motion.frame : -1;
    m_balloon.animate(going ? TB::Anim_Out : TB::Anim_In, frame);
    m_stripRect = m_balloon.paneRect(TB::B_Balloon, m_balloonAt.x, m_balloonAt.y);
    int count = static_cast<int>(state.tabs.size());
    while (static_cast<int>(m_tabs.size()) < count)
        m_tabs.push_back(std::make_unique<Scene>(browser_ui::BtnTab::kLayout));
    m_tabIcons.resize(std::max<size_t>(m_tabIcons.size(), count));
    m_tabIconsFrom.resize(m_tabIcons.size());
    PanePoint anchor = m_balloon.origin(TB::N_Active, m_balloonAt.x, m_balloonAt.y);
    float share = kTabRow / std::max(1, count);
    float width = share + kTabMargins;
    std::vector<Scene::Attached> behind;
    std::vector<Scene::Attached> showing;
    for (int index = 0; index < count; ++index) {
        const auto& info = state.tabs[index];
        Scene& tab = *m_tabs[index];
        bool current = index == state.currentTab;
        tab.reset();
        tab.animate(current ? BT::Anim_Active : BT::Anim_Inactive);
        tab.animate(going ? BT::Anim_MaskOut : BT::Anim_MaskIn, frame);
        // A loading tab turns its spinner where its icon goes.
        tab.animate(info.loading ? BT::Anim_OutFavicon : BT::Anim_InFavicon);
        tab.animate(info.loading ? BT::Anim_InLoadingIcon : BT::Anim_OutLoadingIcon);
        if (m_motionOn && info.loading)
            tab.animate(BT::Anim_WaitLoadingIcon, static_cast<float>(std::fmod(m_now * kFramesPerMs, frames(tab, BT::Anim_WaitLoadingIcon))));
        // The last tab can't be closed, unless closing it goes back to the start page.
        bool closes = count > 1 || state.canCloseLast;
        if (current && !closes)
            tab.animate(BT::Anim_OutDelete);
        if (current)
            playPress(tab, state, Target::StripClose, { BT::Anim_SelectDelete, BT::Anim_UnselectDelete, BT::Anim_DecideDelete }, { });
        tab.setText(BT::T_PageName, info.title);
        if (info.icon != m_tabIconsFrom[index]) {
            m_tabIconsFrom[index] = info.icon;
            m_tabIcons[index] = info.icon ? iconImage(*info.icon) : Image { };
        }
        tab.setImage(BT::P_Favicon, m_tabIcons[index].width ? &m_tabIcons[index] : nullptr);
        // The window takes the new width, and the touch area, the name and the fade at its end
        // move with its right edge.
        float grown = width - tab.width(BT::W_BtnActive);
        tab.setWidth(BT::W_BtnActive, width);
        tab.setWidth(BT::W_BtnActiveS, width);
        tab.setWidth(BT::W_BtnInactive, width);
        tab.setWidth(BT::B_BtnActive, tab.width(BT::B_BtnActive) + grown);
        tab.setWidth(BT::T_PageName, tab.width(BT::T_PageName) + grown);
        tab.setX(BT::P_Mask, tab.x(BT::P_Mask) + grown);
        float offset = kTabLeft + share * index;
        (current ? showing : behind).push_back({ &tab, offset });
        // Where its touch areas land, the one showing's first when hit() looks.
        float rootX = anchor.x + anchor.scaleX * offset;
        m_stripTabRects.push_back(tab.paneRect(BT::B_BtnActive, rootX, anchor.y));
        if (current && closes)
            m_stripCloseRect = tab.paneRect(BT::B_Delete, rootX, anchor.y);
    }
    // The tabs behind go under the balloon's base, and the one showing over it.
    m_balloon.attach(TB::N_Inactive, std::move(behind));
    m_balloon.attach(TB::N_Active, std::move(showing));
    m_balloon.setVisible(TB::L_Add, state.canAddTab);
    if (Scene* add = m_balloon.part(TB::L_Add)) {
        namespace BA = browser_ui::BtnTabAdd;
        playPress(*add, state, Target::StripAdd, { BA::Anim_Select, BA::Anim_Unselect, BA::Anim_Decide }, { });
        PanePoint at = m_balloon.origin(TB::L_Add, m_balloonAt.x, m_balloonAt.y);
        if (state.canAddTab)
            m_stripAddRect = add->paneRect(browser_ui::BtnTabAdd::B_BtnAdd, at.x, at.y);
    }
}

void Shell::poseTv(const ShellState& state)
{
    namespace P = browser_ui::ProgBarTv;
    namespace I = browser_ui::InformationBoard;
    using Phase = PresenceMotion::Phase;
    // They keep what they showed while they go out.
    if (state.loading) {
        m_barProgress = state.progress;
        m_barTitle = state.title.empty() ? state.address : state.title;
    }
    if (!state.tvNotice.empty())
        m_boardLine = state.tvNotice;
    m_progress.reset();
    auto bar = m_barMotion.pose(m_now, frames(m_progress, P::Anim_In), frames(m_progress, P::Anim_Out));
    if (m_motionOn && bar.phase == Phase::In) {
        m_progress.animate(P::Anim_In, bar.frame);
        m_progress.animate(P::Anim_InProgress, bar.frame);
    } else if (m_motionOn && bar.phase == Phase::Out) {
        m_progress.animate(P::Anim_Out, bar.frame);
        m_progress.animate(P::Anim_OutProgress, bar.frame);
    } else
        m_progress.animate(P::Anim_InProgress);
    m_progress.animate(P::Anim_Progress, std::clamp(m_barProgress, 0.0, 1.0) * 100);
    m_progress.setText(P::T_WebPageName, m_barTitle);
    m_board.reset();
    auto board = m_boardMotion.pose(m_now, frames(m_board, I::Anim_In), frames(m_board, I::Anim_Out));
    if (m_motionOn && board.phase == Phase::Out) {
        m_board.animate(I::Anim_Out, board.frame);
        m_board.animate(I::Anim_OutText, board.frame);
    } else if (m_motionOn) {
        // The sheen runs over the board once in 230 frames, and the line fades in after the board.
        if (board.phase == Phase::In)
            m_board.animate(I::Anim_In, board.frame);
        m_board.animate(I::Anim_Wait, static_cast<float>(std::fmod(board.shown, frames(m_board, I::Anim_Wait))));
        m_board.animate(I::Anim_InText, board.shown);
    } else
        m_board.animate(I::Anim_InText);
    m_board.setText(I::T_Board, m_boardLine);
}

namespace {

// A rectangle in GamePad pixels.
struct Area {
    double x;
    double y;
    double width;
    double height;
};

// DialogBase's P_Base is 650x408 about the panel and runs 255 at the top to 220 at the bottom by its
// second map, Mask^c, whose rows I sampled every 25 of 255.
constexpr double kBaseTop = 36;
constexpr double kBaseHeight = 408;
constexpr double kMaskRows[] = { 255, 239, 217, 191, 162, 131, 100, 71, 44, 21, 3 };

void setDialogBase(cairo_t* cr)
{
    cairo_pattern_t* pattern = cairo_pattern_create_linear(0, kBaseTop, 0, kBaseTop + kBaseHeight);
    for (int stop = 0; stop < 11; ++stop) {
        double gray = (220 + 35 * kMaskRows[stop] / 255) / 255;
        cairo_pattern_add_color_stop_rgb(pattern, stop * 25 / 255.0, gray, gray, gray);
    }
    cairo_pattern_add_color_stop_rgb(pattern, 1, 220 / 255.0, 220 / 255.0, 220 / 255.0);
    cairo_set_source(cr, pattern);
    cairo_pattern_destroy(pattern);
}

// A white panel with the console browser's soft shadow under it, 8 pixels down. A dialog's is
// shaded the way DialogBase's is.
void drawPanel(cairo_t* cr, const Area& panel, double radius, bool shaded = false)
{
    for (int ring = 6; ring >= 1; --ring) {
        double grow = ring * 3;
        setColor(cr, 0x000000, 0.07);
        roundedRect(cr, panel.x - grow, panel.y + 8 - grow, panel.width + 2 * grow, panel.height + 2 * grow, radius + grow);
        cairo_fill(cr);
    }
    roundedRect(cr, panel.x, panel.y, panel.width, panel.height, radius);
    if (shaded)
        setDialogBase(cr);
    else
        setGradient(cr, panel.y, panel.y + panel.height, 0xffffff, 0xfcfefc);
    cairo_fill(cr);
}

// The cursor's corner marks around what A picks.
void drawCursor(cairo_t* cr, const Area& box)
{
    constexpr double kArm = 12;
    setColor(cr, 0x00b4f0);
    cairo_set_line_width(cr, 3);
    double left = box.x;
    double right = box.x + box.width;
    double top = box.y;
    double bottom = box.y + box.height;
    cairo_move_to(cr, left, top + kArm);
    cairo_line_to(cr, left, top);
    cairo_line_to(cr, left + kArm, top);
    cairo_move_to(cr, right - kArm, top);
    cairo_line_to(cr, right, top);
    cairo_line_to(cr, right, top + kArm);
    cairo_move_to(cr, right, bottom - kArm);
    cairo_line_to(cr, right, bottom);
    cairo_line_to(cr, right - kArm, bottom);
    cairo_move_to(cr, left + kArm, bottom);
    cairo_line_to(cr, left, bottom);
    cairo_line_to(cr, left, bottom - kArm);
    cairo_stroke(cr);
}

// DPictTextBtn's text box, and its picture: DialogIllustCheck_00's 200 px square shown at 133 about
// (360.5, 46.5), the check traced from the texture's alpha, green at the right going to yellow-green
// at the left.
constexpr Area kCheckText { 124, 160, 606, 160 };
constexpr double kCheckX = 360.5;
constexpr double kCheckY = 46.5;
constexpr double kCheckScale = 133.0 / 200;

void drawBigCheck(cairo_t* cr)
{
    const double points[][2] = { { 152, 46 }, { 157, 51 }, { 89, 157 }, { 82, 152 }, { 43, 103 }, { 48, 94 }, { 58, 89 }, { 66, 96 }, { 84, 120 },
        { 89, 123 }, { 93, 120 }, { 119, 88 } };
    cairo_save(cr);
    cairo_translate(cr, kCheckX, kCheckY);
    cairo_scale(cr, kCheckScale, kCheckScale);
    bool first = true;
    for (auto& point : points) {
        if (first)
            cairo_move_to(cr, point[0], point[1]);
        else
            cairo_line_to(cr, point[0], point[1]);
        first = false;
    }
    cairo_close_path(cr);
    cairo_pattern_t* pattern = cairo_pattern_create_linear(43, 103, 156, 47);
    cairo_pattern_add_color_stop_rgb(pattern, 0, 140 / 255.0, 213 / 255.0, 0);
    cairo_pattern_add_color_stop_rgb(pattern, 1, 49 / 255.0, 215 / 255.0, 0);
    cairo_set_source(cr, pattern);
    cairo_pattern_destroy(pattern);
    cairo_fill(cr);
    cairo_restore(cr);
}

// A check mark in a 26 pixel square.
void drawCheck(cairo_t* cr, double x, double y)
{
    setColor(cr, 0x00a4de);
    cairo_set_line_width(cr, 4);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_move_to(cr, x + 4, y + 14);
    cairo_line_to(cr, x + 10, y + 20);
    cairo_line_to(cr, x + 22, y + 6);
    cairo_stroke(cr);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_MITER);
}

// BtnDialog_00's face as the one-button dialogs show it: white, shaded toward its bottom edge, with a
// gray rim that fades over 8 pixels. Measured off the stock capture's gray values.
void drawOneButtonFace(cairo_t* cr, const Area& face)
{
    for (int ring = 6; ring >= 1; --ring) {
        double grow = ring * 8.0 / 6;
        roundedRect(cr, face.x - grow, face.y - grow + 1, face.width + 2 * grow, face.height + 2 * grow, 10 + grow);
        setColor(cr, 0x000000, 0.018);
        cairo_fill(cr);
    }
    roundedRect(cr, face.x, face.y, face.width, face.height, 10);
    cairo_pattern_t* pattern = cairo_pattern_create_linear(0, face.y, 0, face.y + face.height);
    const double stops[][2] = { { 0, 235 }, { 0.1, 246 }, { 0.25, 250 }, { 0.7, 252 }, { 0.82, 247 }, { 0.92, 232 }, { 1, 212 } };
    for (auto& stop : stops)
        cairo_pattern_add_color_stop_rgb(pattern, stop[0], stop[1] / 255, stop[1] / 255, stop[1] / 255);
    cairo_set_source(cr, pattern);
    cairo_pattern_destroy(pattern);
    cairo_fill(cr);
}

// The console browser's dialog, DialogBase with DText2Btn, DTitleText2Btn or DTextBtn on it, in
// GamePad pixels: the panel's face, the strip a title goes in, the box the text is centered in, and
// the buttons' faces, the middles they're scaled about and the areas their touches land in.
constexpr double kPanelRadius = 36;
constexpr Area kDialogPanel { 106, 40, 642, 400 };
constexpr double kTitleHeight = 56;
constexpr Area kDialogText { 124, 47, 606, 300 };
constexpr Area kTitledText { 157, 108, 500, 216 };
// The line DTitleTextBtn and DTitleText2Btn's BtnScrollBar_00 draws at the right of the text, even when
// the text fits.
constexpr Area kScrollBar { 690, 116, 6, 206 };
constexpr double kButtonMiddleY = 385;
constexpr double kTitledButtonMiddleY = 380;
constexpr double kButtonMiddles[2] = { 287, 567 };
constexpr double kButtonWidth = 244;
constexpr double kOneButtonWidth = 394.4;
// The one-button label is 26 point, and its middle sits 10 above the button's, where the stock
// capture's ink lands.
constexpr double kOneButtonFont = 26;
constexpr double kOneButtonTextShift = -10;
// B_BtnDialog's 322 at DTextBtn's 1.2 magnify, a little wider than the face.
constexpr double kOneButtonTouchWidth = 386.4;
constexpr double kButtonHeight = 51;
constexpr double kButtonTouchGrowth = 17;
constexpr double kButtonTouchHeight = 71;
// DConfirmPasswordBtn, the offer to save a login: its text in a shorter box, the first and last
// buttons side by side above the usual line, and the middle one, Never for This Site, on that line
// at 0.75 and as wide as 448 of the pair's 291.6.
constexpr Area kThreeButtonText { 124, 94, 606, 160 };
constexpr double kThreeButtonPairY = 292;
constexpr double kThreeButtonMiddleScale = 0.75;
constexpr double kThreeButtonMiddleWidth = 244 * 448 / 291.6;

// Where a question's button goes: its face's middle, its face's width before the scale, and the
// scale it's drawn and touched at.
struct ButtonPlace {
    double x;
    double y;
    double width;
    double scale;
};

ButtonPlace dialogButtonPlace(size_t count, size_t index, bool three, double buttonMiddleY)
{
    if (three && index == 1)
        return { kDialogPanel.x + kDialogPanel.width / 2, buttonMiddleY, kThreeButtonMiddleWidth, kThreeButtonMiddleScale };
    if (three)
        return { kButtonMiddles[index / 2], kThreeButtonPairY, kButtonWidth, 1 };
    if (count > 1)
        return { kButtonMiddles[index], buttonMiddleY, kButtonWidth, 1 };
    return { kDialogPanel.x + kDialogPanel.width / 2, buttonMiddleY, kOneButtonWidth, 1 };
}
// DPrompt: its text and field scroll in B_ScrollArea, and the field is WdwText1Line's window at
// DPrompt's 0.9 across.
constexpr Area kPromptText { 157, 108, 500, 216 };
constexpr double kPromptFieldWidth = 560 * 0.9;
constexpr double kPromptFieldHeight = 68;

// A prompt's field with its top at y, and where it went.
Area drawPromptField(cairo_t* cr, const std::string& text, double middle, double y)
{
    Area box { middle - kPromptFieldWidth / 2, y, kPromptFieldWidth, kPromptFieldHeight };
    roundedRect(cr, box.x + 4, box.y + 4, box.width - 8, box.height - 8, 12);
    setColor(cr, 0xffffff);
    cairo_fill_preserve(cr);
    setColor(cr, 0xb4b4b4);
    cairo_set_line_width(cr, 2);
    cairo_stroke(cr);
    setColor(cr, 0x323232);
    drawText(cr, fitText(cr, text, box.width - 48), box.x + 24, box.y + box.height / 2);
    return box;
}

struct FormDrawn {
    std::vector<FormBox> fields;
    FormBox rows;
    int maxScroll { 0 };
};

// A heading's or a label's text, with the layout's white shadow a pixel under it.
void drawShadowed(cairo_t* cr, const std::string& text, double x, double middle)
{
    setColor(cr, 0xffffff);
    drawText(cr, text, x, middle + 1);
    setColor(cr, 0x323232);
    drawText(cr, text, x, middle);
}

// DPageInfo's P_SSL, or P_SSLError where the connection isn't what it says, 26 square at the end of
// the Security bar.
void drawSecurityMark(cairo_t* cr, double centerX, double middle, bool error)
{
    double x = centerX - 8;
    double y = middle - 2;
    setColor(cr, error ? 0xc82828 : 0x323232);
    cairo_rectangle(cr, x, y, 16, 12);
    cairo_fill(cr);
    cairo_set_line_width(cr, 3);
    cairo_arc(cr, x + 8, y, 5, 3.14159265, 0);
    cairo_stroke(cr);
}

// Whether a plain message needs B_ScrollArea, which is when it's taller than the area.
bool messageScrolls(cairo_t* cr, const DialogForm& form)
{
    setFont(cr, 20.7);
    return messageOverflows(form, [cr](const std::string& text) { return textWidth(cr, text); });
}

// DAuthentication's labeled fields, or DPageInfo's and DCertificateError's headed rows scrolling in
// B_ScrollArea.
FormDrawn drawForm(cairo_t* cr, const DialogForm& form)
{
    FormDrawn drawn;
    if (!form.fields.empty()) {
        auto boxes = layoutFields(form.fields.size());
        for (size_t index = 0; index < form.fields.size(); ++index) {
            auto& label = boxes.labels[index];
            auto& window = boxes.windows[index];
            setFont(cr, 21);
            drawShadowed(cr, fitText(cr, form.fields[index].label, label.width), label.x, label.y + label.height / 2);
            const std::string& text = form.fields[index].text;
            // WdwText1Line's Select takes the window's color from 255 to 200 while a finger is on it.
            int white = form.pressed == static_cast<int>(index) ? kFormPressedWhite : 255;
            roundedRect(cr, window.x + 4, window.y + 4, window.width - 8, window.height - 8, 12);
            setColor(cr, (white << 16) | (white << 8) | white);
            cairo_fill_preserve(cr);
            setColor(cr, 0xb4b4b4);
            cairo_set_line_width(cr, 2);
            cairo_stroke(cr);
            setColor(cr, 0x323232);
            drawText(cr, fitText(cr, form.fields[index].secret ? maskedText(text) : text, kFormTextWidth), window.x + kFormTextInset, window.y + window.height / 2);
            // C_Cursor is 554x62 around the window.
            if (form.cursor == static_cast<int>(index))
                drawCursor(cr, { window.x + 3, window.y + 3, 554, 62 });
            drawn.fields.push_back(boxes.touches[index]);
        }
        return drawn;
    }
    setFont(cr, 20.7);
    auto flow = flowRows(form.rows, [cr](const std::string& text) { return textWidth(cr, text); });
    drawn.maxScroll = maxFormScroll(flow.height);
    drawn.rows = { kRowsX, kRowsY, kRowsWidth, kRowsHeight };
    int scroll = clampScroll(form.scroll, drawn.maxScroll);
    cairo_save(cr);
    cairo_rectangle(cr, kRowsX, kRowsY, kRowsWidth, kRowsHeight);
    cairo_clip(cr);
    double centerX = kRowsX + kRowsWidth / 2;
    for (auto& item : flow.items) {
        double top = kRowsY + item.y - scroll;
        if (top + item.height < kRowsY || top > kRowsY + kRowsHeight)
            continue;
        double barWidth = item.inset ? kRowsWidth - 2 * kBarInset : kRowsWidth;
        double barX = centerX - barWidth / 2;
        double textX = barX + (item.inset ? kInsetTextInset : kTextInset);
        if (item.heading) {
            roundedRect(cr, barX, top, barWidth, item.height, 16);
            setColor(cr, 0xd2d2d2);
            cairo_fill(cr);
            setFont(cr, 21);
            drawShadowed(cr, fitText(cr, item.text, barWidth - 2 * (textX - barX) - (item.text == stockText("PageInfo_Security") ? kMarkSize : 0)), textX, top + item.height / 2);
            if (item.text == stockText("PageInfo_Security") && (form.lock || form.lockError))
                drawSecurityMark(cr, centerX + kMarkOffset, top + item.height / 2, form.lockError);
            setFont(cr, 20.7);
        } else {
            setColor(cr, 0x323232);
            if (item.centered)
                drawCentered(cr, item.text, centerX, top + item.height / 2);
            else
                drawText(cr, item.text, textX, top + item.height / 2);
        }
    }
    cairo_restore(cr);
    if (drawn.maxScroll > 0) {
        double track = kScrollBarHeight;
        double thumb = std::max(20.0, track * kRowsHeight / flow.height);
        double thumbY = kScrollBarTop + (track - thumb) * scroll / drawn.maxScroll;
        setColor(cr, 0x000000, 0.25);
        roundedRect(cr, kScrollBarCenterX - 2.5, thumbY, 5, thumb, 2.5);
        cairo_fill(cr);
    }
    return drawn;
}

// One of a dialog's buttons about its middle at scale times its size: the shadow and face, one or
// two to a dialog, and the label.
void drawDialogButton(cairo_t* cr, const Area& face, double middle, double faceMiddleY, bool pair, const std::string& label, double textMiddleY, double scale)
{
    cairo_save(cr);
    if (scale != 1) {
        cairo_translate(cr, middle, faceMiddleY);
        cairo_scale(cr, scale, scale);
        cairo_translate(cr, -middle, -faceMiddleY);
    }
    if (pair) {
        setFont(cr, 20.25);
        roundedRect(cr, face.x - 5, face.y - 5.5, face.width + 10, face.height + 11, 15);
        setColor(cr, 0x000000, 0.12);
        cairo_fill(cr);
        roundedRect(cr, face.x, face.y, face.width, face.height, 10);
        setGradient(cr, face.y, face.y + face.height, 0xffffff, 0xcccdcc);
        cairo_fill(cr);
    } else {
        setFont(cr, kOneButtonFont);
        drawOneButtonFace(cr, face);
    }
    setColor(cr, 0x282828);
    drawCentered(cr, fitText(cr, label, face.width - 20), middle, textMiddleY);
    cairo_restore(cr);
}

// One of DFormat's two buttons, the blue BtnDialogWarning or the dark BtnDialogClose, about its middle
// at scale times its size, with the label in white.
void drawStackedButton(cairo_t* cr, const FormBox& face, bool warning, const std::string& label, double scale)
{
    double middleX = face.x + face.width / 2;
    double middleY = face.y + face.height / 2;
    cairo_save(cr);
    if (scale != 1) {
        cairo_translate(cr, middleX, middleY);
        cairo_scale(cr, scale, scale);
        cairo_translate(cr, -middleX, -middleY);
    }
    roundedRect(cr, face.x - 5, face.y - 4, face.width + 10, face.height + 10, 16);
    setColor(cr, 0x000000, 0.12);
    cairo_fill(cr);
    roundedRect(cr, face.x, face.y, face.width, face.height, 11);
    if (warning)
        setGradient(cr, face.y, face.y + face.height, 0x4a80f0, 0x1f3fd8);
    else
        setGradient(cr, face.y, face.y + face.height, 0x6e6e6e, 0x373737);
    cairo_fill(cr);
    setFont(cr, warning ? 33 : 28);
    setColor(cr, 0xffffff);
    drawCentered(cr, fitText(cr, label, face.width - 40), middleX, middleY - 2);
    cairo_restore(cr);
}

// DFormat: the question centered in its box, the blue button under it and the dark one under that.
void drawResetDialog(cairo_t* cr, const std::string& text, const std::vector<std::string>& buttons, double warningScale, double cancelScale)
{
    setFont(cr, 27);
    auto lines = wrapText(cr, text, kResetText.width, static_cast<size_t>(kResetText.height / kResetTextPitch));
    setColor(cr, 0x323232);
    double firstMiddle = kResetText.y + (kResetText.height - kResetTextPitch * lines.size()) / 2 + kResetTextPitch / 2;
    for (size_t index = 0; index < lines.size(); ++index)
        drawCentered(cr, lines[index], kResetText.x + kResetText.width / 2, firstMiddle + kResetTextPitch * index);
    drawStackedButton(cr, kResetCancelFace, false, buttons.size() > kResetCancel ? buttons[kResetCancel] : stockText("Dialog_CancelBtn"), cancelScale);
    drawStackedButton(cr, kResetWarningFace, true, buttons.size() > kResetReset ? buttons[kResetReset] : stockText("Config_Confirm_SaveDeleteFirstBtn"), warningScale);
}

// One of DSelectEngine's logos in its white window: the name where the logo is, a rule under it and the
// check at the bottom while it's the pick.
void drawEngineChoice(cairo_t* cr, int choice, bool picked)
{
    FormBox window = engineWindow(choice);
    Area face { window.x + 10, window.y + 12, window.width - 20, window.height - 24 };
    for (int ring = 6; ring >= 1; --ring) {
        double grow = ring * 8.0 / 6;
        roundedRect(cr, face.x - grow, face.y - grow + 1, face.width + 2 * grow, face.height + 2 * grow, 10 + grow);
        setColor(cr, 0x000000, 0.018);
        cairo_fill(cr);
    }
    roundedRect(cr, face.x, face.y, face.width, face.height, 10);
    setGradient(cr, face.y, face.y + face.height, 0xffffff, 0xe9e9e9);
    cairo_fill(cr);
    double center = window.x + window.width / 2;
    setFont(cr, 40);
    if (choice == kEngineGoogle) {
        // Google's four colors, a letter at a time.
        static const char* letters[] = { "G", "o", "o", "g", "l", "e" };
        static const uint32_t colors[] = { 0x4285f4, 0xea4335, 0xfbbc05, 0x4285f4, 0x34a853, 0xea4335 };
        double total = 0;
        double widths[6];
        for (int letter = 0; letter < 6; ++letter) {
            cairo_text_extents_t extents;
            cairo_text_extents(cr, letters[letter], &extents);
            widths[letter] = extents.x_advance;
            total += extents.x_advance;
        }
        double x = center - total / 2;
        for (int letter = 0; letter < 6; ++letter) {
            setColor(cr, colors[letter]);
            drawCentered(cr, letters[letter], x + widths[letter] / 2, window.y + 52.5);
            x += widths[letter];
        }
    } else {
        setColor(cr, 0x6001d2);
        drawCentered(cr, "Yahoo!", center, window.y + 52.5);
    }
    setColor(cr, 0x000000, 0.12);
    cairo_rectangle(cr, window.x + 28, window.y + 85, 234, 1);
    cairo_fill(cr);
    if (picked)
        drawCheck(cr, center - 13, window.y + 89.5);
}

// DSelectEngine: the question, the two logos with the check on the pick, and the cursor around it.
void drawEngineDialog(cairo_t* cr, const std::string& text, int choice, bool cursor)
{
    setFont(cr, 26.5);
    auto lines = wrapText(cr, text, kEngineText.width, static_cast<size_t>(kEngineText.height / kEngineTextPitch));
    setColor(cr, 0x323232);
    double firstMiddle = kEngineText.y + (kEngineText.height - kEngineTextPitch * lines.size()) / 2 + kEngineTextPitch / 2;
    for (size_t index = 0; index < lines.size(); ++index)
        drawCentered(cr, lines[index], kEngineText.x + kEngineText.width / 2, firstMiddle + kEngineTextPitch * index);
    for (int logo = 0; logo < 2; ++logo)
        drawEngineChoice(cr, logo, logo == choice);
    if (cursor) {
        FormBox touch = engineTouch(choice);
        drawCursor(cr, { touch.x - 9, touch.y - 10, touch.width + 18, touch.height + 20 });
    }
}

// WordSearch over the top of the GamePad: the engine switch at the left of the text box, the text and a
// delete button in it, then ten suggestions in two columns with the arrows that page them at the right.
void drawSearchBand(cairo_t* cr, const SearchBandState& band)
{
    cairo_save(cr);
    cairo_rectangle(cr, 0, 0, 854, kSuggestBand.height + 14);
    cairo_clip(cr);
    for (int ring = 5; ring >= 1; --ring) {
        setColor(cr, 0x000000, 0.05);
        cairo_rectangle(cr, 0, 0, 854, kSuggestBand.height + ring * 2.5);
        cairo_fill(cr);
    }
    setGradient(cr, 0, kSuggestBand.height, 0xf8f8f8, 0xe8e8e8);
    cairo_rectangle(cr, 0, 0, 854, kSuggestBand.height);
    cairo_fill(cr);
    cairo_restore(cr);

    // The engine switch: a pill with the engine that's in use.
    Area pill { 12, 6, 118, 34 };
    roundedRect(cr, pill.x, pill.y, pill.width, pill.height, 17);
    setGradient(cr, pill.y, pill.y + pill.height, 0xffffff, 0xdcdcdc);
    cairo_fill(cr);
    setFont(cr, 18);
    setColor(cr, band.yahoo ? 0x6001d2 : 0x4285f4);
    drawCentered(cr, band.yahoo ? "Yahoo!" : "Google", pill.x + pill.width / 2, pill.y + pill.height / 2);

    // The text box.
    roundedRect(cr, 143, 3, 695.3, 40, 8);
    setColor(cr, 0xffffff);
    cairo_fill_preserve(cr);
    setColor(cr, 0x000000, 0.25);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    setFont(cr, 22);
    if (band.text.empty()) {
        setColor(cr, 0x000000, 0.4);
        drawText(cr, stockText("Keyboard_SearchGuide"), 161.5, 23);
    } else {
        setColor(cr, 0x323232);
        drawText(cr, fitText(cr, band.text, 620), 161.5, 23);
        setColor(cr, 0x000000, 0.45);
        cairo_set_line_width(cr, 3);
        cairo_move_to(cr, 809, 16);
        cairo_line_to(cr, 823, 30);
        cairo_move_to(cr, 823, 16);
        cairo_line_to(cr, 809, 30);
        cairo_stroke(cr);
    }

    // The suggestions, a rule under each.
    setFont(cr, 20);
    for (size_t slot = 0; slot < band.items.size() && slot < kSuggestPerPage; ++slot) {
        FormBox box = suggestBox(static_cast<int>(slot));
        if (static_cast<int>(slot) == band.pressed) {
            setColor(cr, 0x00a4de, 0.18);
            cairo_rectangle(cr, box.x, box.y, box.width, box.height);
            cairo_fill(cr);
        }
        setColor(cr, 0x000000, 0.12);
        cairo_rectangle(cr, box.x + 8, box.y + box.height - 1, box.width - 16, 1);
        cairo_fill(cr);
        setColor(cr, 0x323232);
        drawText(cr, fitText(cr, band.items[slot], box.width - 40), box.x + 16, box.y + box.height / 2);
    }

    // The arrows, drawn where there is a page to go to.
    for (int arrow = 0; arrow < 2; ++arrow) {
        bool shown = arrow == 0 ? band.prev : band.next;
        if (!shown)
            continue;
        const FormBox& box = arrow == 0 ? kSuggestArrowUp : kSuggestArrowDown;
        double cx = box.x + box.width / 2;
        double cy = box.y + box.height / 2;
        double tip = arrow == 0 ? -10 : 10;
        setColor(cr, 0x00a4de);
        cairo_move_to(cr, cx, cy + tip);
        cairo_line_to(cr, cx - 14, cy - tip);
        cairo_line_to(cr, cx + 14, cy - tip);
        cairo_close_path(cr);
        cairo_fill(cr);
    }
}

// AppliTitle: a white balloon over the toolbar's right end with one line in it, the width of the text
// and kept to the right edge the layout gives it.
void drawSuspendedBalloon(cairo_t* cr, const std::string& text)
{
    setFont(cr, 20);
    std::string line = fitText(cr, text, kBalloonMaxWidth - 2 * kBalloonPad);
    cairo_text_extents_t extents;
    cairo_text_extents(cr, line.c_str(), &extents);
    double width = balloonWidth(extents.x_advance);
    Area face { kBalloonRight - width, kBalloonTop, width, kBalloonHeight };
    for (int ring = 4; ring >= 1; --ring) {
        double grow = ring * 2.5;
        roundedRect(cr, face.x - grow, face.y + 5 - grow, face.width + 2 * grow, face.height + 2 * grow, 14 + grow);
        setColor(cr, 0x000000, 0.06);
        cairo_fill(cr);
    }
    roundedRect(cr, face.x, face.y, face.width, face.height, 14);
    setGradient(cr, face.y, face.y + face.height, 0xffffff, 0xf0f0f0);
    cairo_fill(cr);
    setColor(cr, 0x323232);
    drawCentered(cr, line, face.x + face.width / 2, face.y + face.height / 2);
}

// DropdownList: the rows' width and the window's around them.
constexpr double kListWidth = 453;
constexpr double kListRowWidth = 380;

} // namespace

void Shell::drawMiddle(cairo_t* cr, const ShellState& state, double now, bool dialogChanged)
{
    clear(cr, 0, 0, kGamePadWidth, kGamePadHeight);
    if (!m_dropdown) {
        m_listBox = { };
        m_listRowsBox = { };
    }
    // A question keeps its layers while it moves and while it goes.
    if (state.dialog.empty()) {
        m_dialogButtonBoxes.clear();
        m_dialogBox = { };
        m_dialogFieldBox = { };
        m_formFieldBoxes.clear();
        m_formRowsBox = { };
        m_formMaxScroll = 0;
        if (m_dialogMotion.showing()) {
            m_dialogMotion.composite(cr, now);
            return;
        }
    } else if (!dialogChanged) {
        m_dialogMotion.composite(cr, now);
        return;
    }
    if (state.dialog.empty() && state.list.empty() && state.search.up)
        drawSearchBand(cr, state.search);
    if (state.dialog.empty() && state.list.empty() && !state.balloon.empty() && state.settings.page == SettingsPage::None && !state.history.open)
        drawSuspendedBalloon(cr, state.balloon);
    if (state.dialog.empty() && (state.list.empty() || m_dropdown))
        return;

    // The whole GamePad dims behind a list, bars and all. A question's dim comes with it.
    if (state.dialog.empty()) {
        setColor(cr, 0x000000, 0.5);
        cairo_rectangle(cr, 0, 0, kGamePadWidth, kGamePadHeight);
        cairo_fill(cr);
    }

    if (!state.dialog.empty()) {
        m_dialogButtonBoxes.clear();
        m_dialogFieldBox = { };
        m_formFieldBoxes.clear();
        m_formRowsBox = { };
        m_formMaxScroll = 0;
        cairo_t* overlay = cr;
        cr = m_dialogMotion.panel();
        Area panel = kDialogPanel;
        m_dialogBox = { panel.x, panel.y, panel.width, panel.height };
        drawPanel(cr, panel, kPanelRadius, true);
        cairo_destroy(cr);
        cr = m_dialogMotion.contents();
        bool titled = !state.dialogTitle.empty();
        size_t count = state.dialogButtons.size();
        if (titled) {
            roundedRect(cr, panel.x, panel.y, panel.width, kTitleHeight, kPanelRadius, kPanelRadius, 0, 0);
            setGradient(cr, panel.y, panel.y + kTitleHeight, 0x868686, 0xaaaaaa);
            cairo_fill(cr);
            setFont(cr, 28);
            setColor(cr, 0xffffff);
            drawCentered(cr, fitText(cr, state.dialogTitle, panel.width - 40), kGamePadWidth / 2.0, panel.y + kTitleHeight / 2);
        }
        if (state.form.kind == DialogKind::Reset && count == 2) {
            // DFormat: Reset in blue under the text and Cancel in dark under it. The buttons answer in
            // the order they're given, Cancel first.
            for (int button : { kResetCancel, kResetReset }) {
                FormBox touch = resetTouch(button);
                m_dialogButtonBoxes.push_back({ touch.x, touch.y, touch.width, touch.height });
            }
            drawResetDialog(cr, state.dialog, state.dialogButtons, dialogButtonScale(kResetReset, state), dialogButtonScale(kResetCancel, state));
            if (state.dialogCursor) {
                const FormBox& face = kResetWarningFace;
                drawCursor(cr, { face.x - 9, face.y - 10, face.width + 18, face.height + 20 });
            }
            cairo_destroy(cr);
            m_dialogMotion.composite(overlay, now);
            return;
        }
        bool engine = state.form.kind == DialogKind::Engine && count == 1;
        // The text sits in the middle of its box both ways, lines a set pitch apart. A prompt's
        // field goes right under it, and the two center together.
        bool field = state.dialogField.has_value();
        bool form = state.form.active() && (!state.form.message || messageScrolls(cr, state.form));
        bool check = state.dialogCheck && !titled && !field && !form;
        bool three = count == 3 && !titled && !field && !form && !check;
        Area text = check ? kCheckText : field ? kPromptText : titled ? kTitledText : three ? kThreeButtonText : kDialogText;
        // A line is the font's height plus the layout's line space.
        double pitch = field ? 31.72 : titled ? 30.88 : count > 1 ? 41.9 : 37.9;
        setFont(cr, field || titled ? 21 : 26.5);
        double fieldHeight = field ? kPromptFieldHeight : 0;
        // A prompt's whole question goes in, and when it and the field are taller than their box they
        // scroll in it together, as DPrompt's B_ScrollArea does.
        bool prompt = field && !form;
        size_t most = prompt ? std::numeric_limits<size_t>::max() : static_cast<size_t>((text.height - fieldHeight) / pitch);
        auto lines = form || engine ? std::vector<std::string>() : wrapText(cr, state.dialog, text.width, most);
        setColor(cr, 0x323232);
        if (form) {
            auto drawn = drawForm(cr, state.form);
            m_formFieldBoxes.clear();
            for (auto& box : drawn.fields)
                m_formFieldBoxes.push_back({ box.x, box.y, box.width, box.height });
            m_formRowsBox = { drawn.rows.x, drawn.rows.y, drawn.rows.width, drawn.rows.height };
            m_formMaxScroll = drawn.maxScroll;
        }
        if (engine)
            drawEngineDialog(cr, state.dialog, state.form.choice, state.dialogCursor && state.dialogPressed < 0);
        double contentHeight = pitch * lines.size() + fieldHeight;
        int promptMax = prompt ? std::max(0, static_cast<int>(std::ceil(contentHeight - text.height))) : 0;
        if (prompt)
            m_formMaxScroll = promptMax;
        double firstMiddle = (promptMax ? text.y - clampScroll(state.promptScroll, promptMax) : text.y + (text.height - contentHeight) / 2) + pitch / 2;
        if (promptMax) {
            cairo_save(cr);
            cairo_rectangle(cr, text.x, text.y, text.width, text.height);
            cairo_clip(cr);
        }
        for (size_t index = 0; index < lines.size(); ++index)
            drawCentered(cr, lines[index], text.x + text.width / 2, firstMiddle + pitch * index);
        if (prompt) {
            Area box = drawPromptField(cr, *state.dialogField, text.x + text.width / 2, firstMiddle - pitch / 2 + pitch * lines.size());
            // A touch takes only the part of the field the box shows.
            double top = std::max(box.y, text.y);
            double bottom = std::min(box.y + box.height, text.y + text.height);
            m_dialogFieldBox = bottom > top ? Box { box.x, top, box.width, bottom - top } : Box { };
            // The same cursor a form's field has, 3 pixels in from the window.
            if (state.dialogCursor && state.promptCursor == 0)
                drawCursor(cr, { box.x + 3, box.y + 3, box.width - 6, box.height - 6 });
        }
        if (promptMax)
            cairo_restore(cr);

        if (check)
            drawBigCheck(cr);
        if ((titled && !field && !form) || promptMax) {
            setColor(cr, 0x000000, 0.07);
            roundedRect(cr, kScrollBar.x, kScrollBar.y, kScrollBar.width, kScrollBar.height, kScrollBar.width / 2);
            cairo_fill(cr);
        }
        double buttonMiddleY = titled || field ? kTitledButtonMiddleY : kButtonMiddleY;
        for (size_t index = 0; index < count && index < (three ? 3u : 2u); ++index) {
            ButtonPlace place = dialogButtonPlace(count, index, three, buttonMiddleY);
            double middle = place.x;
            double middleY = place.y;
            double width = place.width;
            double scale = place.scale;
            Area face { middle - width / 2, middleY - kButtonHeight / 2, width, kButtonHeight };
            double touchWidth = (count > 1 ? width + kButtonTouchGrowth : kOneButtonTouchWidth) * scale;
            m_dialogButtonBoxes.push_back({ middle - touchWidth / 2, middleY - kButtonTouchHeight * scale / 2, touchWidth, kButtonTouchHeight * scale });
            // A button held down grows about its middle, face, shadow and label together.
            drawDialogButton(cr, face, middle, middleY, count > 1, state.dialogButtons[index], count > 1 ? middleY : kButtonMiddleY + kOneButtonTextShift,
                scale * dialogButtonScale(static_cast<int>(index), state));
            // The cursor starts on the right-hand button, the one A picks, once a button has been
            // pressed, or is where the D-pad left it in a form with fields.
            int cursorButton = state.form.cursor >= 0 ? state.form.cursor - static_cast<int>(state.form.fields.size())
                : !state.dialogCursor               ? -1
                : field && state.promptCursor >= 0 ? state.promptCursor - 1
                                                   : static_cast<int>(count) - 1;
            if (static_cast<int>(index) == cursorButton)
                drawCursor(cr, { face.x - 9, face.y - 10, face.width + 18, face.height + 20 });
        }
        cairo_destroy(cr);
        m_dialogMotion.composite(overlay, now);
        return;
    }

    int rows = std::min<int>(kListRows, state.list.size());
    double rowsHeight = rows * kListRowHeight;
    Area panel { (kGamePadWidth - kListWidth) / 2, (kGamePadHeight - rowsHeight - 10) / 2, kListWidth, rowsHeight + 10 };
    m_listBox = { panel.x, panel.y, panel.width, panel.height };
    drawPanel(cr, panel, 16);
    double rowX = (kGamePadWidth - kListRowWidth) / 2;
    m_listRowsBox = { panel.x, panel.y + 5, panel.width, rowsHeight };
    setFont(cr, 18.05);
    for (int row = 0; row < rows; ++row) {
        int index = state.listTop + row;
        if (index < 0 || index >= static_cast<int>(state.list.size()))
            break;
        auto& item = state.list[index];
        double rowY = m_listRowsBox.y + row * kListRowHeight;
        double middle = rowY + kListRowHeight / 2;
        // A faint line between rows.
        if (row) {
            setColor(cr, 0x000000, 50 / 255.0);
            cairo_rectangle(cr, rowX, rowY, kListRowWidth, 1);
            cairo_fill(cr);
        }
        switch (item.kind) {
        case Biscotti::PopupItem::Kind::Separator:
            setColor(cr, 0x000000, 50 / 255.0);
            cairo_rectangle(cr, rowX + 20, middle, kListRowWidth - 40, 1);
            cairo_fill(cr);
            break;
        case Biscotti::PopupItem::Kind::Group:
            setFont(cr, 18.05, true);
            setColor(cr, 0x777777);
            drawText(cr, fitText(cr, item.text, kListRowWidth - 20), rowX + 10, middle);
            setFont(cr, 18.05);
            break;
        case Biscotti::PopupItem::Kind::Option:
            if (index == state.listChosen)
                drawCheck(cr, rowX + 6, middle - 13);
            setColor(cr, 0x323232, item.enabled ? 1 : 0.4);
            drawText(cr, fitText(cr, item.text, kListRowWidth - 50), rowX + 42, middle);
            if (index == state.listHighlight)
                drawCursor(cr, { rowX - 1, middle - 37, kListRowWidth + 2, 74 });
            break;
        }
    }
    // Where the rows shown sit in the whole list, when there are more than fit.
    if (static_cast<int>(state.list.size()) > rows) {
        double track = rowsHeight;
        double thumb = std::max(24.0, track * rows / state.list.size());
        double thumbY = m_listRowsBox.y + (track - thumb) * state.listTop / (state.list.size() - rows);
        setColor(cr, 0x000000, 0.25);
        roundedRect(cr, panel.x + panel.width - 14, thumbY, 5, thumb, 2.5);
        cairo_fill(cr);
    }
}

Hit Shell::hit(int x, int y) const
{
    if (!m_drawn.dialog.empty()) {
        if (m_drawn.form.kind == DialogKind::Engine) {
            int choice = engineChoiceAt(x, y);
            if (choice >= 0)
                return { Target::DialogChoice, choice };
        }
        if (m_dialogFieldBox.contains(x, y))
            return { Target::DialogField, -1 };
        for (size_t index = 0; index < m_formFieldBoxes.size(); ++index) {
            if (m_formFieldBoxes[index].contains(x, y))
                return { Target::DialogField, static_cast<int>(index) };
        }
        if (m_formRowsBox.contains(x, y))
            return { Target::DialogRows, -1 };
        for (size_t index = 0; index < m_dialogButtonBoxes.size(); ++index) {
            if (m_dialogButtonBoxes[index].contains(x, y))
                return { Target::DialogButton, static_cast<int>(index) };
        }
        return { Target::Outside, -1 };
    }
    if (m_drawn.settings.page != SettingsPage::None) {
        Hit hit { Target::Setting, -1 };
        hit.setting = m_settings.hit(x, y);
        return hit;
    }
    if (m_drawn.history.open) {
        Hit hit { Target::History, -1 };
        hit.history = m_history.hit(x, y, hit.historyRow);
        return hit;
    }
    if (m_book.visible()) {
        Hit hit { Target::Book, -1, BookItem::None };
        hit.book = m_book.hit(x, y, hit.index);
        return hit;
    }
    if (!m_drawn.list.empty()) {
        if (m_listRowsBox.contains(x, y)) {
            int index = m_drawn.listTop + static_cast<int>((y - m_listRowsBox.y) / kListRowHeight);
            if (index >= 0 && index < static_cast<int>(m_drawn.list.size()))
                return { Target::ListRow, index };
            return { };
        }
        if (m_listBox.contains(x, y))
            return { };
        return { Target::Outside, -1 };
    }
    // The balloon takes the touches on its tabs and buttons: the one showing's close button, the
    // tab showing, which lies over its neighbors, the others and the new tab button.
    if (m_drawn.tabStrip) {
        int current = m_drawn.currentTab;
        int count = static_cast<int>(m_stripTabRects.size());
        if (m_stripCloseRect.contains(x, y))
            return { Target::StripClose, current };
        if (current >= 0 && current < count && m_stripTabRects[current].contains(x, y))
            return { Target::StripTab, current };
        for (int index = 0; index < count; ++index) {
            if (m_stripTabRects[index].contains(x, y))
                return { Target::StripTab, index };
        }
        if (m_stripAddRect.contains(x, y))
            return { Target::StripAdd, -1 };
        if (m_stripRect.contains(x, y))
            return { };
    }
    struct Area {
        int pane;
        Target target;
    };
    // Each bar goes by its layout's touch areas, the first that holds the touch winning. The
    // corner buttons are the pair showing, and they lie over the ends of the field.
    int reach = m_topBarReach ? kTopBarTouchHeight : kTopBarHeight;
    if (y < reach) {
        namespace T = browser_ui::TopBar;
        bool onStartPage = m_drawn.address.empty();
        // The corner buttons' panes are taller than the bar and take a touch down to reach, the field and
        // the page info button only their own height.
        const Area areas[] = {
            { onStartPage ? T::B_Quit : T::B_StartPage, onStartPage ? Target::Close : Target::StartPage },
            { onStartPage ? T::B_Config : T::B_StopReloadBtn, onStartPage ? Target::Settings : Target::StopReload },
            { T::B_PageInfo, Target::PageInfo },
            { T::B_Url, Target::Address },
        };
        for (size_t at = 0; at < std::size(areas); ++at) {
            auto rect = m_topBar.paneRect(areas[at].pane, m_topBarAt.x, m_topBarAt.y);
            if (topBarButtonHit(rect.x, rect.y, rect.width, rect.height, at < 2 ? reach : kTopBarHeight, x, y))
                return { areas[at].target, -1 };
        }
        return { };
    }
    if (y >= kGamePadHeight - kToolbarHeight && !m_drawn.toolbarHidden && !m_drawn.manual) {
        namespace B = browser_ui::Toolbar;
        const Area areas[] = {
            { B::B_BtnMenu, Target::Bookmarks },
            { B::B_BtnBack, Target::Back },
            { B::B_BtnFwd, Target::Forward },
            { B::B_BtnMinus, Target::ZoomOut },
            { B::B_BtnPlus, Target::ZoomIn },
            { B::B_BtnTab, Target::Tabs },
            { B::B_BtnSearch, Target::Search },
        };
        for (auto& area : areas) {
            if (m_toolbar.paneRect(area.pane, m_toolbarAt.x, m_toolbarAt.y).contains(x, y))
                return { area.target, -1 };
        }
        return { };
    }
    return { Target::Page, -1 };
}

} // namespace BiscottiWeb
