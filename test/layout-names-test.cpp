// Mac checks of the generated BtnCheck_01 layout: materials whose names differ only by a trailing
// space in the file stay apart, so W_Btn's corners draw with their own art and CheckOn turns the
// right edges green.
#include "BtnCheck_01.h"

#include <cstdio>

using namespace browser_ui;
namespace B = BtnCheck_01;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

static bool animates(int animation, int material)
{
    const auto& anim = B::kLayout.animations[animation];
    for (int at = anim.firstTrack; at < anim.firstTrack + anim.trackCount; ++at) {
        if (B::kLayout.tracks[at].material == material)
            return true;
    }
    return false;
}

int main()
{
    // All 26 of the file's materials, W_BtnLT and "W_BtnLT " among them.
    CHECK(B::MaterialCount == 26);
    CHECK(B::kLayout.materials[B::Mat_W_BtnLT].mapCount == 3);
    CHECK(B::kLayout.materials[B::Mat_W_BtnLT_].mapCount == 1);
    CHECK(B::kLayout.materials[B::Mat_W_BtnLB].mapCount == 3);
    CHECK(B::kLayout.materials[B::Mat_W_BtnLB_].mapCount == 1);
    // W_Btn's left corners are its own, and W_BtnL's top and bottom edges the other two.
    const auto& button = B::kLayout.windows[B::kLayout.panes[B::W_Btn].window];
    CHECK(button.frameMaterial[0] == B::Mat_W_BtnLT && button.frameMaterial[2] == B::Mat_W_BtnLB);
    const auto& shade = B::kLayout.windows[B::kLayout.panes[B::W_BtnL].window];
    CHECK(shade.frameMaterial[6] == B::Mat_W_BtnLT_ && shade.frameMaterial[7] == B::Mat_W_BtnLB_);
    // CheckOn turns W_Btn's bottom left and W_BtnL's bottom edge green, each by its own track.
    CHECK(animates(B::Anim_CheckOn, B::Mat_W_BtnLB));
    CHECK(animates(B::Anim_CheckOn, B::Mat_W_BtnLB_));
    if (failures)
        return 1;
    std::puts("layout-names-test: ok");
    return 0;
}
