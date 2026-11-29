// What the console browser's DAuthentication, DPageInfo and DCertificateError put in a dialog
// besides a question: text fields with labels, and a scrolling list of headed rows. Where the boxes
// go, how rows wrap and scroll, and the text the page information and certificate dialogs show are
// worked out here, so the Mac checks them and Shell only draws what it's handed.

#pragma once

#include "Messages.h"
#include "StartClock.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace BiscottiWeb {

struct FormField {
    std::string label;
    std::string text;
    // Drawn as stars, the way a password is.
    bool secret { false };
    bool operator==(const FormField&) const = default;
};

// A heading over the text under it. A row with no heading is a paragraph.
struct FormRow {
    std::string heading;
    std::string text;
    // The heading bar and the text are narrower, as DPageInfo's certificate rows are.
    bool inset { false };
    bool operator==(const FormRow&) const = default;
};

// Dialogs with a layout of their own: DFormat's blue Reset over a dark Cancel, and DSelectEngine's two
// logos over one OK.
enum class DialogKind { Plain, Reset, Engine };

struct DialogForm {
    DialogKind kind { DialogKind::Plain };
    // For DialogKind::Engine: 0 for Google, 1 for Yahoo!, the one with the check.
    int choice { 0 };
    std::vector<FormField> fields;
    std::vector<FormRow> rows;
    // Page information puts a padlock at the end of the security row's bar, or a marked one when
    // the connection isn't what it says.
    bool lock { false };
    bool lockError { false };
    // The rows are one paragraph of a plain message, which is drawn as one while it fits the box and
    // scrolls like the rows do once it doesn't.
    bool message { false };
    // How far the rows are scrolled, in pixels.
    int scroll { 0 };
    // The field a finger is holding, which shows pressed, or -1.
    int pressed { -1 };
    // What the D-pad's cursor is on: a field's index, then the buttons after the fields, left to
    // right. -1 for a form with no cursor of its own, where it's on the last button.
    int cursor { -1 };
    bool active() const { return !fields.empty() || !rows.empty(); }
    bool operator==(const DialogForm&) const = default;
};

struct FormBox {
    double x { 0 };
    double y { 0 };
    double width { 0 };
    double height { 0 };
    bool contains(double px, double py) const { return px >= x && px < x + width && py >= y && py < y + height; }
};

// DAuthentication's boxes, in GamePad pixels. Each field is a label over a WdwText1Line, the pair
// 110 apart and centered on the middle of the contents.
constexpr double kFormPanelX = 106;
constexpr double kFormPanelWidth = 642;
constexpr double kFormCenterX = 427;
constexpr double kFormFieldsCenterY = 185;
constexpr double kFormLabelX = 161;
constexpr double kFormLabelWidth = 533;
constexpr double kFormLabelHeight = 40;
constexpr double kFormFieldWidth = 560;
constexpr double kFormFieldHeight = 68;
constexpr double kFormFieldPitch = 110;
// How far under its label's middle a window's middle is.
constexpr double kFormFieldDrop = 45;
// The text inside a window starts 28 in and is 505 wide, and B_WdwText, the part that takes a touch,
// is 542x50.
constexpr double kFormTextInset = 28;
constexpr double kFormTextWidth = 505;
constexpr double kFormTouchWidth = 542;
constexpr double kFormTouchHeight = 50;
// A held window's color goes from 255 to 200, WdwText1Line's Select.
constexpr int kFormPressedWhite = 200;

struct FieldBoxes {
    std::vector<FormBox> labels;
    std::vector<FormBox> windows;
    std::vector<FormBox> touches;
};

// The labels, windows and touch areas of count fields, stacked about the middle of the contents.
inline FieldBoxes layoutFields(size_t count)
{
    FieldBoxes boxes;
    for (size_t index = 0; index < count; ++index) {
        double labelMiddle = kFormFieldsCenterY + kFormFieldPitch * (static_cast<double>(index) - (count - 1) / 2.0);
        double windowMiddle = labelMiddle + kFormFieldDrop;
        boxes.labels.push_back({ kFormLabelX, labelMiddle - kFormLabelHeight / 2, kFormLabelWidth, kFormLabelHeight });
        boxes.windows.push_back({ kFormCenterX - kFormFieldWidth / 2, windowMiddle - kFormFieldHeight / 2, kFormFieldWidth, kFormFieldHeight });
        boxes.touches.push_back({ kFormCenterX - kFormTouchWidth / 2, windowMiddle - kFormTouchHeight / 2, kFormTouchWidth, kFormTouchHeight });
    }
    return boxes;
}

// What a secret field shows: a star for each character, UTF-8 continuation bytes not counted.
inline std::string maskedText(const std::string& text)
{
    size_t characters = 0;
    for (unsigned char byte : text)
        characters += (byte & 0xc0) != 0x80;
    return std::string(characters, '*');
}

// DPageInfo's and DCertificateError's scrolling area, B_ScrollArea, in GamePad pixels. A heading is
// a bar 500 wide and 42 tall with its text centered, the text under it is centered in 477 and
// starts 4 under the bar, and a row's lines are 27.39 tall plus the layout's 4 of line space. The
// certificate rows of page information are narrower, 455 for the bar and 435 for the text. The
// text is left aligned in its box, 11.5 in from the bar's left edge, or 10 for the narrow rows. The
// next row's bar starts a row gap under the last line.
constexpr double kRowsX = 157;
constexpr double kRowsY = 108;
constexpr double kRowsWidth = 500;
constexpr double kRowsHeight = 216;
constexpr double kBarHeight = 42;
constexpr double kBarInset = 22.5;
constexpr double kTextInset = 11.5;
constexpr double kInsetTextInset = 10;
constexpr double kBarGap = 4;
constexpr double kBodyWidth = 477;
constexpr double kInsetBodyWidth = 435;
constexpr double kBodyPitch = 31.39;
// A paragraph with no heading is the question's 26.88-tall text.
constexpr double kParagraphPitch = 30.88;
constexpr double kRowGap = 12;
// The lock or error mark is 26 square, its middle 226 from the Security bar's middle.
constexpr double kMarkSize = 26;
constexpr double kMarkOffset = 226;
// The scroll bar part, BtnScrollBar_00's place beside the area.
constexpr double kScrollBarCenterX = 693;
constexpr double kScrollBarTop = 156;
constexpr double kScrollBarHeight = 120;
// A D-pad press moves the rows by one line.
constexpr int kFormStep = 31;

// One bar or line of the rows, its top in pixels from the start of all of them.
struct FormItem {
    std::string text;
    bool heading { false };
    bool inset { false };
    // A paragraph with no heading, which DCertificateError's question centers.
    bool centered { false };
    double y { 0 };
    double height { 0 };
};

struct FormFlow {
    std::vector<FormItem> items;
    double height { 0 };
};

// Breaks a word wider than maxWidth into pieces that each fit, at characters, not inside one.
inline std::vector<std::string> breakWord(const std::string& word, const std::function<double(const std::string&)>& measure, double maxWidth)
{
    std::vector<std::string> pieces;
    std::string piece;
    size_t at = 0;
    while (at < word.size()) {
        size_t length = 1;
        while (at + length < word.size() && (static_cast<unsigned char>(word[at + length]) & 0xc0) == 0x80)
            ++length;
        std::string tried = piece + word.substr(at, length);
        if (!piece.empty() && measure(tried) > maxWidth) {
            pieces.push_back(piece);
            piece.clear();
            tried = word.substr(at, length);
        }
        piece = tried;
        at += length;
    }
    if (!piece.empty())
        pieces.push_back(piece);
    return pieces;
}

// Lays the rows out for the area by measure, which gives a string's width in pixels for the font the
// text is drawn in. Each row's heading is a bar, its text follows broken at newlines and then at
// spaces, and a word wider than the line is broken where it runs out.
inline FormFlow flowRows(const std::vector<FormRow>& rows, const std::function<double(const std::string&)>& measure)
{
    FormFlow flow;
    double y = 0;
    for (auto& row : rows) {
        double width = row.inset ? kInsetBodyWidth : kBodyWidth;
        double pitch = row.heading.empty() ? kParagraphPitch : kBodyPitch;
        if (!row.heading.empty()) {
            flow.items.push_back({ row.heading, true, row.inset, false, y, kBarHeight });
            y += kBarHeight + kBarGap;
        }
        auto addLine = [&](const std::string& text) {
            flow.items.push_back({ text, false, row.inset, row.heading.empty(), y, pitch });
            y += pitch;
        };
        size_t start = 0;
        while (start <= row.text.size()) {
            size_t end = row.text.find('\n', start);
            std::string paragraph = row.text.substr(start, end == std::string::npos ? std::string::npos : end - start);
            std::string line;
            size_t at = 0;
            while (at < paragraph.size()) {
                size_t space = paragraph.find(' ', at);
                std::string word = paragraph.substr(at, space == std::string::npos ? std::string::npos : space - at);
                at = space == std::string::npos ? paragraph.size() : space + 1;
                std::string tried = line.empty() ? word : line + " " + word;
                if (measure(tried) <= width) {
                    line = tried;
                    continue;
                }
                if (!line.empty()) {
                    addLine(line);
                    line.clear();
                }
                if (measure(word) <= width) {
                    line = word;
                    continue;
                }
                auto pieces = breakWord(word, measure, width);
                for (size_t index = 0; index + 1 < pieces.size(); ++index)
                    addLine(pieces[index]);
                if (!pieces.empty())
                    line = pieces.back();
            }
            addLine(line);
            if (end == std::string::npos)
                break;
            start = end + 1;
        }
        y += kRowGap;
    }
    flow.height = std::max(0.0, y - kRowGap);
    return flow;
}

// The most the rows scroll by, in pixels, with height of them and the area showing kRowsHeight.
inline int maxFormScroll(double height)
{
    return std::max(0, static_cast<int>(std::ceil(height - kRowsHeight)));
}

// A plain message as one paragraph, its trailing line breaks dropped.
inline DialogForm messageForm(std::string text)
{
    while (!text.empty() && text.back() == '\n')
        text.pop_back();
    DialogForm form;
    form.message = true;
    form.rows.push_back({ "", std::move(text) });
    return form;
}

// Whether a message is taller than the box, by the width of text for measure.
inline bool messageOverflows(const DialogForm& form, const std::function<double(const std::string&)>& measure)
{
    return form.message && maxFormScroll(flowRows(form.rows, measure).height) > 0;
}

// A drag and the sticks scroll the rows in whole pixels. A drag's leftover fraction carries to the
// next move.
class FormScroll {
public:
    // The finger moved dy pixels down, which brings the rows' later part up. Returns the pixels to
    // scroll by, positive for later.
    int drag(double dy)
    {
        m_carry -= dy;
        int pixels = static_cast<int>(std::trunc(m_carry));
        m_carry -= pixels;
        return pixels;
    }
    void release() { m_carry = 0; }

private:
    double m_carry { 0 };
};

inline int clampScroll(int scroll, int most)
{
    return std::clamp(scroll, 0, std::max(0, most));
}

// Where the D-pad's cursor goes in a form with fields: down through the fields to the buttons, up
// back, left and right between the buttons. fields and buttons count what the dialog has.
inline int moveFormCursor(int cursor, int fields, int buttons, bool up, bool down, bool left, bool right)
{
    int total = fields + buttons;
    if (total <= 0)
        return cursor;
    cursor = std::clamp(cursor, 0, total - 1);
    if (cursor < fields) {
        if (down)
            return cursor + 1 < fields ? cursor + 1 : fields + (buttons > 0 ? buttons - 1 : 0);
        if (up)
            return std::max(0, cursor - 1);
        return cursor;
    }
    if (up)
        return fields > 0 ? fields - 1 : cursor;
    if (left)
        return std::max(fields, cursor - 1);
    if (right)
        return std::min(total - 1, cursor + 1);
    return cursor;
}

// A prompt whose question and field scroll, most pixels in all: with the cursor on the field, Up and
// Down scroll a step first, and the cursor moves on only from that end. The new scroll, or -1 when the
// press moves the cursor.
inline int promptStep(int scroll, int most, int cursor, bool up, bool down)
{
    if (cursor != 0 || most <= 0)
        return -1;
    if (up && scroll > 0)
        return std::max(0, scroll - kFormStep);
    if (down && scroll < most)
        return std::min(most, scroll + kFormStep);
    return -1;
}

// The date in the pack's PageInfo_YearMonthDay and its time in PageInfo_HourMinuteSecond, UTC. 0
// gives nothing.
inline std::string formatCertificateDate(int64_t seconds)
{
    if (seconds <= 0)
        return { };
    int64_t days = seconds / 86400;
    int64_t rest = seconds % 86400;
    // Civil date from days since 1970.
    int64_t z = days + 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    int64_t dayOfEra = z - era * 146097;
    int64_t yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
    int64_t year = yearOfEra + era * 400;
    int64_t dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
    int64_t mp = (5 * dayOfYear + 2) / 153;
    int64_t day = dayOfYear - (153 * mp + 2) / 5 + 1;
    int64_t month = mp < 10 ? mp + 3 : mp - 9;
    if (month <= 2)
        ++year;
    return clockText(stockText("PageInfo_YearMonthDay"), true, static_cast<int>(year), static_cast<int>(month), static_cast<int>(day), 0, 0, 0) + " "
        + clockText(stockText("PageInfo_HourMinuteSecond"), false, 0, 0, 0, static_cast<int>(rest / 3600), static_cast<int>(rest % 3600 / 60),
            static_cast<int>(rest % 60));
}

// What OpenSSL's verdict means in the console browser's words, empty for a number it has none for.
inline std::string certificateErrorMessage(int error)
{
    switch (error) {
    case 9: // not yet valid
    case 10: // expired
        return stockText("ErrorMessage_Brs_Ssl_OutsideValidityPeriod");
    case 13:
    case 14:
        return stockText("ErrorMessage_Brs_Ssl_ValidityPeriodFormat");
    case 18:
    case 19:
        return stockText("ErrorMessage_Brs_Ssl_SelfSignedCert");
    case 20:
    case 21:
        return stockText("ErrorMessage_Brs_Ssl_UnableToGetIssuerCertLocally");
    case 22:
        return stockText("ErrorMessage_Brs_Ssl_CertChainTooLong");
    case 25:
        return stockText("ErrorMessage_Brs_Ssl_PathLengthExceeded");
    case 34:
        return stockText("ErrorMessage_Brs_Ssl_UnhandledCriticalExtension");
    case 62:
        return stockText("ErrorMessage_Brs_Ssl_VerifyHost");
    }
    return { };
}

// The facts the page information and certificate dialogs show.
struct CertificateFacts {
    std::string subject;
    std::string issuer;
    std::string root;
    int64_t notBefore { 0 };
    int64_t notAfter { 0 };
    int error { 0 };
    std::string errorText;
};

enum class PageSecurity {
    None,
    Secure,
    InsecureContent,
    Unverified,
};

// Page information's certificate rows are narrower than its others, and the certificate error's
// are as wide.
inline void addCertificateRows(std::vector<FormRow>& rows, const CertificateFacts& certificate, bool details)
{
    auto add = [&rows, details](const std::string& heading, const std::string& text) {
        if (!text.empty())
            rows.push_back({ heading, text, !details });
    };
    add(stockText("PageInfo_CertificateOwner"), certificate.subject);
    add(stockText("PageInfo_CertificateIssuer"), certificate.issuer);
    if (details)
        add(stockText("PageInfo_CertificateRootAuthority"), certificate.root);
    add(stockText("PageInfo_ValidPeriodStart"), formatCertificateDate(certificate.notBefore));
    add(stockText("PageInfo_ValidPeriodEnd"), formatCertificateDate(certificate.notAfter));
}

// DPageInfo: the title, the address, how secure the connection is, and the certificate if there is
// one. The start page has no address and no security row.
inline DialogForm pageInfoForm(const std::string& title, const std::string& address, PageSecurity security, const CertificateFacts* certificate)
{
    DialogForm form;
    form.rows.push_back({ stockText("PageInfo_PageTitle"), title });
    if (address.empty())
        return form;
    form.rows.push_back({ stockText("PageInfo_Url"), address });
    std::string line;
    switch (security) {
    case PageSecurity::None:
        line = stockText("PageInfo_Security_NonSsl");
        break;
    case PageSecurity::Secure:
        line = stockText("PageInfo_Security_Valid");
        break;
    case PageSecurity::InsecureContent:
        line = stockText("PageInfo_Security_IncludedNonSsl");
        break;
    case PageSecurity::Unverified:
        line = stockText("PageInfo_Security_Invalid");
        break;
    }
    form.rows.push_back({ stockText("PageInfo_Security"), line });
    form.lock = security == PageSecurity::Secure;
    form.lockError = security == PageSecurity::InsecureContent || security == PageSecurity::Unverified;
    if (certificate)
        addCertificateRows(form.rows, *certificate, false);
    return form;
}

// DCertificateError: the question, then Error Details with what's wrong in the console's words, or
// the engine's when it has none, and the certificate.
inline DialogForm certificateErrorForm(const CertificateFacts& certificate)
{
    DialogForm form;
    form.rows.push_back({ "", stockText("ErrorMessage_Ssl_CommonAsk") });
    std::string message = certificateErrorMessage(certificate.error);
    if (message.empty())
        message = certificate.errorText;
    form.rows.push_back({ stockText("ErrorMessage_Ssl_CommonErrorTitle"), message });
    addCertificateRows(form.rows, certificate, true);
    return form;
}

} // namespace BiscottiWeb
