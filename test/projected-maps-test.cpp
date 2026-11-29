// Mac checks of projectedMaps() on the generated BtnBasic_00, BtnHelp and ToolbarMv layouts: the faces
// read ProjectTex_02 across the screen, warped by their third map at the material's indirect scale, the
// disabled face reads InvalidGrad with no warp, and the label's material reads nothing. The video
// bar's faces read GrdTool_01 and add it to their art, with no warp, and its progress bars read nothing.
// The spinner's tail takes ProgBarPattern as a pattern, which patternMaps() sees and projectedMaps() doesn't,
// and so does the select frame's shimmer. secondMap() takes the one-stage combines of two plain maps and
// leaves the curtain's indirect one out. patternAt() reads a pattern at one texel to the pixel from the
// screen's center, turned and moved by the quad's matrix.
#include "AppLoading.h"
#include "BtnBasic_00.h"
#include "BtnHelp.h"
#include "BtnTabAdd.h"
#include "Curtain.h"
#include "Effect.h"
#include "LayerPattern.h"
#include "LoadingIcon.h"
#include "SelectFrameDrc.h"
#include "ToolbarMv.h"
#include "ProjectedMaps.h"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace browser_ui;
using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

static bool named(int texture, const char* tail)
{
    const char* file = kTextures[texture].file;
    size_t length = std::strlen(file);
    size_t tailLength = std::strlen(tail);
    return length >= tailLength && !std::strcmp(file + length - tailLength, tail);
}

int main()
{
    ProjectedMaps maps;
    const auto& face = BtnBasic_00::kLayout.materials[BtnBasic_00::Mat_W_BtnLT];
    CHECK(projectedMaps(face, maps));
    CHECK(maps.projected == 1 && maps.warp == 2 && maps.stages == 2);
    CHECK(named(face.maps[maps.projected].texture, "ProjectTex_02^o.bflim"));
    CHECK(named(face.maps[maps.warp].texture, "BtnBasic_00TI+t.bflim"));
    CHECK(face.indirectScaleU > 0.29f && face.indirectScaleU < 0.31f && face.indirectScaleV > 0.29f && face.indirectScaleV < 0.31f);

    const auto& help = BtnHelp::kLayout.materials[BtnHelp::Mat_P_BtnHelp];
    CHECK(projectedMaps(help, maps));
    CHECK(maps.projected == 1 && maps.warp == 2 && maps.stages == 2);

    const auto& disabled = BtnBasic_00::kLayout.materials[BtnBasic_00::Mat_W_InvalidC];
    CHECK(projectedMaps(disabled, maps));
    CHECK(maps.projected == 1 && maps.warp == -1 && maps.stages == 1);
    CHECK(named(disabled.maps[maps.projected].texture, "InvalidGrad^c.bflim"));

    CHECK(!projectedMaps(BtnBasic_00::kLayout.materials[BtnBasic_00::Mat_T_BtnBasic_00], maps));
    CHECK(maps.projected == -1 && maps.warp == -1);
    CHECK(!projectedMaps(BtnBasic_00::kLayout.materials[BtnBasic_00::Mat_W_BtnLC], maps));
    CHECK(!maps.add);
    CHECK(projectedMaps(BtnBasic_00::kLayout.materials[BtnBasic_00::Mat_W_BtnLT], maps) && !maps.add);

    // The video bar: stage 0 adds, stage 1 replaces the alpha, and the third map reads across the
    // layout too, so there is nothing to warp by.
    const auto& bar = ToolbarMv::kLayout.materials[ToolbarMv::Mat_W_BtnDisplayC];
    CHECK(projectedMaps(bar, maps));
    CHECK(maps.projected == 1 && maps.warp == -1 && maps.stages == 2 && maps.add);
    CHECK(named(bar.maps[maps.projected].texture, "GrdTool_01^o.bflim"));
    CHECK(!projectedMaps(ToolbarMv::kLayout.materials[ToolbarMv::Mat_W_ProgBarLT], maps));
    CHECK(!maps.add);
    int faces = 0;
    for (int index = 0; index < ToolbarMv::kLayout.materialCount; ++index) {
        if (projectedMaps(ToolbarMv::kLayout.materials[index], maps))
            ++faces;
    }
    CHECK(faces == 35);

    const auto& tail = LoadingIcon::kLayout.materials[LoadingIcon::Mat_P_Rotate];
    CHECK(patternMaps(tail, maps));
    CHECK(maps.pattern && maps.projected == 1 && maps.warp == -1 && maps.stages == 1 && !maps.add);
    CHECK(named(tail.maps[maps.projected].texture, "ProgBarPattern_00^o.bflim"));
    CHECK(kTextures[tail.maps[maps.projected].texture].width == 16);
    CHECK(!projectedMaps(tail, maps) && !maps.pattern);
    // The ring has one map, and none of the bar's or a face's combines is a pattern.
    CHECK(!patternMaps(LoadingIcon::kLayout.materials[LoadingIcon::Mat_P_Base], maps));
    for (int index = 0; index < ToolbarMv::kLayout.materialCount; ++index)
        CHECK(!patternMaps(ToolbarMv::kLayout.materials[index], maps));
    CHECK(!patternMaps(face, maps) && !patternMaps(disabled, maps));

    // The select frame's corners take FrameCover as a pattern, which Wait turns.
    const auto& shimmer = SelectFrameDrc::kLayout.materials[SelectFrameDrc::Mat_W_SelectFrame_01LT];
    CHECK(patternMaps(shimmer, maps) && maps.projected == 1);
    CHECK(named(shimmer.maps[maps.projected].texture, "FrameCover_00^h.bflim"));

    SecondMap second;
    CHECK(secondMap(AppLoading::kLayout.materials[AppLoading::Mat_P_Base], second));
    CHECK(second.color == SecondCombine::Modulate && second.alpha == SecondCombine::Modulate);
    CHECK(secondMap(BtnTabAdd::kLayout.materials[BtnTabAdd::Mat_W_BtnAdd_00LT], second));
    CHECK(second.color == SecondCombine::Add && second.alpha == SecondCombine::Modulate);
    CHECK(secondMap(Effect::kLayout.materials[Effect::Mat_P_EffectsB_00], second));
    CHECK(second.color == SecondCombine::Subtract && second.alpha == SecondCombine::Replace);
    CHECK(!secondMap(Curtain::kLayout.materials[Curtain::Mat_P_Curtain_00], second));
    CHECK(!secondMap(face, second) && !secondMap(disabled, second) && !secondMap(tail, second) && !secondMap(shimmer, second));
    CHECK(!secondMap(LoadingIcon::kLayout.materials[LoadingIcon::Mat_P_Base], second));

    // The identity reads what the shader's pattern reads: the texture's middle at the screen's
    // center, a texture's width to the right one texel to the pixel, v down.
    const float identity[6] = { 1, 0, 0, 0, 1, 0 };
    float u = 0, v = 0;
    CHECK(Present::identityMatrix(identity));
    Present::patternAt(427, 240, 854, 480, 16, identity, u, v);
    CHECK(u == 0.5f && v == 0.5f);
    Present::patternAt(427 + 16, 240 + 8, 854, 480, 16, identity, u, v);
    CHECK(u == 1.5f && v == 1.0f);
    // A quarter turn takes a step right into a step down, then the move goes on top.
    const float turned[6] = { 0, -1, 0.25f, 1, 0, 0 };
    CHECK(!Present::identityMatrix(turned));
    Present::patternAt(427 + 16, 240, 854, 480, 16, turned, u, v);
    CHECK(std::fabs(u - 0.75f) < 1e-6f && std::fabs(v - 1.5f) < 1e-6f);
    if (failures)
        return 1;
    std::puts("projected-maps-test: ok");
    return 0;
}
