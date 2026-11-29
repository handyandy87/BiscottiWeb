// The sign-in, Page Information and certificate dialogs drawn on the Mac by Shell's own form code
// into PNGs: dialog-form-render <folder>. Shell's helpers are cut out of Shell.cpp by the Makefile
// into ShellDrawing.inc, so the pictures come from what the console runs. The panel, title strip
// and buttons are laid out here the way drawMiddle does for a form.
#include "StockMessages.h"

#include <algorithm>
#include <cairo.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../src/DialogForm.h"
#include "../src/DialogKinds.h"
#include "../src/Messages.h"
#include "../src/SearchSuggest.h"
#include "../src/SuspendedBalloon.h"

namespace BiscottiWeb {
#include "ShellDrawing.inc"

// A titled message the way drawMiddle draws one that isn't a form: wrapped to what fits, the last line
// cut with an ellipsis, over an empty scroll bar track.
static void drawPlainMessage(cairo_t* cr, const std::string& text)
{
    Area box = kTitledText;
    double pitch = 30.88;
    setFont(cr, 21);
    auto lines = wrapText(cr, text, box.width, static_cast<size_t>(box.height / pitch));
    setColor(cr, 0x323232);
    double firstMiddle = box.y + (box.height - pitch * lines.size()) / 2 + pitch / 2;
    for (size_t index = 0; index < lines.size(); ++index)
        drawCentered(cr, lines[index], box.x + box.width / 2, firstMiddle + pitch * index);
    setColor(cr, 0x000000, 0.07);
    roundedRect(cr, kScrollBar.x, kScrollBar.y, kScrollBar.width, kScrollBar.height, kScrollBar.width / 2);
    cairo_fill(cr);
}

static void drawDialog(cairo_t* cr, const std::string& title, const DialogForm& form, const std::vector<std::string>& buttons, const std::string* plain = nullptr)
{
    setColor(cr, 0x26262a);
    cairo_paint(cr);
    Area panel = kDialogPanel;
    drawPanel(cr, panel, kPanelRadius);
    roundedRect(cr, panel.x, panel.y, panel.width, kTitleHeight, kPanelRadius, kPanelRadius, 0, 0);
    setColor(cr, 0x8c8c8c);
    cairo_fill(cr);
    setFont(cr, 28);
    setColor(cr, 0xffffff);
    drawCentered(cr, title, 427, panel.y + kTitleHeight / 2);
#ifdef BEFORE
    auto drawn = drawForm(cr, form, kTitledText, 30.88);
#else
    // A message that fits is drawn as a plain one, as drawMiddle does.
    if (plain)
        drawPlainMessage(cr, *plain);
    else if (form.message && !messageScrolls(cr, form))
        drawPlainMessage(cr, form.rows[0].text);
    else
        drawForm(cr, form);
#endif
    setFont(cr, 20.25);
    size_t count = buttons.size();
    for (size_t index = 0; index < count; ++index) {
        double middle = count > 1 ? kButtonMiddles[index] : 427;
        double width = count > 1 ? kButtonWidth : kOneButtonWidth;
        Area face { middle - width / 2, kTitledButtonMiddleY - kButtonHeight / 2, width, kButtonHeight };
        roundedRect(cr, face.x - 5, face.y - 5.5, face.width + 10, face.height + 11, 15);
        setColor(cr, 0x000000, 0.12);
        cairo_fill(cr);
        roundedRect(cr, face.x, face.y, face.width, face.height, 10);
        setGradient(cr, face.y, face.y + face.height, 0xffffff, 0xcccdcc);
        cairo_fill(cr);
        setColor(cr, 0x282828);
        drawCentered(cr, buttons[index], middle, kTitledButtonMiddleY);
#ifdef BEFORE
        int onButton = static_cast<int>(count) - 1;
#else
        int onButton = form.cursor >= 0 ? form.cursor - static_cast<int>(form.fields.size()) : static_cast<int>(count) - 1;
#endif
        if (static_cast<int>(index) == onButton)
            drawCursor(cr, { face.x - 9, face.y - 10, face.width + 18, face.height + 20 });
    }
}

static void save(const std::string& folder, const char* name, const std::string& title, const DialogForm& form, const std::vector<std::string>& buttons, const std::string* plain = nullptr)
{
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 854, 480);
    cairo_t* cr = cairo_create(surface);
    drawDialog(cr, title, form, buttons, plain);
    cairo_destroy(cr);
    cairo_surface_write_to_png(surface, (folder + "/" + name + ".png").c_str());
    cairo_surface_destroy(surface);
}

// The Set User Agent list as Shell draws a list's rows, five of them from the top. The row code is
// Shell's drawMiddle copied, with the dim, panel and check as it has them.
static void saveList(const std::string& folder, const char* name, const std::vector<std::string>& names, int chosen, int top)
{
    const double kListWidth = 453, kListRowWidth = 380, kGamePadWidth = 854, kGamePadHeight = 480;
    const int kListRows = 5, kListRowHeight = 70;
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 854, 480);
    cairo_t* cr = cairo_create(surface);
    setColor(cr, 0x26262a);
    cairo_paint(cr);
    setColor(cr, 0x000000, 0.5);
    cairo_rectangle(cr, 0, 0, kGamePadWidth, kGamePadHeight);
    cairo_fill(cr);
    int rows = std::min<int>(kListRows, names.size());
    double rowsHeight = rows * kListRowHeight;
    Area panel { (kGamePadWidth - kListWidth) / 2, (kGamePadHeight - rowsHeight - 10) / 2, kListWidth, rowsHeight + 10 };
    drawPanel(cr, panel, 16);
    double rowX = (kGamePadWidth - kListRowWidth) / 2;
    setFont(cr, 18.05);
    for (int row = 0; row < rows; ++row) {
        int index = top + row;
        double rowY = panel.y + 5 + row * kListRowHeight;
        double middle = rowY + kListRowHeight / 2;
        if (row) {
            setColor(cr, 0x000000, 50 / 255.0);
            cairo_rectangle(cr, rowX, rowY, kListRowWidth, 1);
            cairo_fill(cr);
        }
        if (index == chosen)
            drawCheck(cr, rowX + 6, middle - 13);
        setColor(cr, 0x323232);
        drawText(cr, fitText(cr, names[index], kListRowWidth - 50), rowX + 42, middle);
    }
    if (static_cast<int>(names.size()) > rows) {
        double thumb = std::max(24.0, rowsHeight * rows / names.size());
        double thumbY = panel.y + 5 + (rowsHeight - thumb) * top / (names.size() - rows);
        setColor(cr, 0x000000, 0.25);
        roundedRect(cr, panel.x + panel.width - 14, thumbY, 5, thumb, 2.5);
        cairo_fill(cr);
    }
    cairo_destroy(cr);
    cairo_surface_write_to_png(surface, (folder + "/" + name + ".png").c_str());
    cairo_surface_destroy(surface);
}

#ifndef BEFORE
// A question with one button or two, each at the scale given: 1 at rest, 1.1 at the end of
// BtnDialog_00's Select, which state-anims-check holds the layout to.
static void saveQuestion(const std::string& folder, const char* name, const std::string& text, const std::vector<std::string>& buttons, size_t pressed, double scale)
{
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 854, 480);
    cairo_t* cr = cairo_create(surface);
    setColor(cr, 0x26262a);
    cairo_paint(cr);
    drawPanel(cr, kDialogPanel, kPanelRadius);
    setFont(cr, 26.5);
    setColor(cr, 0x323232);
    size_t count = buttons.size();
    bool three = count == 3;
    drawCentered(cr, text, 427, three ? kThreeButtonText.y + kThreeButtonText.height / 2 : 190);
    for (size_t index = 0; index < count; ++index) {
        ButtonPlace place = dialogButtonPlace(count, index, three, kButtonMiddleY);
        Area face { place.x - place.width / 2, place.y - kButtonHeight / 2, place.width, kButtonHeight };
        drawDialogButton(cr, face, place.x, place.y, count > 1, buttons[index], count > 1 ? place.y : kButtonMiddleY + kOneButtonTextShift,
            place.scale * (index == pressed ? scale : 1));
    }
    cairo_destroy(cr);
    cairo_surface_write_to_png(surface, (folder + "/" + name + ".png").c_str());
    cairo_surface_destroy(surface);
}
#endif


// DFormat and DSelectEngine on the dialog panel, drawn with the same helpers drawMiddle calls.
static void saveKind(const std::string& folder, const char* name, bool reset, int choice, bool cursor)
{
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 854, 480);
    cairo_t* cr = cairo_create(surface);
    setColor(cr, 0x26262a);
    cairo_paint(cr);
    drawPanel(cr, kDialogPanel, kPanelRadius, true);
    if (reset) {
        drawResetDialog(cr, stockText("Config_Confirm_SaveDeleteFirst"), { stockText("Dialog_CancelBtn"), stockText("Config_Confirm_SaveDeleteFirstBtn") }, 1, 1);
        if (cursor)
            drawCursor(cr, { kResetWarningFace.x - 9, kResetWarningFace.y - 10, kResetWarningFace.width + 18, kResetWarningFace.height + 20 });
    } else {
        drawEngineDialog(cr, stockText("Dialog_SelectEngine"), choice, cursor);
        Area face { 427 - kOneButtonWidth / 2, kButtonMiddleY - kButtonHeight / 2, kOneButtonWidth, kButtonHeight };
        setFont(cr, kOneButtonFont);
        drawOneButtonFace(cr, face);
        setColor(cr, 0x282828);
        drawCentered(cr, stockText("Dialog_Ok"), 427, kButtonMiddleY + kOneButtonTextShift);
    }
    cairo_destroy(cr);
    cairo_surface_write_to_png(surface, (folder + "/" + name + ".png").c_str());
    cairo_surface_destroy(surface);
}

// AppliTitle over a gray stand-in for the toolbar.
static void saveBalloon(const std::string& folder, const char* name, const std::string& game)
{
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 854, 480);
    cairo_t* cr = cairo_create(surface);
    setColor(cr, 0xdcdcdc);
    cairo_paint(cr);
    setColor(cr, 0xb8b8b8);
    cairo_rectangle(cr, 0, 436, 854, 44);
    cairo_fill(cr);
    drawSuspendedBalloon(cr, balloonText(game));
    cairo_destroy(cr);
    cairo_surface_write_to_png(surface, (folder + "/" + name + ".png").c_str());
    cairo_surface_destroy(surface);
}

// WordSearch over a gray page: typed text with a full page of suggestions and the arrows.
static void saveBand(const std::string& folder, const char* name, const std::string& typed, bool yahoo, int count, bool prev, bool next, int pressed)
{
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 854, 480);
    cairo_t* cr = cairo_create(surface);
    setColor(cr, 0x8a8a90);
    cairo_paint(cr);
    SearchBandState band;
    band.up = true;
    band.text = typed;
    band.yahoo = yahoo;
    for (int index = 0; index < count; ++index)
        band.items.push_back(typed + (index ? " " + std::to_string(index) + " thing to look up for the long case" : " best"));
    band.prev = prev;
    band.next = next;
    band.pressed = pressed;
    drawSearchBand(cr, band);
    cairo_destroy(cr);
    cairo_surface_write_to_png(surface, (folder + "/" + name + ".png").c_str());
    cairo_surface_destroy(surface);
}

} // namespace BiscottiWeb

int main(int argc, char** argv)
{
    if (!loadStockMessages())
        return 0;
    using namespace BiscottiWeb;
    std::string folder = argc > 1 ? argv[1] : ".";
    DialogForm auth;
    auth.fields = { { stockText("Dialog_Authentication_UserName"), "mika" }, { stockText("Dialog_Authentication_Password"), "hunter2", true } };
    saveBand(folder, "search-band", "wii u", false, 10, false, true, 3);
    saveBand(folder, "search-band-empty", "", true, 0, false, false, -1);
    saveBalloon(folder, "balloon-short", "Splatoon");
    saveBalloon(folder, "balloon-long", "The Legend of Zelda: Breath of the Wild Master Edition Deluxe Pack");
    saveKind(folder, "reset", true, 0, true);
    saveKind(folder, "engine-google", false, kEngineGoogle, true);
    saveKind(folder, "engine-yahoo", false, kEngineYahoo, false);
    save(folder, "auth", stockText("Dialog_Authentication_Title"), auth, { stockText("Dialog_CancelBtn"), stockText("Dialog_Authentication_Login") });
#ifndef BEFORE
    auth.pressed = 1;
    auth.cursor = 0;
    save(folder, "auth-pressed", stockText("Dialog_Authentication_Title"), auth, { stockText("Dialog_CancelBtn"), stockText("Dialog_Authentication_Login") });
#endif

#ifndef BEFORE
    saveQuestion(folder, "question-rest", stockText("Config_Confirm_CookieDelete"), { stockText("Dialog_CancelBtn"), stockText("Config_Confirm_CookieDeleteBtn") }, 9, 1);
    saveQuestion(folder, "question-pressed", stockText("Config_Confirm_CookieDelete"), { stockText("Dialog_CancelBtn"), stockText("Config_Confirm_CookieDeleteBtn") }, 1, 1.1);
    saveQuestion(folder, "alert-rest", stockText("Config_Msg_CookieDeleted"), { stockText("Dialog_Ok") }, 9, 1);
    saveQuestion(folder, "alert-pressed", stockText("Config_Msg_CookieDeleted"), { stockText("Dialog_Ok") }, 0, 1.1);
    // The offer to save a login, DConfirmPasswordBtn, and the one to update it.
    saveQuestion(folder, "login-save", stockText("Dialog_Password_Save"), { stockText("Dialog_Password_NotNowBtn"), stockText("Dialog_Password_NeverForThisSiteBtn"), stockText("Dialog_Password_SaveBtn") }, 9, 1);
    saveQuestion(folder, "login-save-pressed", stockText("Dialog_Password_Save"), { stockText("Dialog_Password_NotNowBtn"), stockText("Dialog_Password_NeverForThisSiteBtn"), stockText("Dialog_Password_SaveBtn") }, 1, 1.1);
    saveQuestion(folder, "login-update", stockText("Dialog_Password_Update"), { stockText("Dialog_Password_NotNowBtn"), stockText("Dialog_Password_UpdateBtn") }, 9, 1);
#endif

    CertificateFacts cert;
    cert.subject = "CN=example.com";
    cert.issuer = "CN=Example Issuing CA, O=Example Trust";
    cert.root = "CN=Example Root";
    cert.notBefore = 1700000000;
    cert.notAfter = 1800000000;
    std::string url = "https://example.com/a/very/long/path/with-no-spaces-in-it-at-all/so-the-address-has-to-break-somewhere-or-be-cut-off.html?query=1";
    auto info = pageInfoForm("Example Domain", url, PageSecurity::Secure, &cert);
    save(folder, "pageinfo", stockText("PageInfo_DialogTitle"), info, { stockText("Dialog_Ok") });
    info.scroll = 3 * (
#ifdef BEFORE
        1
#else
        kFormStep
#endif
    );
    save(folder, "pageinfo-scrolled", stockText("PageInfo_DialogTitle"), info, { stockText("Dialog_Ok") });
#ifdef BEFORE
    info.scroll = 1000;
#else
    info.scroll = 100000;
#endif
    save(folder, "pageinfo-end", stockText("PageInfo_DialogTitle"), info, { stockText("Dialog_Ok") });
    auto plain = pageInfoForm(stockText("Bookmark_StartPage"), "", PageSecurity::None, nullptr);
    save(folder, "pageinfo-start", stockText("PageInfo_DialogTitle"), plain, { stockText("Dialog_Ok") });
    auto bad = certificateErrorForm(cert);
    save(folder, "certerror", "Security Warning", bad, { stockText("Dialog_CancelBtn"), stockText("Dialog_PermitBtn") });
#ifndef BEFORE
    // The Set User Agent warning: cut off before, and now rows that scroll to the end.
    std::string warning = stockText("Config_Confirm_UserAgent");
    save(folder, "useragent-before", stockText("Config_UserAgent"), DialogForm(), { stockText("Dialog_CancelBtn"), stockText("Dialog_Ok") }, &warning);
    auto message = messageForm(warning);
    save(folder, "useragent-top", stockText("Config_UserAgent"), message, { stockText("Dialog_CancelBtn"), stockText("Dialog_Ok") });
    message.scroll = 100000;
    save(folder, "useragent-end", stockText("Config_UserAgent"), message, { stockText("Dialog_CancelBtn"), stockText("Dialog_Ok") });
    auto fits = messageForm(stockText("ParentalLock_ValidParentalLock"));
    std::vector<std::string> agents = { "Default (WebKit)", stockText("Config_UserAgent_DefaultText"), "Wii", "Nintendo 3DS", "Android", "Android - Tablet", "Chrome", "Firefox",
        "Internet Explorer", "Internet Explorer - Touch", "iPad", "iPhone", "Safari" };
    saveList(folder, "useragent-list-after", agents, 0, 0);
    saveList(folder, "useragent-list-after-end", agents, 0, static_cast<int>(agents.size()) - 5);
    std::vector<std::string> before(agents.begin() + 1, agents.end());
    saveList(folder, "useragent-list-before", before, 0, 0);
    auto tall = messageForm(warning + "\nThe user agent is what a page asks for when it decides\nwhich version of itself to send. Some pages send\nless, or nothing, to one they don't know.\n\nPick Default (WebKit) to put it back.");
    save(folder, "useragent-tall-top", stockText("Config_UserAgent"), tall, { stockText("Dialog_CancelBtn"), stockText("Dialog_Ok") });
    tall.scroll = 62;
    save(folder, "useragent-tall-mid", stockText("Config_UserAgent"), tall, { stockText("Dialog_CancelBtn"), stockText("Dialog_Ok") });
    tall.scroll = 100000;
    save(folder, "useragent-tall-end", stockText("Config_UserAgent"), tall, { stockText("Dialog_CancelBtn"), stockText("Dialog_Ok") });
    save(folder, "message-fits", stockText("Config_UserAgent"), fits, { stockText("Dialog_CancelBtn"), stockText("Dialog_Ok") });
#endif
    return 0;
}
