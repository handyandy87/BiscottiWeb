// Plays the stock state animations the shell plays, each from its first frame to its last on a Scene,
// and checks the frame counts and loop flags against the stock layouts', that each one changes what the
// layout draws, and that its last frame is the pose animate() takes at -1. Writes the table of stock
// state against ours to OUT/table.txt.
//   state-anims-check OUT
#include "Scene.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

// What a scene draws, as a number: every quad's corners and colors.
static double signature(Scene& scene)
{
    std::vector<Quad> quads;
    scene.emit(quads, 0, 0);
    double sum = quads.size();
    double weight = 1;
    for (const auto& quad : quads) {
        for (int corner = 0; corner < 4; ++corner) {
            weight += 0.37;
            sum += weight * (quad.x[corner] + 1.3 * quad.y[corner] + 0.01 * (quad.color[corner][0] + quad.color[corner][3]) + quad.u[corner] + quad.v[corner]);
        }
        // The tint a material mixes in, and a text's image, which holds its colors.
        sum += 0.7 * (quad.white[0] + quad.white[1] + quad.white[2] + quad.black[0] + quad.black[1] + quad.black[2]);
        if (quad.image && !quad.image->rgba.empty()) {
            for (size_t i = 0; i < quad.image->rgba.size(); i += 61)
                sum += 0.001 * quad.image->rgba[i];
        }
    }
    return sum;
}

struct Expect {
    const char* layout;
    const char* animation;
    int frames;
    bool loop;
    // Whether it changes what the layout draws between its first frame and its last, or at the last
    // frame against the layout at rest.
    bool moves;
    // What the shell plays it for.
    const char* when;
    // An animation of the same layout the shell has played first, which shows what this one moves.
    const char* setup { nullptr };
};

// The counts are the stock layouts' own, from ELEMENTS.md.
static const Expect kExpected[] = {
    { "TopBar", "Select", 2, false, true, "a corner button is touched" },
    { "TopBar", "Unselect", 4, false, true, "a touch lets go off a corner button" },
    { "TopBar", "Decide", 8, false, true, "a touch lets go on a corner button" },
    { "TopBar", "SelectPageInfo", 2, false, true, "page info touched" },
    { "TopBar", "UnselectPageInfo", 4, false, true, "page info let go off" },
    { "TopBar", "DecidePageInfo", 4, false, true, "page info used" },
    { "TopBar", "SelectUrl", 2, false, true, "the address field touched" },
    { "TopBar", "UnselectUrl", 4, false, true, "the address field let go off" },
    { "TopBar", "DecideUrl", 4, false, true, "the address field used" },
    { "Toolbar", "Select", 2, false, true, "a toolbar button is touched" },
    { "Toolbar", "Unselect", 4, false, true, "a touch lets go off a toolbar button" },
    { "Toolbar", "Decide", 8, false, true, "a touch lets go on a toolbar button" },
    { "Toolbar", "KeyDecide", 10, false, true, "a GamePad button presses a toolbar button" },
    { "Toolbar", "KeyInvalid", 10, false, true, "a GamePad button presses a toolbar button that can't act" },
    { "Toolbar", "TabOpen", 4, false, true, "the tab strip comes up" },
    { "Toolbar", "TabOpenDecide", 6, false, true, "the tab strip comes up from a touch on the tab button" },
    { "Toolbar", "TabClose", 4, false, true, "the tab strip goes" },
    { "Tab", "In", 15, false, true, "the tab strip comes up" },
    { "Tab", "Out", 8, false, true, "the tab strip goes" },
    { "BtnTab", "MaskIn", 15, false, false, "the tab strip comes up" },
    { "BtnTab", "MaskOut", 8, false, false, "the tab strip goes" },
    { "BtnTab", "SelectDelete", 2, false, true, "a tab's X is touched", "Active" },
    { "BtnTab", "UnselectDelete", 4, false, true, "a tab's X let go off", "Active" },
    { "BtnTab", "WaitLoadingIcon", 60, true, true, "a tab loads", "InLoadingIcon" },
    { "BtnTabAdd", "Select", 2, false, true, "the new tab button is touched" },
    { "BtnTabAdd", "Unselect", 4, false, true, "a touch lets go off the new tab button" },
    { "BtnTabAdd", "Decide", 8, false, true, "a touch lets go on the new tab button" },
    { "ProgBarTv", "In", 20, false, true, "a page starts loading" },
    { "ProgBarTv", "InProgress", 5, false, true, "a page starts loading" },
    { "ProgBarTv", "Out", 20, false, true, "a page stops loading" },
    { "ProgBarTv", "OutProgress", 5, false, true, "a page stops loading" },
    { "InformationBoard", "In", 10, false, true, "a notice comes up" },
    { "InformationBoard", "InText", 15, false, true, "a notice comes up" },
    { "InformationBoard", "Out", 10, false, true, "the notice goes" },
    { "InformationBoard", "OutText", 15, false, true, "the notice goes" },
    { "InformationBoard", "Wait", 230, true, true, "a notice is up" },
    { "ToolbarBm", "Decide", 8, false, true, "a touch lets go on the book's Back or Add button" },
    { "ToolbarBm", "Unselect", 4, false, true, "a touch lets go off the book's Back or Add button" },
    { "ToolbarBm", "KeyDecide", 10, false, true, "B or Y presses the book's Back button" },
    { "ToolbarIv", "DecideB", 8, false, true, "a touch lets go on an image viewer button, bar at the bottom" },
    { "ToolbarIv", "DecideT", 8, false, true, "a touch lets go on an image viewer button, bar at the top" },
    { "ToolbarIv", "UnselectB", 4, false, true, "a touch lets go off an image viewer button, bar at the bottom" },
    { "ToolbarIv", "UnselectT", 4, false, true, "a touch lets go off an image viewer button, bar at the top" },
    { "ToolbarIv", "FrameOutB", 12, false, true, "the image viewer closes, bar at the bottom" },
    { "ToolbarIv", "FrameOutT", 12, false, true, "the image viewer closes, bar at the top" },
    { "ToolbarIv", "KeyDecideB", 10, false, true, "B closes the image viewer" },
    { "LoadingIcon", "In", 20, false, true, "the image viewer opens" },
    { "LoadingIcon", "OutViewer", 20, false, true, "the image viewer's picture loaded" },
    { "Desk", "ZoomInLimited", 10, false, false, "zoom in at the closest zoom: the page grows to 1.05 and back" },
    { "Desk", "ZoomOutLimited", 10, false, false, "zoom out at the furthest zoom: the page shrinks to 0.95 and back" },
    { "Desk", "PrevLimited", 10, false, false, "B with nothing to go back to: the page gives and comes back" },
    { "BtnDialog_00", "Select", 2, false, true, "a finger lands on a dialog button" },
    { "BtnDialog_00", "Unselect", 4, false, true, "a finger slides off a dialog button" },
    { "BtnDialog_00", "Decide", 8, false, true, "a dialog button is used (only the first frame shows, the dialog goes)" },
    { "BtnScrollBar_01", "Select", 2, false, true, "a finger lands on Settings' scroll thumb" },
    { "BtnScrollBar_01", "Unselect", 2, false, true, "a finger lets go of Settings' scroll thumb" },
    { "BtnScrollBar_00", "Select", 2, false, true, "a finger lands on the select list's thumb" },
    { "BtnScrollBar_00", "Unselect", 2, false, true, "a finger lets go of the select list's thumb" },
    { "BtnBasic_00", "Select", 2, false, true, "a Settings button or a hold menu row is touched" },
    { "BtnBasic_00", "Unselect", 4, false, true, "a finger slides off a Settings button or hold menu row" },
    { "BtnBasic_00", "Decide", 8, false, true, "a Settings button or hold menu row is used" },
    { "BtnCheck_01", "Select", 2, false, true, "a search engine check is touched" },
    { "BtnCheck_01", "Unselect", 4, false, true, "a finger slides off a search engine check" },
    { "BtnCheck_01", "Decide", 8, false, true, "a search engine check is used" },
    { "BtnHelp", "Select", 2, false, true, "a '?' button is touched" },
    { "BtnHelp", "Unselect", 4, false, true, "a finger slides off a '?' button" },
    { "BtnHelp", "Decide", 8, false, true, "a '?' button is used" },
    { "BtnCornerLB", "Select", 2, false, true, "Settings' Back is touched" },
    { "BtnCornerLB", "Unselect", 4, false, true, "a finger slides off Settings' Back" },
    { "BtnCornerLB", "Decide", 8, false, true, "Settings' Back is used" },
    { "BtnCornerRB", "Select", 2, false, true, "Settings' Confirm is touched" },
    { "BtnCornerRB", "Unselect", 4, false, true, "a finger slides off Settings' Confirm" },
    { "BtnCornerRB", "Decide", 8, false, true, "Settings' Confirm is used" },
    { "WdwCheck", "Select", 2, false, true, "a proxy check box is touched" },
    { "WdwCheck", "Unselect", 4, false, true, "a finger slides off a proxy check box" },
    { "WdwTextProxy", "Select", 2, false, true, "a proxy field is touched" },
    { "WdwTextProxy", "Unselect", 4, false, true, "a finger slides off a proxy field" },
    { "BtnBm", "Select", 2, false, true, "a bookmark is touched" },
    { "BtnBm", "Unselect", 4, false, true, "a finger slides off a bookmark" },
    { "BtnBm", "Decide", 8, false, true, "a bookmark is used" },
    { "BtnBm", "EditSelect", 2, false, true, "a bookmark's edit button is touched" },
    { "BtnBm", "EditUnselect", 4, false, true, "a finger slides off a bookmark's edit button" },
    { "BtnBm", "EditDecide", 8, false, true, "a bookmark's edit button is used" },
    { "StartPage", "Select", 2, false, true, "the book's Start Page button is touched" },
    { "StartPage", "Unselect", 4, false, true, "a finger slides off the book's Start Page button" },
    { "StartPage", "Decide", 8, false, true, "the book's Start Page button is used" },
    { "BtnDeleteBm", "Select", 2, false, true, "the edit dialog's Delete Bookmark is touched" },
    { "BtnDeleteBm", "Unselect", 4, false, true, "a finger slides off Delete Bookmark" },
    { "BtnDeleteBm", "Decide", 8, false, true, "Delete Bookmark is used" },
    { "WdwText1Line", "Select", 2, false, true, "the edit dialog's address field is touched" },
    { "WdwText1Line", "Unselect", 4, false, true, "a finger slides off the address field" },
    { "WdwText2Line", "Select", 2, false, true, "the edit dialog's title field is touched" },
    { "WdwText2Line", "Unselect", 4, false, true, "a finger slides off the title field" },
    { "BtnDropdownList", "Select", 2, false, true, "a select list's row is touched" },
    { "BtnDropdownList", "Unselect", 4, false, true, "a finger slides off a select list's row" },
    { "BtnDropdownList", "Decide", 8, false, true, "a select list's row is picked" },
    { "ToolbarRs", "Select", 2, false, true, "Copy, Search, Previous or Next is touched" },
    { "ToolbarRs", "Unselect", 4, false, true, "a finger slides off Copy, Search, Previous or Next" },
    { "ToolbarRs", "Decide", 8, false, true, "Copy, Search, Previous or Next is used" },
    { "BookPageL", "Invalid", 1, false, true, "the book is open: its empty slots dim to 90" },
    { "BookPageL", "Valid", 1, false, true, "a bookmark is lifted: the empty slots come up to 255" },
    { "BookPageR", "Invalid", 1, false, true, "the book is open: its empty slots dim to 90" },
    { "BookPageR", "Valid", 1, false, true, "a bookmark is lifted: the empty slots come up to 255" },
};

int main(int argc, char** argv)
{
    std::string out = argc > 1 ? argv[1] : ".";
    FILE* table = std::fopen((out + "/table.txt").c_str(), "w");
    CHECK(table);
    if (table)
        std::fprintf(table, "%-18s %-18s %6s %5s  %s\n", "layout", "animation", "frames", "loop", "played when");
    for (const auto& want : kExpected) {
        const browser_ui::Layout* layout = findLayout(want.layout);
        CHECK(layout);
        if (!layout)
            continue;
        int found = -1;
        for (int a = 0; a < layout->animationCount; ++a) {
            if (!std::strcmp(layout->animations[a].name, want.animation))
                found = a;
        }
        if (found < 0) {
            std::printf("no %s %s\n", want.layout, want.animation);
            ++failures;
            continue;
        }
        const auto& animation = layout->animations[found];
        CHECK(animation.frames == want.frames);
        CHECK(animation.loop == want.loop);
        Scene scene(*layout);
        // Text panes draw once they have a line.
        for (int pane = 0; pane < layout->paneCount; ++pane)
            scene.setText(pane, "Mm");
        int setup = -1;
        for (int a = 0; want.setup && a < layout->animationCount; ++a) {
            if (!std::strcmp(layout->animations[a].name, want.setup))
                setup = a;
        }
        auto pose = [&](float frame) {
            scene.reset();
            if (setup >= 0)
                scene.animate(setup);
            scene.animate(found, frame);
            return signature(scene);
        };
        // Every whole frame plays without leaving a pose that doesn't draw, and the last is animate(-1).
        double first = pose(0);
        bool changes = false;
        double last = first;
        for (int frame = 0; frame <= animation.frames; ++frame) {
            last = pose(static_cast<float>(frame));
            CHECK(std::isfinite(last));
            changes = changes || std::fabs(last - first) > 1e-6;
        }
        pose(-1);
        CHECK(std::fabs(signature(scene) - last) < 1e-6);
        if (want.moves && !changes) {
            std::printf("%s %s draws the same at every frame\n", want.layout, want.animation);
            ++failures;
        }
        if (table)
            std::fprintf(table, "%-18s %-18s %6d %5s  %s\n", want.layout, want.animation, animation.frames, animation.loop ? "repeats" : "once", want.when);
    }
    // A dialog button's face, shadow and label scale together: 1 to 1.1 over Select, 1.1 to 1 over
    // Unselect, and Decide goes 1.1, 0.97 at its middle, 1. The dialog draws its buttons with cairo and
    // takes this scale from the layout.
    if (const browser_ui::Layout* button = findLayout("BtnDialog_00")) {
        int face = -1;
        for (int pane = 0; pane < button->paneCount; ++pane) {
            if (!std::strcmp(button->panes[pane].name, "W_Btn"))
                face = pane;
        }
        CHECK(face >= 0);
        auto scaleAt = [&](const char* name, float frame) {
            Scene scene(*button);
            for (int a = 0; a < button->animationCount; ++a) {
                if (!std::strcmp(button->animations[a].name, name))
                    scene.animate(a, frame);
            }
            return scene.scaleX(face);
        };
        struct Step {
            const char* name;
            float frame;
            float scale;
        };
        for (Step step : { Step { "Select", 0, 1.0f }, { "Select", 2, 1.1f }, { "Select", -1, 1.1f }, { "Unselect", 0, 1.1f }, { "Unselect", 4, 1.0f },
                 { "Decide", 0, 1.1f }, { "Decide", 4, 0.97f }, { "Decide", 8, 1.0f } }) {
            float scale = scaleAt(step.name, step.frame);
            if (face >= 0 && std::fabs(scale - step.scale) > 0.002f) {
                std::printf("BtnDialog_00 %s at frame %.0f scales the face %.3f, wanted %.3f\n", step.name, step.frame, scale, step.scale);
                ++failures;
            }
        }
    }
    // The Desk draws nothing of its own: the page's bounce is its canvas's scale, 1.05 at the middle of
    // ZoomInLimited and 0.95 of ZoomOutLimited, and back to 1 at the ends.
    if (const browser_ui::Layout* desk = findLayout("Desk")) {
        int canvas = -1;
        for (int pane = 0; pane < desk->paneCount; ++pane) {
            if (!std::strcmp(desk->panes[pane].name, "L_Canvas"))
                canvas = pane;
        }
        CHECK(canvas >= 0);
        for (const char* name : { "ZoomInLimited", "ZoomOutLimited" }) {
            int animation = -1;
            for (int a = 0; a < desk->animationCount; ++a) {
                if (!std::strcmp(desk->animations[a].name, name))
                    animation = a;
            }
            CHECK(animation >= 0);
            if (animation < 0 || canvas < 0)
                continue;
            Scene scene(*desk);
            constexpr PanePoint kBig { 0, 0, 100, 100 };
            float rest = static_cast<float>(scene.paneRect(canvas, kBig).width);
            float peak = std::strcmp(name, "ZoomInLimited") ? 0.95f : 1.05f;
            for (auto [frame, want] : { std::pair<float, float> { 0, 1 }, { 5, peak }, { 10, 1 } }) {
                scene.reset();
                scene.animate(animation, frame);
                float scale = scene.paneRect(canvas, kBig).width / rest;
                if (std::fabs(scale - want) > 0.003f) {
                    std::printf("Desk %s at frame %.0f scales the canvas %.3f, wanted %.3f\n", name, frame, scale, want);
                    ++failures;
                }
            }
        }
    }
    // PrevLimited moves the canvas between its ends and comes back to rest.
    if (const browser_ui::Layout* desk = findLayout("Desk")) {
        int canvas = -1;
        int animation = -1;
        for (int pane = 0; pane < desk->paneCount; ++pane) {
            if (!std::strcmp(desk->panes[pane].name, "L_Canvas"))
                canvas = pane;
        }
        for (int a = 0; a < desk->animationCount; ++a) {
            if (!std::strcmp(desk->animations[a].name, "PrevLimited"))
                animation = a;
        }
        CHECK(canvas >= 0 && animation >= 0);
        if (canvas >= 0 && animation >= 0) {
            Scene scene(*desk);
            constexpr PanePoint kBig { 0, 0, 100, 100 };
            float rest = static_cast<float>(scene.paneRect(canvas, kBig).width);
            float furthest = 0;
            for (float frame = 0; frame <= 10; frame += 1) {
                scene.reset();
                scene.animate(animation, frame);
                float scale = scene.paneRect(canvas, kBig).width / rest;
                furthest = std::max(furthest, std::fabs(scale - 1));
                if ((frame == 0 || frame == 10) && std::fabs(scale - 1) > 0.003f) {
                    std::printf("Desk PrevLimited at frame %.0f scales the canvas %.3f, wanted 1\n", frame, scale);
                    ++failures;
                }
            }
            std::printf("state-anims-check: PrevLimited moves the canvas's width by %.3f at most\n", furthest);
            CHECK(furthest > 0.005f);
        }
    }
    if (table)
        std::fclose(table);
    if (failures) {
        std::printf("%d failed\n", failures);
        return 1;
    }
    std::printf("state-anims-check: ok\n");
    return 0;
}
