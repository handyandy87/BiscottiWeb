// Mac checks of LongPress.h and HoldMenuModel.h: when a held touch becomes a long press, which
// entries a press gets, where the rows sit, and what the cursor, A, B and touches pick.
#include "StockMessages.h"

#include "../src/HoldMenuModel.h"
#include "../src/LongPress.h"

#include <cstdio>
#include <cstring>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

static void longPress()
{
    LongPress press;
    CHECK(!press.fire(1000));
    press.down(200, 150, 1000);
    // 500 ms is a tap and 550 ms a hold on the stock applet; the hold time sits between.
    CHECK(!press.fire(1000 + 500));
    CHECK(!press.fire(1000 + 524));
    CHECK(press.fire(1000 + 525));
    // Once a touch.
    CHECK(!press.fire(1000 + 600));
    CHECK(press.fired());
    CHECK(press.x() == 200 && press.y() == 150);

    // Wobbling within 13 px on either axis still fires (12 holds on the stock applet, 14 cancels).
    press.down(200, 150, 2000);
    CHECK(!press.fired());
    press.move(213, 137);
    CHECK(press.fire(2525));

    // Past the slop it's a drag, and coming back doesn't make it a press again.
    press.down(200, 150, 3000);
    press.move(214, 150);
    press.move(200, 150);
    CHECK(!press.fire(3600));
    CHECK(!press.fired());

    // Lifted before the hold time, nothing.
    press.down(200, 150, 4000);
    press.up();
    CHECK(!press.fire(4600));
    CHECK(!press.fired());

    LongPress quick(100, 2);
    quick.down(0, 0, 0);
    quick.move(3, 0);
    CHECK(!quick.fire(200));
}

static void entries()
{
    // Always three rows in the stock order, dimmed when they don't fit what was held.
    auto items = menuItems({ true, false, false }, true, true);
    CHECK(items.size() == 3);
    CHECK(items[0].entry == MenuEntry::NewTab && items[1].entry == MenuEntry::ImagePreview && items[2].entry == MenuEntry::PlayInline);
    CHECK(items[0].enabled && !items[1].enabled && !items[2].enabled);
    // A linked image lights rows 1 and 2.
    items = menuItems({ true, true, false }, true, true);
    CHECK(items.size() == 3 && items[0].enabled && items[1].enabled && !items[2].enabled);
    // A plain image only row 2, a video poster only row 3.
    items = menuItems({ false, true, false }, true, true);
    CHECK(items.size() == 3 && !items[0].enabled && items[1].enabled && !items[2].enabled);
    items = menuItems({ false, false, true }, true, true);
    CHECK(items.size() == 3 && !items[0].enabled && !items[1].enabled && items[2].enabled);
    // No viewer, no preview. Every tab in use, the new tab row is dimmed.
    items = menuItems({ true, true, false }, false, false);
    CHECK(items.size() == 3 && !items[0].enabled && !items[1].enabled);
    // Plain text has no menu.
    CHECK(menuItems({ }, true, true).empty());
    CHECK(menuText(MenuEntry::PlayInline) == stockText("ContextMenu_PlayInline"));
}

static void layout()
{
    ContextMenu menu;
    menu.open({ { MenuEntry::NewTab }, { MenuEntry::ImagePreview }, { MenuEntry::PlayInline } });
    // Three rows: the layout's L_BtnMenu_00 to _02 at 170, 240 and 310.
    CHECK(menu.rowY(0) == 170 && menu.rowY(1) == 240 && menu.rowY(2) == 310);
    auto window = menu.window();
    // B_Window is 375x294 for three rows.
    CHECK(window.width == 375 && window.height == 294);
    CHECK(menu.rowAt(427, 170) == 0);
    CHECK(menu.rowAt(427, 310) == 2);
    CHECK(menu.rowAt(427, 205) == -1);
    CHECK(menu.rowAt(240, 240) == -1);
    menu.open({ { MenuEntry::NewTab }, { MenuEntry::ImagePreview } });
    CHECK(menu.rowY(0) == 205 && menu.rowY(1) == 275);
}

static void picking()
{
    ContextMenu menu;
    // The cursor starts on the first row that can be picked and skips the others.
    menu.open({ { MenuEntry::NewTab, false }, { MenuEntry::ImagePreview } });
    CHECK(menu.cursor() == 1);
    menu.move(-1);
    CHECK(menu.cursor() == 1);
    CHECK(menu.press(true, false) == ContextMenu::Pick::Chosen);
    CHECK(menu.chosen() == MenuEntry::ImagePreview);
    CHECK(!menu.isOpen());

    menu.open({ { MenuEntry::NewTab }, { MenuEntry::PlayInline } });
    menu.move(1);
    CHECK(menu.cursor() == 1);
    menu.move(1);
    CHECK(menu.cursor() == 1);
    CHECK(menu.press(false, false) == ContextMenu::Pick::None);
    CHECK(menu.press(false, true) == ContextMenu::Pick::Closed);
    CHECK(!menu.isOpen());

    // A touch picks the row it went down and came up on.
    menu.open({ { MenuEntry::NewTab }, { MenuEntry::PlayInline } });
    menu.touchDown(427, 205);
    CHECK(menu.pressed() == 0);
    CHECK(menu.touchUp(427, 275) == ContextMenu::Pick::None);
    CHECK(menu.isOpen());
    menu.touchDown(427, 275);
    CHECK(menu.touchUp(430, 280) == ContextMenu::Pick::Chosen);
    CHECK(menu.chosen() == MenuEntry::PlayInline);

    // A row shows held while the finger is on it, and not once it slides off.
    menu.open({ { MenuEntry::NewTab }, { MenuEntry::PlayInline } });
    menu.touchDown(427, 205);
    CHECK(menu.held() == 0);
    menu.touchMove(427, 275);
    CHECK(menu.held() == -1);
    CHECK(menu.pressed() == 0);
    menu.touchMove(430, 207);
    CHECK(menu.held() == 0);
    menu.touchUp(430, 207);
    CHECK(menu.held() == -1);

    // A row's touch box is 315 wide, so a touch 160 px off the middle misses it.
    menu.open({ { MenuEntry::NewTab } });
    menu.touchDown(427 - 160, 240);
    CHECK(menu.pressed() < 0);
    menu.touchDown(427 - 155, 240);
    CHECK(menu.pressed() == 0);
    CHECK(menu.touchUp(427 - 155, 240) == ContextMenu::Pick::Chosen);

    // Down and up outside the window closes it, inside it between rows does nothing.
    menu.open({ { MenuEntry::NewTab } });
    menu.touchDown(427, 240 - 40);
    CHECK(menu.touchUp(427, 240 - 40) == ContextMenu::Pick::None);
    menu.touchDown(20, 20);
    CHECK(menu.touchUp(30, 460) == ContextMenu::Pick::Closed);
    CHECK(!menu.isOpen());

    // A row that can't be picked stays put under a touch.
    menu.open({ { MenuEntry::NewTab, false } });
    CHECK(menu.cursor() == -1);
    menu.touchDown(427, 240);
    CHECK(menu.touchUp(427, 240) == ContextMenu::Pick::None);
    CHECK(menu.press(true, false) == ContextMenu::Pick::None);
}

int main()
{
    if (!loadStockMessages())
        return 0;
    longPress();
    entries();
    layout();
    picking();
    if (failures) {
        std::printf("hold-menu-test: %d failed\n", failures);
        return 1;
    }
    std::printf("hold-menu-test: ok\n");
    return 0;
}
