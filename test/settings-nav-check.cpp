// The D-pad's walk down Settings' buttons on the real layout: each press moves the cursor on, the column scrolls
// by what PadNav.h says, and the button then shows whole inside the column's box. Needs MacPorts' cairo.
//   settings-nav-check
#include "StockMessages.h"

#include "PadNav.h"
#include "SettingsScreen.h"

#include <cstdio>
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

static void walk(SettingsView view, const std::vector<SettingsItem>& items, const char* name)
{
    SettingsScreen screen;
    view.scroll = 0;
    screen.pose(view, 0);
    screen.pose(view, 10000);
    float top = screen.windowTop();
    float bottom = screen.windowBottom();
    std::printf("%s: window %.0f to %.0f, max scroll %.0f\n", name, top, bottom, screen.maxScroll());
    SettingsItem cursor = SettingsItem::None;
    for (size_t step = 0; step < items.size(); ++step) {
        std::vector<bool> shown;
        int at = -1;
        for (size_t index = 0; index < items.size(); ++index) {
            PaneRect rect;
            bool corner = items[index] == SettingsItem::Confirm;
            shown.push_back(corner || (screen.itemRect(items[index], rect) && itemShown(rect.y, rect.height, top, bottom)));
            if (items[index] == cursor)
                at = static_cast<int>(index);
        }
        int to = cursorStep(shown, at, 1);
        CHECK(to >= 0);
        if (to < 0)
            return;
        cursor = items[to];
        PaneRect rect;
        if (cursor != SettingsItem::Confirm) {
            CHECK(screen.itemRect(cursor, rect));
            float scroll = scrollToShow(rect.y, rect.height, top, bottom, view.scroll, screen.maxScroll());
            float moved = scroll - view.scroll;
            view.scroll = scroll;
            screen.pose(view, 10000);
            PaneRect after;
            CHECK(screen.itemRect(cursor, after));
            // The button moved up the screen by what the column scrolled, and shows whole.
            CHECK(after.y == rect.y - static_cast<int>(moved) || after.y == rect.y - static_cast<int>(moved) + 1 || after.y == rect.y - static_cast<int>(moved) - 1);
            CHECK(after.y >= top - 1 && after.y + after.height <= bottom + 1);
            std::printf("  cursor %d: y %d -> %d, scroll %.0f\n", static_cast<int>(cursor), rect.y, after.y, view.scroll);
        }
    }
}

int main()
{
    if (!loadStockMessages())
        return 0;
    SettingsView main;
    main.page = SettingsPage::Main;
    main.loginsOn = true;
    main.blockAds = true;
    main.blockAdsUsable = true;
    main.updateListUsable = true;
    main.blockTrackersUsable = true;
    walk(main, { SettingsItem::Google, SettingsItem::Yahoo, SettingsItem::HelpEngine, SettingsItem::Cookies, SettingsItem::HelpCookies,
                   SettingsItem::Passwords, SettingsItem::HelpPasswords, SettingsItem::Reset, SettingsItem::HelpReset, SettingsItem::Proxy,
                   SettingsItem::HelpProxy, SettingsItem::UserAgent, SettingsItem::BlockAds, SettingsItem::UpdateAdList, SettingsItem::BlockTrackers,
                   SettingsItem::HelpVersion },
        "main");
    // Left and Right stay on a row: each help button with its button, the engines with theirs.
    CHECK(settingsRow(SettingsItem::Google) == settingsRow(SettingsItem::HelpEngine));
    CHECK(settingsRow(SettingsItem::Yahoo) == settingsRow(SettingsItem::HelpEngine));
    CHECK(settingsRow(SettingsItem::Cookies) == settingsRow(SettingsItem::HelpCookies));
    CHECK(settingsRow(SettingsItem::Passwords) == settingsRow(SettingsItem::HelpPasswords));
    CHECK(settingsRow(SettingsItem::Reset) == settingsRow(SettingsItem::HelpReset));
    CHECK(settingsRow(SettingsItem::Proxy) == settingsRow(SettingsItem::HelpProxy));
    CHECK(settingsRow(SettingsItem::HelpCookies) != settingsRow(SettingsItem::Passwords));
    CHECK(settingsRow(SettingsItem::UserAgent) == 0 && settingsRow(SettingsItem::HelpVersion) == 0);
    {
        // Each help button sits level with its button, so one Right press doesn't scroll the column.
        SettingsScreen screen;
        screen.pose(main, 10000);
        const SettingsItem pairs[][2] = { { SettingsItem::Cookies, SettingsItem::HelpCookies }, { SettingsItem::Passwords, SettingsItem::HelpPasswords },
            { SettingsItem::Reset, SettingsItem::HelpReset }, { SettingsItem::Proxy, SettingsItem::HelpProxy } };
        for (const auto& pair : pairs) {
            PaneRect button;
            PaneRect help;
            CHECK(screen.itemRect(pair[0], button) && screen.itemRect(pair[1], help));
            CHECK(help.y >= button.y && help.y + help.height <= button.y + button.height);
        }
    }
    SettingsView proxy;
    proxy.page = SettingsPage::Proxy;
    proxy.useProxy = true;
    proxy.useProxyAuthentication = true;
    walk(proxy, { SettingsItem::UseProxy, SettingsItem::ProxyServer, SettingsItem::ProxyPort, SettingsItem::UseProxyAuthentication, SettingsItem::ProxyUser,
                    SettingsItem::ProxyPassword, SettingsItem::Confirm },
        "proxy");
    if (failures)
        std::printf("%d failed\n", failures);
    else
        std::printf("settings-nav-check: all passed\n");
    return failures ? 1 : 0;
}
