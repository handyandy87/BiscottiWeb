// MiiTips.h's choice of what the Mii says and its balloon's timing, and the layout facts the tips,
// the loupe and the small ripple are drawn from.
#include "StockMessages.h"

#include "../src/MiiTips.h"
#include "Loupe.h"
#include "LoupeFrame.h"
#include "LoupeRailDrc.h"
#include "LoupeRailTv.h"
#include "MiiTipsDrc.h"
#include "TouchEffectSDrc.h"
#include "TouchEffectSTv.h"

#include <cstdio>
#include <cstring>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: %s\n", __FILE__, __LINE__, #condition);           \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

static bool same(const MiiTip* tip, const char* label)
{
    return tip && !std::strcmp(tip->label, label);
}

int main()
{
    if (!loadStockMessages())
        return 0;
    constexpr int count = static_cast<int>(sizeof kMiiTips / sizeof kMiiTips[0]);
    TipsAllowed all;

    // Every tip fits the balloon's four lines.
    for (const auto& tip : kMiiTips)
        CHECK(tipLines(stockText(tip.label).c_str()) >= 1 && tipLines(stockText(tip.label).c_str()) <= 4);
    CHECK(tipLines(stockText(kTipNewYear.label).c_str()) == 3);

    // A first start gets the first tip, the next start the next one.
    TipsRecord record;
    CHECK(same(pickStartTip(record, 6, 10, 15, 1000000, all), "Balloon_Tips_Bookmark"));
    CHECK(record.starts == 1 && record.next == 1 && record.lastStart == 1000000);
    CHECK(same(pickStartTip(record, 6, 10, 15, 1000100, all), "Balloon_Tips_History"));

    // New Year's Day and a long time away win over the tips.
    TipsRecord newYear = record;
    CHECK(same(pickStartTip(newYear, 1, 1, 15, 1000200, all), "Balloon_Time_NewYear"));
    TipsRecord away = record;
    CHECK(same(pickStartTip(away, 6, 12, 15, 1000100 + kComeBackSeconds, all), "Balloon_Time_ComeBack"));
    CHECK(away.next == record.next);

    // Tips whose control is off are passed over.
    TipsAllowed noTilt;
    noTilt.tiltScroll = false;
    TipsRecord gyro;
    gyro.next = 9;
    CHECK(!std::strcmp(kMiiTips[9].label, "Balloon_Tips_GyroScroll"));
    CHECK(same(pickStartTip(gyro, 6, 10, 15, 1000, noTilt), "Balloon_Tips_BlinderGorgeousOpen"));
    CHECK(gyro.next == 11);

    // Past the tip starts, greetings by the hour, and nothing in between.
    TipsRecord late;
    late.starts = kTipStarts;
    CHECK(same(pickStartTip(late, 6, 10, 7, 1000, all), "Balloon_Time_Morning"));
    CHECK(same(pickStartTip(late, 6, 10, 12, 1000, all), "Balloon_Time_Noon"));
    CHECK(same(pickStartTip(late, 6, 10, 19, 1000, all), "Balloon_Time_Night"));
    CHECK(pickStartTip(late, 6, 10, 15, 1000, all) == nullptr);

    // The rotation wraps.
    TipsRecord wrap;
    wrap.next = count - 1;
    CHECK(same(pickStartTip(wrap, 6, 10, 15, 1000, all), "Balloon_Tips_HomeButton"));
    CHECK(wrap.next == 0);

    // tips.txt round trip, and anything else reads as a fresh record.
    TipsRecord saved { 7, 3, 1700000000 };
    TipsRecord read = parseTipsRecord(formatTipsRecord(saved));
    CHECK(read.starts == 7 && read.next == 3 && read.lastStart == 1700000000);
    CHECK(parseTipsRecord("junk").starts == 0);
    // Numbers no start writes, which would pick a tip outside the table.
    CHECK(parseTipsRecord("starts 1\nnext -1\nlast 0\n").next == 0);
    CHECK(parseTipsRecord("starts 1\nnext 2147483647\nlast 0\n").next == 0);
    CHECK(parseTipsRecord("starts -5\nnext 1\nlast 0\n").starts == 0);
    CHECK(parseTipsRecord("").lastStart == 0);

    // The balloon: In for 15 frames, Wait for the hold, Out for 8.
    TipBalloonTimer timer(15, 8, 6000);
    CHECK(timer.phase(0) == TipBalloonTimer::Phase::Hidden);
    CHECK(!timer.dismiss(0));
    timer.show(1000);
    CHECK(timer.phase(1100) == TipBalloonTimer::Phase::In);
    CHECK(timer.phase(1300) == TipBalloonTimer::Phase::Wait);
    CHECK(timer.frame(1250 + 500) > 29 && timer.frame(1250 + 500) < 31);
    CHECK(timer.phase(1250 + 6000 + 50) == TipBalloonTimer::Phase::Out);
    CHECK(timer.phase(1250 + 6000 + 200) == TipBalloonTimer::Phase::Hidden);
    timer.show(10000);
    CHECK(timer.dismiss(10500));
    CHECK(timer.phase(10500) == TipBalloonTimer::Phase::Out);
    CHECK(!timer.dismiss(10510));
    CHECK(!timer.visible(10700));

    // The layouts as MiiTipsPane, LoupePane and TouchRipple read them.
    namespace M = browser_ui::MiiTipsDrc;
    CHECK(M::kLayout.animations[M::Anim_In].frames == 15);
    CHECK(M::kLayout.animations[M::Anim_Out].frames == 8);
    CHECK(M::kLayout.animations[M::Anim__4Line].frames == 1);
    namespace L = browser_ui::Loupe;
    CHECK(L::kLayout.animations[L::Anim_DrcUp].frames == L::kLayout.animations[L::Anim_DrcDown].frames);
    namespace F = browser_ui::LoupeFrame;
    CHECK(F::kLayout.animations[F::Anim_In].frames == F::kLayout.animations[F::Anim_Out].frames);
    CHECK(F::kLayout.animations[F::Anim_Wait].frames == 200);
    CHECK(browser_ui::LoupeRailDrc::kLayout.animations[browser_ui::LoupeRailDrc::Anim_In].frames <= F::kLayout.animations[F::Anim_In].frames);
    CHECK(browser_ui::LoupeRailTv::kLayout.animations[browser_ui::LoupeRailTv::Anim_Out].frames <= F::kLayout.animations[F::Anim_Out].frames);
    CHECK(browser_ui::TouchEffectSDrc::kLayout.animations[browser_ui::TouchEffectSDrc::Anim_Emit].frames == 10);
    CHECK(static_cast<int>(browser_ui::TouchEffectSDrc::Anim_Emit) == static_cast<int>(browser_ui::TouchEffectSTv::Anim_Emit));

    if (failures) {
        std::printf("mii-tips-test: %d failed\n", failures);
        return 1;
    }
    std::printf("mii-tips-test: all passed\n");
    return 0;
}
