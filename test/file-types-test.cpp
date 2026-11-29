// Mac checks of FileTypes.h: how a refused file's type reads in the balloon.
#include "../src/OwnText.h"

#include "../src/FileTypes.h"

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

int main()
{
    CHECK(fileTypeNames("").empty() && fileTypeLine("").empty());
    CHECK(fileTypeNames("image/png,.jpg") == "PNG, JPG");
    CHECK(fileTypeNames("image/*") == ownText("Own_FileType_Images"));
    CHECK(fileTypeNames("audio/*,video/*") == ownText("Own_FileType_Audio") + ", " + ownText("Own_FileType_Video"));
    CHECK(fileTypeNames("application/pdf") == "PDF");
    CHECK(fileTypeNames("application/x-zip-compressed") == "ZIP-COMPRESSED");
    CHECK(fileTypeNames("application/vnd.openxmlformats-officedocument.wordprocessingml.document") == "DOCUMENT");
    CHECK(fileTypeNames("image/svg+xml") == "XML");
    CHECK(fileTypeNames("text/html; charset=utf-8") == "HTML");
    CHECK(fileTypeNames("application/*") == ownText("Own_FileType_Files", { "APPLICATION" }));
    // Spaces and empty entries drop out, and a type named twice is named once.
    CHECK(fileTypeNames(" .png , ,image/png, .PNG") == "PNG");
    // Four names, then more.
    CHECK(fileTypeNames(".a,.b,.c,.d") == "A, B, C, D");
    CHECK(fileTypeNames(".a,.b,.c,.d,.e") == ownText("Own_FileType_More", { "A, B, C, D" }));
    CHECK(fileTypeLine("application/pdf") == ownText("Own_FileType_Line", { "PDF" }));

    if (failures)
        return 1;
    std::printf("file types ok\n");
    return 0;
}
