// Poses the GamePad's toolbar or the bookmark book's bottom left with a stand-in Mii face and
// MiiBook's book, and writes the quads to OUT/quads.txt for test/tools/settings-render.py to draw.
// The face is made up here, since the Mac has no account service; the placing, the pose and the
// book are the app's own code.
//   mii-render OUT toolbar|book COLOR [none|book3d]   COLOR is the favorite color, 0 to 11
//   mii-render OUT motion hop|open|idle|close|back FRAME COLOR [long]   the Mii a frame into that step of
//   its move, hop and back on the toolbar, open, idle and close in the book; long is the first, slow opening

#include "StockMessages.h"

#include "BookCover.h"
#include "BookmarkPanel_01.h"
#include "MainDrc.h"
#include "Mii.h"
#include "MiiMotion.h"
#include "QuadDump.h"
#include "Toolbar.h"
#include "ToolbarBm.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace BiscottiWeb;

namespace {

Image standInFace()
{
    Image face;
    face.width = face.height = 128;
    face.rgba.assign(128 * 128 * 4, 0);
    for (int y = 0; y < 128; ++y) {
        for (int x = 0; x < 128; ++x) {
            float dx = (x - 64) / 51.0f;
            float dy = (y - 64) / 54.0f;
            uint8_t* px = &face.rgba[(y * 128 + x) * 4];
            if (dx * dx + dy * dy > 1)
                continue;
            bool hair = dy < -0.35f + 0.25f * std::fabs(dx);
            bool eye = std::fabs(dy + 0.05f) < 0.09f && std::fabs(std::fabs(dx) - 0.38f) < 0.12f;
            bool mouth = std::fabs(dy - 0.45f) < 0.05f && std::fabs(dx) < 0.22f;
            px[0] = hair ? 110 : eye ? 40 : mouth ? 170 : 240;
            px[1] = hair ? 70 : eye ? 30 : mouth ? 90 : 190;
            px[2] = hair ? 40 : eye ? 30 : mouth ? 90 : 150;
            px[3] = 255;
        }
    }
    face.serial = 1;
    return face;
}

void backdrop(std::vector<Quad>& quads)
{
    Quad quad;
    const float xs[4] = { 0, 854, 0, 854 };
    const float ys[4] = { 0, 0, 480, 480 };
    for (int corner = 0; corner < 4; ++corner) {
        quad.x[corner] = xs[corner];
        quad.y[corner] = ys[corner];
        for (int channel = 0; channel < 4; ++channel) {
            quad.color[corner][channel] = 0.97f;
            quad.white[channel] = 1;
        }
    }
    quads.push_back(quad);
}

// Writes the quads while the scenes whose text images they point at are still there.
int finish(const std::string& dir, std::vector<Quad>& quads)
{
    // A text pane with no text holds an empty picture, which the renderer can't read.
    std::erase_if(quads, [](const Quad& quad) { return quad.image && !quad.image->width; });
    if (!dumpQuads(dir, quads))
        return 1;
    printf("mii-render: %zu quads in %s/quads.txt\n", quads.size(), dir.c_str());
    return 0;
}

// The Mii at a frame of a step, drawn the way the shell draws it: MiiTransition's form on the toolbar or
// in the book. Frame 0 of hop is the tap, the book opens as it lands.
int motion(const std::string& dir, int argc, char** argv)
{
    if (argc < 6) {
        fprintf(stderr, "usage: mii-render OUT motion hop|open|idle|close|back FRAME COLOR [long]\n");
        return 2;
    }
    std::string step = argv[3];
    double frame = atof(argv[4]);
    int color = atoi(argv[5]);
    bool longWay = argc > 6 && std::string(argv[6]) == "long";
    // Real milliseconds at a frame count, from well after the app starts.
    auto at = [](double frames) { return 100000 + frames * 1000 / 60; };
    MiiTransition move;
    MiiForm form;
    bool book = step == "open" || step == "idle" || step == "close";
    double slow = longWay ? kMiiReadFirstFrames / kMiiReadFrames : 1;
    if (step == "hop")
        form = move.form(at(frame), at(0));
    else if (step == "open") {
        move.open(at(0), longWay);
        form = move.form(at(frame), 0);
    } else if (step == "idle") {
        move.open(at(0), longWay);
        form = move.form(at(kMiiReadFrames * slow + frame), 0);
    } else {
        move.open(at(0));
        move.close(at(1000));
        form = move.form(at(1000 + frame), 0);
        if (step == "back")
            form = move.form(at(1000 + kMiiCloseFrames + frame), 0);
    }
    Image face = standInFace();
    MiiBookStyle style { color, false };
    std::vector<Quad> quads;
    backdrop(quads);
    PanePoint toolbarAt = Scene(browser_ui::MainDrc::kLayout).origin(browser_ui::MainDrc::L_Toolbar, 427, 240);
    Scene toolbar(browser_ui::Toolbar::kLayout);
    PanePoint miiAt = toolbar.origin(browser_ui::Toolbar::N_AnimMii, toolbarAt.x, toolbarAt.y);
    if (!book) {
        toolbar.animate(browser_ui::Toolbar::Anim_FrameIn, 20);
        toolbar.emit(quads, toolbarAt.x, toolbarAt.y);
        emitMiiForm(quads, face, miiAt, form, &style);
        return finish(dir, quads);
    }
    namespace P = browser_ui::BookmarkPanel_01;
    namespace C = browser_ui::BookCover;
    bool opening = step != "close";
    float panelFrame = opening ? static_cast<float>(std::min(step == "open" ? frame : 90.0, 90.0)) : static_cast<float>(frame);
    Scene panel(P::kLayout);
    panel.animate(opening ? (longWay ? P::Anim_InFirst : P::Anim_In) : P::Anim_Out, panelFrame);
    if (Scene* cover = panel.part(P::L_BookCover))
        cover->animate(opening ? (longWay ? C::Anim_In_First : C::Anim_In) : C::Anim_OutNo, panelFrame);
    if (Scene* bar = panel.part(P::L_ToolbarBm)) {
        bar->animate(opening ? browser_ui::ToolbarBm::Anim_FrameIn : browser_ui::ToolbarBm::Anim_FrameOut, std::min(panelFrame, 20.0f));
        bar->setText(browser_ui::ToolbarBm::T_Quit, stockText("Bookmark_Toolbar_Back"));
    }
    panel.emit(quads, 427, 240);
    emitMiiForm(quads, face, miiAt, form, &style);
    return finish(dir, quads);
}

} // namespace

int main(int argc, char** argv)
{
    if (!loadStockMessages())
        return 0;
    if (argc < 4) {
        fprintf(stderr, "usage: mii-render OUT toolbar|book COLOR [none]\n");
        return 2;
    }
    std::string dir = argv[1];
    std::string place = argv[2];
    if (place == "motion")
        return motion(dir, argc, argv);
    int color = atoi(argv[3]);
    bool withBook = !(argc > 4 && std::string(argv[4]) == "none");
    Image face = standInFace();
    MiiBookStyle style { color, place == "book" };
    std::vector<Quad> quads;
    backdrop(quads);
    PanePoint toolbarAt = Scene(browser_ui::MainDrc::kLayout).origin(browser_ui::MainDrc::L_Toolbar, 427, 240);
    if (place == "toolbar") {
        Scene toolbar(browser_ui::Toolbar::kLayout);
        toolbar.animate(browser_ui::Toolbar::Anim_FrameIn, 20);
        toolbar.emit(quads, toolbarAt.x, toolbarAt.y);
        PanePoint at = toolbar.origin(browser_ui::Toolbar::N_AnimMii, toolbarAt.x, toolbarAt.y);
        emitMii(quads, face, at, MiiPlace::Toolbar, { }, withBook ? &style : nullptr);
        return finish(dir, quads);
    }
    {
        namespace P = browser_ui::BookmarkPanel_01;
        namespace C = browser_ui::BookCover;
        Scene panel(P::kLayout);
        panel.animate(P::Anim_In, 60);
        if (Scene* cover = panel.part(P::L_BookCover))
            cover->animate(C::Anim_In, 60);
        if (Scene* bar = panel.part(P::L_ToolbarBm)) {
            bar->animate(browser_ui::ToolbarBm::Anim_FrameIn, 20);
            bar->setText(browser_ui::ToolbarBm::T_Quit, stockText("Bookmark_Toolbar_Back"));
        }
        panel.emit(quads, 427, 240);
        Scene toolbar(browser_ui::Toolbar::kLayout);
        PanePoint at = toolbar.origin(browser_ui::Toolbar::N_AnimMii, toolbarAt.x, toolbarAt.y);
        emitMii(quads, face, at, MiiPlace::Book, { }, withBook ? &style : nullptr);
        return finish(dir, quads);
    }
}
