// Mac checks of DialogForm.h: where the fields go, how the rows wrap and scroll, and the text the
// page information and certificate dialogs show.
#include "StockMessages.h"

#include "../src/DialogForm.h"

#include <cstdio>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

static double tenPixelsACharacter(const std::string& text)
{
    return text.size() * 10.0;
}

static bool overlaps(const FormBox& a, const FormBox& b)
{
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
}

int main()
{
    if (!loadStockMessages())
        return 0;
    // DAuthentication's boxes: labels at x 161 with middles 130 and 240, windows 560x68 at x 147 with
    // middles 175 and 285, touch areas 542x50 on the windows' middles.
    auto boxes = layoutFields(2);
    CHECK(boxes.windows.size() == 2 && boxes.labels.size() == 2 && boxes.touches.size() == 2);
    CHECK(boxes.labels[0].x == 161 && boxes.labels[0].width == 533 && boxes.labels[0].height == 40);
    CHECK(boxes.labels[0].y + boxes.labels[0].height / 2 == 130 && boxes.labels[1].y + boxes.labels[1].height / 2 == 240);
    CHECK(boxes.windows[0].x == 147 && boxes.windows[0].width == 560 && boxes.windows[0].height == 68);
    CHECK(boxes.windows[0].y + boxes.windows[0].height / 2 == 175 && boxes.windows[1].y + boxes.windows[1].height / 2 == 285);
    CHECK(boxes.touches[1].width == 542 && boxes.touches[1].height == 50 && boxes.touches[1].y + 25 == 285);
    CHECK(!overlaps(boxes.windows[0], boxes.windows[1]));
    CHECK(!overlaps(boxes.labels[1], boxes.windows[0]));
    CHECK(boxes.windows[0].x >= kFormPanelX && boxes.windows[0].x + boxes.windows[0].width <= kFormPanelX + kFormPanelWidth);
    CHECK(boxes.windows[0].contains(boxes.windows[0].x + 1, boxes.windows[0].y + 1));
    CHECK(layoutFields(0).windows.empty());
    CHECK(layoutFields(1).windows[0].y + 34 == 230);

    CHECK(maskedText("hunter2") == "*******");
    CHECK(maskedText("caf\xc3\xa9") == "****");
    CHECK(maskedText("").empty());

    // Rows: a heading is a 42 bar with its text 4 under it, text wraps at spaces and breaks at
    // newlines, a word wider than the line is broken where it runs out, and rows are 12 apart.
    std::vector<FormRow> rows = { { stockText("PageInfo_PageTitle"), "one two three four five six seven eight nine ten eleven" }, { stockText("PageInfo_Security"), "a\nb" }, { "", "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx" } };
    auto flow = flowRows(rows, tenPixelsACharacter);
    CHECK(flow.items.size() == 9);
    CHECK(flow.items[0].heading && flow.items[0].text == stockText("PageInfo_PageTitle") && flow.items[0].y == 0 && flow.items[0].height == kBarHeight);
    CHECK(flow.items[1].text == "one two three four five six seven eight nine" && !flow.items[1].heading);
    CHECK(flow.items[1].y == kBarHeight + kBarGap);
    CHECK(flow.items[2].text == "ten eleven");
    CHECK(flow.items[2].y == flow.items[1].y + kBodyPitch);
    CHECK(flow.items[3].heading && flow.items[3].y == flow.items[2].y + kBodyPitch + kRowGap);
    CHECK(flow.items[4].text == "a" && flow.items[5].text == "b");
    CHECK(flow.items[6].text.size() == 47 && flow.items[7].text.size() == 47 && flow.items[8].text.size() == 2);
    CHECK(flow.items[6].centered && !flow.items[0].centered && !flow.items[1].centered);
    CHECK(flow.items[6].y == flow.items[5].y + kBodyPitch + kRowGap && flow.items[7].y == flow.items[6].y + kParagraphPitch);
    CHECK(flow.height == flow.items[8].y + kParagraphPitch);
    // A long address wider than the line is cut at characters, none lost, and a UTF-8 character stays whole.
    auto url = flowRows({ { stockText("PageInfo_Url"), "https://example.com/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa" } }, tenPixelsACharacter);
    std::string joined;
    for (auto& item : url.items)
        if (!item.heading)
            joined += item.text;
    CHECK(joined == "https://example.com/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    CHECK(breakWord("a\xc3\xa9" "b", [](const std::string& text) { return text.size() * 10.0; }, 25).size() == 3);
    CHECK(breakWord("a\xc3\xa9" "b", [](const std::string& text) { return text.size() * 10.0; }, 25)[1] == "\xc3\xa9");
    // The certificate rows of page information use the narrow bars.
    auto narrow = flowRows({ { stockText("PageInfo_CertificateOwner"), "CN=x", true } }, tenPixelsACharacter);
    CHECK(narrow.items[0].inset && narrow.items[1].inset);

    // A plain message is one paragraph, its trailing line breaks dropped. The Set User Agent warning is
    // taller than the box, so it scrolls; a short question isn't and doesn't.
    auto warning = messageForm(stockText("Config_Confirm_UserAgent"));
    CHECK(warning.message && warning.active() && warning.rows.size() == 1 && warning.rows[0].heading.empty());
    CHECK(warning.rows[0].text.back() == '.');
    CHECK(messageOverflows(warning, tenPixelsACharacter));
    auto warningFlow = flowRows(warning.rows, tenPixelsACharacter);
    CHECK(warningFlow.items.size() == 7);
    int warningMost = maxFormScroll(warningFlow.height);
    CHECK(warningMost > 0);
    // Scrolled to the end, the last line is inside the box; one line more and the first has gone.
    CHECK(warningFlow.items.back().y + warningFlow.items.back().height - warningMost <= kRowsHeight);
    CHECK(clampScroll(warningMost + 100, warningMost) == warningMost);
    // The D-pad's step and a drag both move it, and neither goes past either end.
    CHECK(clampScroll(0 + kFormStep, warningMost) == std::min(kFormStep, warningMost));
    CHECK(clampScroll(-kFormStep, warningMost) == 0);
    FormScroll messageDrag;
    CHECK(clampScroll(0 + messageDrag.drag(-20), warningMost) == std::min(20, warningMost));
    auto longer = messageForm(std::string(40, 'x') + " " + std::string(40, 'y') + "\n\n\n\n\n\n\nz");
    CHECK(messageOverflows(longer, tenPixelsACharacter));
    CHECK(maxFormScroll(flowRows(longer.rows, tenPixelsACharacter).height) > warningMost);
    auto shortAsk = messageForm(stockText("Config_Confirm_CookieDelete"));
    CHECK(!messageOverflows(shortAsk, tenPixelsACharacter));
    CHECK(!messageOverflows(messageForm("one\ntwo\nthree\nfour\nfive\nsix\n\n\n"), tenPixelsACharacter));
    CHECK(messageOverflows(messageForm("1\n2\n3\n4\n5\n6\n7\n8"), tenPixelsACharacter));
    // Only a message asks: rows that are Page Information's never take the plain path.
    CHECK(!messageOverflows(pageInfoForm("t", "https://example.com/", PageSecurity::Secure, nullptr), tenPixelsACharacter));
    CHECK(messageForm("").rows[0].text.empty());

    CHECK(maxFormScroll(300) == 84);
    CHECK(maxFormScroll(216) == 0);
    CHECK(maxFormScroll(100) == 0);
    CHECK(clampScroll(9, 4) == 4);
    CHECK(clampScroll(-2, 4) == 0);

    // A drag brings content up as the finger goes up, and leftover fractions carry.
    FormScroll drag;
    CHECK(drag.drag(-20.5) == 20);
    CHECK(drag.drag(-0.6) == 1);
    CHECK(drag.drag(50) == -49);
    drag.release();
    CHECK(drag.drag(-0.5) == 0);

    // The cursor goes down through the fields to the right-hand button, and back up to the last field.
    CHECK(moveFormCursor(0, 2, 2, false, true, false, false) == 1);
    CHECK(moveFormCursor(1, 2, 2, false, true, false, false) == 3);
    CHECK(moveFormCursor(3, 2, 2, false, false, true, false) == 2);
    // A prompt's one field over Cancel and OK: Down from the field goes to OK, Up from either button back.
    CHECK(moveFormCursor(0, 1, 2, false, true, false, false) == 2);
    CHECK(moveFormCursor(2, 1, 2, false, false, true, false) == 1);
    CHECK(moveFormCursor(1, 1, 2, true, false, false, false) == 0);
    CHECK(moveFormCursor(2, 1, 2, true, false, false, false) == 0);
    CHECK(moveFormCursor(0, 1, 2, false, false, false, true) == 0);
    // A long prompt scrolls from the field before the cursor leaves it.
    CHECK(promptStep(0, 100, 0, false, true) == kFormStep);
    CHECK(promptStep(90, 100, 0, false, true) == 100);
    CHECK(promptStep(100, 100, 0, false, true) == -1);
    CHECK(promptStep(10, 100, 0, true, false) == 0);
    CHECK(promptStep(0, 100, 0, true, false) == -1);
    CHECK(promptStep(0, 0, 0, false, true) == -1);
    CHECK(promptStep(0, 100, 2, true, false) == -1);
    CHECK(moveFormCursor(2, 2, 2, false, false, true, false) == 2);
    CHECK(moveFormCursor(2, 2, 2, false, false, false, true) == 3);
    CHECK(moveFormCursor(3, 2, 2, false, false, false, true) == 3);
    CHECK(moveFormCursor(3, 2, 2, true, false, false, false) == 1);
    CHECK(moveFormCursor(0, 2, 2, true, false, false, false) == 0);
    CHECK(moveFormCursor(0, 2, 2, false, false, true, true) == 0);

    CHECK(formatCertificateDate(0).empty());
    CHECK(formatCertificateDate(1700000000) == "11/14/2023 22:13:20");
    CHECK(formatCertificateDate(951782400) == "02/29/2000 0:00:00");

    CHECK(certificateErrorMessage(18) == stockText("ErrorMessage_Brs_Ssl_SelfSignedCert"));
    CHECK(certificateErrorMessage(10) == stockText("ErrorMessage_Brs_Ssl_OutsideValidityPeriod"));
    CHECK(certificateErrorMessage(62) == stockText("ErrorMessage_Brs_Ssl_VerifyHost"));
    CHECK(certificateErrorMessage(7).empty());

    CertificateFacts cert;
    cert.subject = "CN=expired.example";
    cert.issuer = "CN=Some CA";
    cert.root = "CN=Some Root";
    cert.notBefore = 1700000000;
    cert.notAfter = 1800000000;
    cert.error = 10;
    cert.errorText = "certificate has expired";

    auto bad = certificateErrorForm(cert);
    CHECK(bad.rows.size() == 7);
    CHECK(bad.rows[0].heading.empty() && bad.rows[0].text == stockText("ErrorMessage_Ssl_CommonAsk"));
    CHECK(bad.rows[1].heading == stockText("ErrorMessage_Ssl_CommonErrorTitle"));
    CHECK(bad.rows[1].text == stockText("ErrorMessage_Brs_Ssl_OutsideValidityPeriod"));
    CHECK(bad.rows[2].heading == stockText("PageInfo_CertificateOwner") && bad.rows[2].text == "CN=expired.example");
    CHECK(bad.rows[4].heading == stockText("PageInfo_CertificateRootAuthority"));
    CHECK(bad.rows[5].heading == stockText("PageInfo_ValidPeriodStart") && bad.rows[6].heading == stockText("PageInfo_ValidPeriodEnd"));
    cert.error = 7;
    CHECK(certificateErrorForm(cert).rows[1].text == "certificate has expired");
    // Nothing on the certificate but the error still gives the dialog its rows.
    CertificateFacts bare;
    bare.error = 20;
    CHECK(certificateErrorForm(bare).rows.size() == 2);
    CHECK(bad.active());

    auto secure = pageInfoForm("Example", "https://example.com/", PageSecurity::Secure, &cert);
    CHECK(secure.lock && !secure.lockError);
    CHECK(secure.rows[3].inset && secure.rows[3].heading == stockText("PageInfo_CertificateOwner") && !secure.rows[0].inset);
    CHECK(secure.rows.size() == 7);
    CHECK(secure.rows[2].heading == stockText("PageInfo_Security") && secure.rows[2].text == stockText("PageInfo_Security_Valid"));
    auto plain = pageInfoForm("Example", "http://example.com/", PageSecurity::None, nullptr);
    CHECK(!plain.lock && !plain.lockError);
    CHECK(pageInfoForm("Example", "https://example.com/", PageSecurity::Unverified, nullptr).lockError);
    CHECK(!bad.rows[2].inset);
    CHECK(plain.rows.size() == 3);
    CHECK(plain.rows[2].text == stockText("PageInfo_Security_NonSsl"));
    auto start = pageInfoForm(stockText("Bookmark_StartPage"), "", PageSecurity::None, nullptr);
    CHECK(start.rows.size() == 1);
    CHECK(!DialogForm().active());

    if (failures) {
        std::printf("dialog-form-test: %d failed\n", failures);
        return 1;
    }
    std::printf("dialog-form-test: ok\n");
    return 0;
}
