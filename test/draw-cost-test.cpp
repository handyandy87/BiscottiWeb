// What the GamePad screens cost to draw, counted in the texts drawn into images and the scenes
// emitted: History's scroll steps, a scale animation's text, and a scene's quads kept between
// frames. Needs MacPorts' cairo.
//   draw-cost-test
#include "StockMessages.h"

#include "BookCover.h"
#include "BookmarkPanel_01.h"
#include "BtnBasic_00.h"
#include "HistoryScreen.h"
#include "Scene.h"
#include "SceneQuads.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                         \
        }                                                                       \
    } while (0)

namespace {

constexpr double kSettled = 100000;

HistoryView listView(float scroll)
{
    static std::shared_ptr<const std::vector<HistoryRow>> rows;
    if (!rows) {
        std::vector<HistoryRow> list;
        for (int index = 0; index < 60; ++index) {
            HistoryRow row;
            row.label = "Page number " + std::to_string(index) + " with a title long enough to need its own image";
            row.url = "https://example.com/" + std::to_string(index) + "/some/path";
            list.push_back(row);
        }
        rows = std::make_shared<const std::vector<HistoryRow>>(std::move(list));
    }
    HistoryView view;
    view.open = true;
    view.rows = rows;
    view.scroll = scroll;
    return view;
}

unsigned long rastersFor(HistoryScreen& screen, float scroll)
{
    unsigned long before = Scene::textRasters();
    screen.pose(listView(scroll), kSettled);
    std::vector<Quad> quads;
    screen.emit(quads);
    return Scene::textRasters() - before;
}

void historyScroll()
{
    HistoryScreen screen;
    unsigned long first = rastersFor(screen, 0);
    CHECK(first > 8);
    // A step of one row brings one row in, a title and an address, and no row that stays gets drawn again.
    unsigned long worst = 0;
    unsigned long total = 0;
    for (float scroll = 70; scroll <= 630; scroll += 70) {
        unsigned long step = rastersFor(screen, scroll);
        worst = std::max(worst, step);
        total += step;
    }
    std::printf("history: first frame %lu texts, eight one row steps %lu in all, %lu at most\n", first, total, worst);
    CHECK(worst <= 4);
    // A few pixels further moves no row off or on.
    CHECK(rastersFor(screen, 635) == 0);
    // And a row back up, where the rows left are the ones the pool still has.
    unsigned long back = rastersFor(screen, 560);
    std::printf("history: a row step back %lu\n", back);
    CHECK(back <= 4);
}

// The book's panel on its first opening, its title drawn through the 80 frames the cover scales over.
unsigned long openingRasters(bool hold)
{
    namespace P = browser_ui::BookmarkPanel_01;
    namespace C = browser_ui::BookCover;
    Scene::setTextHoldEnabled(hold);
    Scene panel(P::kLayout);
    unsigned long before = Scene::textRasters();
    for (int frame = 0; frame <= 80; ++frame) {
        panel.reset();
        panel.animate(P::Anim_InFirst, static_cast<float>(frame));
        panel.setText(P::T_Title, stockText("Bookmark_Title", { "Mika" }));
        panel.setTextSize(P::T_Title, 0.5f);
        if (Scene* cover = panel.part(P::L_BookCover))
            cover->animate(C::Anim_In_First, static_cast<float>(frame));
        std::vector<Quad> quads;
        Scene::TextHold hold(frame < 80);
        panel.emit(quads, panel.layout().width / 2, panel.layout().height / 2);
    }
    Scene::setTextHoldEnabled(true);
    return Scene::textRasters() - before;
}

void scaleAnimation()
{
    unsigned long held = openingRasters(true);
    unsigned long plain = openingRasters(false);
    std::printf("book opening: %lu texts held, %lu drawn again as it scales\n", held, plain);
    CHECK(held < plain);
}

void keptQuads()
{
    namespace B = browser_ui::BtnBasic_00;
    Scene scene(B::kLayout);
    scene.reset();
    scene.setText(B::T_BtnBasic_00, "Kept");
    SceneQuads kept;
    std::vector<Quad> direct;
    scene.emit(direct, 100, 100);
    for (int frame = 0; frame < 60; ++frame) {
        std::vector<Quad> quads;
        kept.emit(quads, scene, 100, 100);
        CHECK(quads.size() == direct.size());
        CHECK(quads.empty() || !memcmp(&quads[0], &direct[0], sizeof(Quad)) || quads[0].image == direct[0].image);
    }
    std::printf("kept quads: 60 frames, %lu builds\n", kept.builds());
    CHECK(kept.builds() == 1);
    kept.stale();
    std::vector<Quad> quads;
    kept.emit(quads, scene, 100, 100);
    CHECK(kept.builds() == 2);
    kept.emit(quads, scene, 120, 100);
    CHECK(kept.builds() == 3);
    kept.setKept(false);
    for (int frame = 0; frame < 5; ++frame)
        kept.emit(quads, scene, 120, 100);
    CHECK(kept.builds() == 3);
}

} // namespace

int main()
{
    if (!loadStockMessages())
        return 0;
    historyScroll();
    scaleAnimation();
    keptQuads();
    if (failures) {
        std::printf("draw-cost-test: %d failed\n", failures);
        return 1;
    }
    std::printf("draw-cost-test: ok\n");
    return 0;
}
