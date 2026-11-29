// deskPose against the Desk layout's own tracks: alpha and scale at the ends and middle of each
// fade. With a folder it also writes page-fade-strip.png there, the page every 3 frames of Back's
// two fades, drawn over black the way the screen's blend does it: the GamePad's page on the top row and
// the TV's, which scales the same way, under it.

#include "PageFade.h"

#include <cairo.h>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <string>

using namespace BiscottiWeb;
namespace D = browser_ui::Desk;

static int failures = 0;

#define CHECK(x) \
    do { \
        if (!(x)) { \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); \
            ++failures; \
        } \
    } while (0)

static bool near(float a, float b, float within = 0.01f)
{
    return std::fabs(a - b) <= within;
}

static void strip(Scene& desk, const std::string& folder)
{
    constexpr int kCell = 120;
    constexpr int kSteps = 11;
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, kCell * kSteps, kCell * 2);
    cairo_t* cr = cairo_create(surface);
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_paint(cr);
    for (int step = 0; step < kSteps; ++step) {
        bool in = step > 5;
        float frame = static_cast<float>((in ? step - 6 : step) * 3);
        DeskPose pose = deskPose(desk, in ? D::Anim_PrevFadeIn : D::Anim_PrevFadeOut, frame);
        double size = 80 * pose.scale;
        double x = step * kCell + (kCell - size) / 2;
        double y = (kCell - size) / 2;
        cairo_rectangle(cr, x, y, size, size);
        cairo_set_source_rgba(cr, 1, 1, 1, pose.alpha);
        cairo_fill(cr);
        cairo_rectangle(cr, x, y + size / 3, size, size / 6);
        cairo_set_source_rgba(cr, 0.2, 0.4, 0.9, pose.alpha);
        cairo_fill(cr);
        // The TV's page is 16:9 and shares the pose.
        PageBox tv = scaleAbout({ 0, 0, 100, 56 }, pose.scale);
        double tvX = step * kCell + (kCell - 100) / 2.0 + tv.x;
        double tvY = kCell + (kCell - 56) / 2.0 + tv.y;
        cairo_rectangle(cr, tvX, tvY, tv.width, tv.height);
        cairo_set_source_rgba(cr, 1, 1, 1, pose.alpha);
        cairo_fill(cr);
        cairo_rectangle(cr, tvX, tvY + tv.height / 3.0, tv.width, tv.height / 6.0);
        cairo_set_source_rgba(cr, 0.2, 0.4, 0.9, pose.alpha);
        cairo_fill(cr);
    }
    cairo_destroy(cr);
    std::string path = folder + "/page-fade-strip.png";
    cairo_surface_write_to_png(surface, path.c_str());
    cairo_surface_destroy(surface);
    std::printf("wrote %s\n", path.c_str());
}

int main(int argc, char** argv)
{
    Scene desk(D::kLayout);

    DeskPose pose = deskPose(desk, D::Anim_In, 0);
    CHECK(near(pose.alpha, 0) && near(pose.scale, 1));
    pose = deskPose(desk, D::Anim_In, 20);
    CHECK(near(pose.alpha, 1));
    float last = 0;
    for (int frame = 0; frame <= 20; ++frame) {
        pose = deskPose(desk, D::Anim_In, static_cast<float>(frame));
        CHECK(pose.alpha >= last - 0.001f);
        last = pose.alpha;
    }
    CHECK(near(deskPose(desk, D::Anim_Out, 0).alpha, 1));
    CHECK(near(deskPose(desk, D::Anim_Out, 20).alpha, 0));

    pose = deskPose(desk, D::Anim_PrevFadeOut, 0);
    CHECK(near(pose.alpha, 1) && near(pose.scale, 1));
    pose = deskPose(desk, D::Anim_PrevFadeOut, 15);
    CHECK(near(pose.alpha, 0) && near(pose.scale, 0.8f));
    pose = deskPose(desk, D::Anim_PrevFadeIn, 0);
    CHECK(near(pose.alpha, 0) && near(pose.scale, 1.2f));
    pose = deskPose(desk, D::Anim_PrevFadeIn, 15);
    CHECK(near(pose.alpha, 1) && near(pose.scale, 1));
    pose = deskPose(desk, D::Anim_NextFadeOut, 15);
    CHECK(near(pose.alpha, 0) && near(pose.scale, 1.2f));
    pose = deskPose(desk, D::Anim_NextFadeIn, 0);
    CHECK(near(pose.alpha, 0) && near(pose.scale, 0.8f));
    pose = deskPose(desk, D::Anim_NextFadeOut, 7.5f);
    CHECK(pose.alpha > 0.2f && pose.alpha < 0.8f);

    // Past the end holds the last frame.
    CHECK(near(deskPose(desk, D::Anim_PrevFadeOut, 40).alpha, 0));
    // The bounces leave the alpha alone.
    CHECK(near(deskPose(desk, D::Anim_PrevLimited, 5).alpha, 1));
    CHECK(near(deskPose(desk, D::Anim_ZoomInLimited, 5).alpha, 1));

    // The TV's page takes the same scale about its middle: a 1280x720 screen at the ends of Back's two fades.
    constexpr PageBox kTv { 0, 0, 1280, 720 };
    PageBox rest = scaleAbout(kTv, 1);
    CHECK(rest.x == 0 && rest.y == 0 && rest.width == 1280 && rest.height == 720);
    PageBox out = scaleAbout(kTv, deskPose(desk, D::Anim_PrevFadeOut, 15).scale);
    CHECK(out.width == 1024 && out.height == 576 && out.x == 128 && out.y == 72);
    PageBox in = scaleAbout(kTv, deskPose(desk, D::Anim_PrevFadeIn, 0).scale);
    CHECK(in.width == 1536 && in.height == 864 && in.x == -128 && in.y == -72);
    // The middle stays put to a pixel at every frame of the pair, and the size shrinks through each fade.
    int lastWidth = 1281;
    for (int frame = 0; frame <= 15; ++frame) {
        PageBox box = scaleAbout(kTv, deskPose(desk, D::Anim_PrevFadeOut, static_cast<float>(frame)).scale);
        CHECK(std::abs(box.x * 2 + box.width - 1280) <= 1 && std::abs(box.y * 2 + box.height - 720) <= 1);
        CHECK(box.width <= lastWidth);
        lastWidth = box.width;
    }
    lastWidth = 1537;
    for (int frame = 0; frame <= 15; ++frame) {
        PageBox box = scaleAbout(kTv, deskPose(desk, D::Anim_PrevFadeIn, static_cast<float>(frame)).scale);
        CHECK(box.width <= lastWidth);
        lastWidth = box.width;
    }
    CHECK(lastWidth == 1280);

    if (argc > 1)
        strip(desk, argv[1]);
    std::printf("%s\n", failures ? "page-fade-test: failed" : "page-fade-test: ok");
    return failures ? 1 : 0;
}
