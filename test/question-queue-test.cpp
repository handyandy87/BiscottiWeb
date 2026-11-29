// Mac checks of QuestionQueue.h: which boxes are held back as a repeat.
#include "StockMessages.h"

#include "../src/QuestionQueue.h"

#include <cstdio>
#include <deque>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

struct Question {
    std::string text;
    std::vector<std::string> buttons;
    std::function<void(int)> answered;
    std::string title;
};

int main()
{
    if (!loadStockMessages())
        return 0;
    std::deque<Question> waiting;
    std::function<void(int)> none;
    std::function<void(int)> something = [](int) { };
    CHECK(!noticeAlreadyWaiting(waiting, stockText("ErrorMessage_Brs_CannotMimeType"), { stockText("Dialog_Ok") }, "", none));
    waiting.push_back({ stockText("ErrorMessage_Brs_CannotMimeType"), { stockText("Dialog_Ok") }, none, "" });
    // The same notice, up or waiting, is a repeat.
    CHECK(noticeAlreadyWaiting(waiting, stockText("ErrorMessage_Brs_CannotMimeType"), { stockText("Dialog_Ok") }, "", none));
    // Another text, another title, or a box with a choice or an answer to run is not.
    CHECK(!noticeAlreadyWaiting(waiting, stockText("ErrorMessage_Brs_CannotUpload"), { stockText("Dialog_Ok") }, "", none));
    CHECK(!noticeAlreadyWaiting(waiting, stockText("ErrorMessage_Brs_CannotMimeType"), { stockText("Dialog_Ok") }, stockText("Dialog_JavaScriptTitle"), none));
    CHECK(!noticeAlreadyWaiting(waiting, stockText("ErrorMessage_Brs_CannotMimeType"), { stockText("Dialog_CancelBtn"), stockText("Dialog_Ok") }, "", none));
    CHECK(!noticeAlreadyWaiting(waiting, stockText("ErrorMessage_Brs_CannotMimeType"), { stockText("Dialog_Ok") }, "", something));
    // A waiting box that runs something when it's answered doesn't stand for a plain notice.
    std::deque<Question> asking;
    asking.push_back({ stockText("ErrorMessage_Brs_CannotMimeType"), { stockText("Dialog_Ok") }, something, "" });
    CHECK(!noticeAlreadyWaiting(asking, stockText("ErrorMessage_Brs_CannotMimeType"), { stockText("Dialog_Ok") }, "", none));

    if (failures) {
        std::printf("question-queue-test: %d failed\n", failures);
        return 1;
    }
    std::printf("question-queue-test: ok\n");
    return 0;
}
