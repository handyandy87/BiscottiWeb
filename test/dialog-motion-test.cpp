// DialogMotion against DialogBase's tracks: the rot_x turns at the keys, and the panel's drawn height at
// frames of In, measured as its edge coverage down the middle column. The turn is a straight-on screen's
// cosine on the height, on top of the scale, which at these frames is under a pixel.
//   dialog-motion-test

#include "DialogBase.h"
#include "DialogMotion.h"
#include "Scene.h"

#include <cairo.h>
#include <cmath>
#include <cstdio>

using namespace BiscottiWeb;
namespace D = browser_ui::DialogBase;

static int failures = 0;

#define CHECK(x) \
    do { \
        if (!(x)) { \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); \
            ++failures; \
        } \
    } while (0)

static bool near(double a, double b, double within)
{
    return std::fabs(a - b) <= within;
}

// The panel, a white sheet over the whole screen, at a frame of In: its height in pixels down the middle
// column, the red there summed and divided by the red at the middle, which is a full row.
static double drawnHeight(DialogMotion& motion, double frame)
{
    constexpr int kWidth = 854;
    constexpr int kHeight = 480;
    cairo_t* panel = motion.panel();
    cairo_set_source_rgb(panel, 1, 1, 1);
    cairo_paint(panel);
    cairo_destroy(panel);
    cairo_destroy(motion.contents());
    motion.start(DialogMotion::Kind::In, 0);
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, kWidth, kHeight);
    cairo_t* cr = cairo_create(surface);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    motion.composite(cr, frame * 1000.0 / 60);
    cairo_destroy(cr);
    cairo_surface_flush(surface);
    const unsigned char* data = cairo_image_surface_get_data(surface);
    int stride = cairo_image_surface_get_stride(surface);
    double sum = 0;
    for (int y = 0; y < kHeight; ++y) {
        const uint32_t* row = reinterpret_cast<const uint32_t*>(data + y * stride);
        sum += (row[kWidth / 2] >> 16) & 0xff;
    }
    unsigned centerRed = (reinterpret_cast<const uint32_t*>(data + (kHeight / 2) * stride)[kWidth / 2] >> 16) & 0xff;
    cairo_surface_destroy(surface);
    return centerRed ? sum / centerRed : 0;
}

int main()
{
    Scene base(D::kLayout);
    base.reset();
    base.animate(D::Anim_In, 0);
    CHECK(near(base.rotationX(D::N_Base), -4.599f, 0.01));
    base.animate(D::Anim_In, 14);
    CHECK(near(base.rotationX(D::N_Base), 0, 0.001));
    base.reset();
    base.animate(D::Anim_OutYes, 5);
    CHECK(near(base.rotationX(D::N_Base), 0, 0.001));
    base.animate(D::Anim_OutYes, 24);
    CHECK(near(base.rotationX(D::N_Base), 5.4718f, 0.001));
    CHECK(near(base.rotationX(D::N_Contents), 3.2544f, 0.001));
    base.reset();
    base.animate(D::Anim_OutNo, 24);
    CHECK(near(base.rotationX(D::N_Base), 0, 0.001));

    DialogMotion motion(854, 480);
    for (int frame : { 3, 5 }) {
        base.reset();
        base.animate(D::Anim_In, static_cast<float>(frame));
        double scale = base.scaleX(D::N_Base);
        double tilted = 480 * scale * std::cos(base.rotationX(D::N_Base) * M_PI / 180);
        double flat = 480 * scale;
        double height = drawnHeight(motion, frame);
        std::printf("In frame %d: drawn %.2f px, tilted %.2f, flat %.2f\n", frame, height, tilted, flat);
        CHECK(near(height, tilted, 0.1));
        if (frame == 3)
            CHECK(!near(height, flat, 0.3));
    }

    // At rest, the end of In, it's a plain copy of the full height.
    CHECK(near(drawnHeight(motion, 24), 480, 0.01));

    std::printf("%s\n", failures ? "dialog-motion-test: failed" : "dialog-motion-test: ok");
    return failures ? 1 : 0;
}
