// The boxes and the pure logic of DFormat (the reset confirmation: text, a blue Reset button and a
// dark Cancel under it) and DSelectEngine (the search engine question: two logos to pick between and
// one OK), in GamePad pixels. Shell draws from these and Session moves the pick, so the Mac checks
// both without a console.

#pragma once

#include "OwnText.h"

#include "Messages.h"

#include "DialogForm.h"

#include <string>

namespace BiscottiWeb {

// DFormat. The text is centered in its box; the faces are the visible part of BtnDialogWarning and
// BtnDialogClose, and the touch boxes are their B_Btn and B_BtnDialogClose bounds.
constexpr FormBox kResetText { 146, 50, 562, 212 };
constexpr FormBox kResetWarningFace { 222, 255.5, 410, 56 };
constexpr FormBox kResetCancelFace { 182, 358, 490, 64 };
constexpr FormBox kResetWarningTouch { 200.5, 244.5, 453, 78 };
constexpr FormBox kResetCancelTouch { 160.5, 360, 533, 60 };
constexpr double kResetTextPitch = 38.56;

// The buttons of a reset question, in the order Session answers them: Cancel first, Reset last.
constexpr int kResetCancel = 0;
constexpr int kResetReset = 1;

inline FormBox resetTouch(int button) { return button == kResetReset ? kResetWarningTouch : kResetCancelTouch; }

// DSelectEngine. The question's box, the two logos' windows (BtnCheck_01 is 290x145) and the bounds
// that take a touch in each.
constexpr FormBox kEngineText { 124, 53, 606, 134 };
constexpr double kEngineWindowY = 167.5;
constexpr double kEngineWindowX[2] = { 142, 422 };
constexpr double kEngineWindowWidth = 290;
constexpr double kEngineWindowHeight = 145;
constexpr double kEngineTextPitch = 37.92;
constexpr int kEngineGoogle = 0;
constexpr int kEngineYahoo = 1;

inline FormBox engineWindow(int choice) { return { kEngineWindowX[choice ? 1 : 0], kEngineWindowY, kEngineWindowWidth, kEngineWindowHeight }; }
// B_Btn: 235x100 at 27.5, 21.5 inside the window.
inline FormBox engineTouch(int choice)
{
    FormBox window = engineWindow(choice);
    return { window.x + 27.5, window.y + 21.5, 235, 100 };
}

// Which logo a point is on, or -1.
inline int engineChoiceAt(double x, double y)
{
    for (int choice = 0; choice < 2; ++choice) {
        if (engineTouch(choice).contains(x, y))
            return choice;
    }
    return -1;
}

// Left and Right move the check between the two logos. A pad with neither pressed leaves it.
inline int moveEngineChoice(int choice, bool left, bool right)
{
    if (left && !right)
        return kEngineGoogle;
    if (right && !left)
        return kEngineYahoo;
    return choice;
}

inline DialogForm resetForm()
{
    DialogForm form;
    form.kind = DialogKind::Reset;
    return form;
}

// The question with the pick it starts on, the engine the browser has now or Google.
inline DialogForm engineForm(int choice)
{
    DialogForm form;
    form.kind = DialogKind::Engine;
    form.choice = choice ? kEngineYahoo : kEngineGoogle;
    return form;
}

// Reset Save Data's first question.
inline std::string resetQuestion()
{
    return stockText("Config_Confirm_SaveDeleteFirst");
}

// Reset Save Data's answer, including a failed write to the card.
inline std::string resetAnswer(bool whole)
{
    if (!whole)
        return ownText("Own_Config_ResetFailed");
    return stockText("Config_Msg_SaveDeleted");
}

// Delete All User Names and Passwords' answer, including a failed write to the card.
inline std::string deleteLoginsAnswer(bool written)
{
    if (!written)
        return ownText("Own_Config_DeleteLoginsFailed");
    return stockText("Config_Msg_DeletedAllPassword");
}

// The text a page's alert, confirm or prompt shows. Its dialog is up while the text isn't empty, so
// an empty message shows as a space, which draws nothing.
// The most bytes of a page's own text a dialog lays out, since each line of it is measured.
constexpr size_t kPageDialogBytes = 4096;

// text cut to at most bytes, never inside a character, with an ellipsis when some went.
inline std::string cutText(const std::string& text, size_t bytes)
{
    if (text.size() <= bytes)
        return text;
    while (bytes && (static_cast<unsigned char>(text[bytes]) & 0xc0) == 0x80)
        --bytes;
    return text.substr(0, bytes) + "\u2026";
}

inline std::string pageDialogText(const std::string& message)
{
    return message.empty() ? std::string(" ") : cutText(message, kPageDialogBytes);
}

} // namespace BiscottiWeb
