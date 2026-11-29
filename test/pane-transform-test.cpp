// Mac checks of PaneTransform.h and the generated layouts it works on: a turn about z is the one
// the layouts always had, a turn about x or y squeezes the pane's axis and mirrors it past 90
// degrees, children turn with their parent, and the stock layouts carry the turns and the
// magnified panes the book and the dialog buttons need.
#include "BookCover.h"
#include "BtnDialog_00.h"
#include "DTextBtn.h"
#include "PaneTransform.h"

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

static bool near(float a, float b)
{
    return a > b - 0.001f && a < b + 0.001f;
}

int main()
{
    Basis root;

    // No turn, just a scale and a position.
    Basis flat = composeBasis(root, 10, 20, 0, 0, 0, 2, 3);
    CHECK(near(flat.a, 2) && near(flat.b, 0) && near(flat.c, 0) && near(flat.d, 3));
    CHECK(near(flat.tx, 10) && near(flat.ty, 20));

    // A turn about z goes counterclockwise on the screen: the x axis rises.
    Basis z = composeBasis(root, 0, 0, 0, 0, 90, 1, 1);
    CHECK(near(z.a, 0) && near(z.b, -1) && near(z.c, 1) && near(z.d, 0));

    // A turn about x squeezes y by cos, to nothing at 90 degrees and mirrored past it, and the
    // bottom edge comes toward the viewer when the top goes away.
    Basis x = composeBasis(root, 0, 0, -45, 0, 0, 1, 1);
    CHECK(near(x.a, 1) && near(x.d, 0.70711f) && near(x.cz, 0.70711f));
    CHECK(near(composeBasis(root, 0, 0, 90, 0, 0, 1, 1).d, 0));
    CHECK(near(composeBasis(root, 0, 0, 180, 0, 0, 1, 1).d, -1));

    // The same for y across x.
    Basis y = composeBasis(root, 0, 0, 0, -180, 0, 1, 1);
    CHECK(near(y.a, -1) && near(y.d, 1));
    CHECK(near(composeBasis(root, 0, 0, 0, 60, 0, 1, 1).a, 0.5f));

    // Turns about different axes order x first, then y, then z.
    Basis xyz = composeBasis(root, 0, 0, 90, 90, 90, 1, 1);
    Basis steps = composeBasis(composeBasis(composeBasis(root, 0, 0, 90, 0, 0, 1, 1), 0, 0, 0, 90, 0, 1, 1), 0, 0, 0, 0, 90, 1, 1);
    CHECK(!near(xyz.a, steps.a) || !near(xyz.b, steps.b) || !near(xyz.c, steps.c) || !near(xyz.d, steps.d));

    // A child turns with its parent: edge on at 90 degrees about y, a child 100 px along x lands
    // on the parent's own point, and one at 60 degrees lands half as far.
    Basis edge = composeBasis(root, 5, 0, 0, 90, 0, 1, 1);
    CHECK(near(composeBasis(edge, 100, 0, 0, 0, 0, 1, 1).tx, 5));
    Basis sixty = composeBasis(root, 0, 0, 0, 60, 0, 1, 1);
    CHECK(near(composeBasis(sixty, 100, 0, 0, 0, 0, 1, 1).tx, 50));
    // A child turned about x under a parent turned about y keeps the z the parent gave its axes.
    Basis both = composeBasis(sixty, 0, 0, -45, 0, 0, 1, 1);
    CHECK(near(both.a, 0.5f) && near(both.d, 0.70711f));

    // The bookmark book on the stock layout: Null_00 tips back 45 degrees to 0 over the first
    // 18 frames of In, and L_BookCoverL starts turned 180 about y with BookCover_00 turning 0 to
    // -180 over In_First frames 25 to 61.
    const browser_ui::Layout& book = browser_ui::BookCover::kLayout;
    CHECK(near(book.panes[browser_ui::BookCover::L_BookCoverL].rotY, 180));
    CHECK(near(book.panes[browser_ui::BookCover::Null_00].rotX, 0));
    int found = 0;
    for (int animation = 0; animation < book.animationCount; ++animation) {
        const auto& named = book.animations[animation];
        for (int index = 0; index < named.trackCount; ++index) {
            const auto& track = book.tracks[named.firstTrack + index];
            if (track.pane == browser_ui::BookCover::Null_00 && track.prop == browser_ui::Prop::RotX && track.keyCount == 2
                && near(book.keys[track.firstKey].value, -45) && near(book.keys[track.firstKey + 1].value, 0)
                && near(book.keys[track.firstKey + 1].frame, 18))
                ++found;
            if (track.pane == browser_ui::BookCover::BookCover_00 && track.prop == browser_ui::Prop::RotY && track.keyCount == 4
                && near(book.keys[track.firstKey + 3].value, -180) && near(book.keys[track.firstKey + 3].frame, 61))
                ++found;
        }
    }
    CHECK(found == 2);

    // The one-button dialog's button part is stretched 1.2 across and 0.81 down. Its window and
    // touch box are resized and its label is left alone.
    const browser_ui::Layout& dialog = browser_ui::DTextBtn::kLayout;
    const auto& part = dialog.panes[browser_ui::DTextBtn::L_BtnDialog];
    CHECK(near(part.magnifyX, 1.2f) && near(part.magnifyY, 0.81f));
    const browser_ui::Layout& button = browser_ui::BtnDialog_00::kLayout;
    CHECK(button.panes[browser_ui::BtnDialog_00::W_Btn].magnified);
    CHECK(button.panes[browser_ui::BtnDialog_00::B_BtnDialog].magnified);
    CHECK(!button.panes[browser_ui::BtnDialog_00::T_BtnDialog].magnified);
    CHECK(!button.panes[browser_ui::BtnDialog_00::RootPane].magnified);
    // Its 322 px touch box comes out 386.4 across, and its window 432 by 97.2.
    CHECK(near(magnified(button.panes[browser_ui::BtnDialog_00::B_BtnDialog].width, true, part.magnifyX), 386.4f));
    CHECK(near(magnified(button.panes[browser_ui::BtnDialog_00::W_Btn].height, true, part.magnifyY), 97.2f));
    CHECK(near(magnified(30, false, 0.81f), 30));

    if (failures)
        return 1;
    std::printf("pane-transform-test: ok\n");
    return 0;
}
