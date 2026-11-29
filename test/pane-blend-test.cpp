// Mac checks of PaneBlend.h against UniversalPanes as the kit has it: each spare picture's blend,
// the corners of a premultiplied quad, and a page icon's pixels kept premultiplied or made
// straight.
#include "../src/PaneBlend.h"
#include "UniversalPanes.h"

#include <cmath>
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

namespace U = browser_ui::UniversalPanes;
using Factor = browser_ui::BlendFactor;

static BlendKind kindOf(int pane)
{
    const auto& blend = U::kLayout.materials[U::kLayout.panes[pane].material].blend;
    return blendKind(blend.used, blend.op == browser_ui::BlendOp::Add, blend.source, blend.destination);
}

int main()
{
    CHECK(kindOf(U::P_Default) == BlendKind::Over);
    CHECK(kindOf(U::P_DirectAlpha) == BlendKind::Replace);
    CHECK(kindOf(U::P_PremultipliedAlpha) == BlendKind::Premultiplied);

    // The ones the chrome had before stay as they were.
    CHECK(blendKind(true, true, Factor::SrcAlpha, Factor::One) == BlendKind::Add);
    CHECK(blendKind(true, true, Factor::Zero, Factor::SrcColor) == BlendKind::Multiply);
    CHECK(blendKind(true, true, Factor::DstColor, Factor::Zero) == BlendKind::Multiply);
    CHECK(blendKind(true, true, Factor::Zero, Factor::One) == BlendKind::MaskOnly);
    CHECK(blendKind(true, true, Factor::SrcAlpha, Factor::InvSrcAlpha) == BlendKind::Over);
    CHECK(blendKind(false, true, Factor::One, Factor::InvSrcAlpha) == BlendKind::Over);
    CHECK(blendKind(true, false, Factor::One, Factor::InvSrcAlpha) == BlendKind::Over);

    // A pane at half alpha takes a premultiplied texel's color down by half too.
    float corner[4] = { 1.0f, 0.5f, 0.25f, 0.5f };
    premultiplyCorner(corner);
    CHECK(std::fabs(corner[0] - 0.5f) < 1e-6f && std::fabs(corner[1] - 0.25f) < 1e-6f && std::fabs(corner[2] - 0.125f) < 1e-6f);
    CHECK(corner[3] == 0.5f);

    // A faint pixel, 0x10 alpha with 0x03 red premultiplied: kept as it is, or made straight with
    // the rounding that loses its low bits.
    const uint32_t pixels[3] = { 0x10030201, 0xff804020, 0x00000000 };
    uint8_t kept[12];
    uint8_t straight[12];
    iconBytes(pixels, 3, true, kept);
    iconBytes(pixels, 3, false, straight);
    CHECK(kept[0] == 0x03 && kept[1] == 0x02 && kept[2] == 0x01 && kept[3] == 0x10);
    CHECK(straight[0] == 0x03 * 255 / 0x10 && straight[1] == 0x02 * 255 / 0x10 && straight[2] == 0x01 * 255 / 0x10 && straight[3] == 0x10);
    CHECK(kept[4] == 0x80 && kept[5] == 0x40 && kept[6] == 0x20 && kept[7] == 0xff);
    CHECK(straight[4] == 0x80 && straight[5] == 0x40 && straight[6] == 0x20 && straight[7] == 0xff);
    CHECK(kept[8] == 0 && straight[8] == 0 && straight[11] == 0);

    if (failures)
        return 1;
    std::puts("pane-blend-test: ok");
    return 0;
}
