// The engine thread's start in stages, in the order they run, and the log line each one gets so a
// console run can time them. The load screen has to be drawn before the first stage that takes
// long. Plain numbers and names, so the Mac checks the order.

#pragma once

#include <cstdio>
#include <string>
#include <vector>

namespace BiscottiWeb {

enum class StartStage {
    Look,
    Screen,
    Engine,
    Bookmarks,
    History,
    Settings,
    AdBlock,
    Mii,
    Tabs,
    Loop,
};

inline const char* startStageName(StartStage stage)
{
    switch (stage) {
    case StartStage::Look:
        return "look";
    case StartStage::Screen:
        return "load screen drawn";
    case StartStage::Engine:
        return "engine";
    case StartStage::Bookmarks:
        return "bookmarks";
    case StartStage::History:
        return "history";
    case StartStage::Settings:
        return "settings and logins";
    case StartStage::AdBlock:
        return "ad block";
    case StartStage::Mii:
        return "mii";
    case StartStage::Tabs:
        return "tabs";
    case StartStage::Loop:
        return "loop";
    }
    return "?";
}

// The stages the screen has to come before. The engine isn't one: the shell draws with the fonts its
// start hands to fontconfig, so it goes first.
inline bool startStageSlow(StartStage stage)
{
    switch (stage) {
    case StartStage::Bookmarks:
    case StartStage::History:
    case StartStage::Settings:
    case StartStage::AdBlock:
    case StartStage::Mii:
    case StartStage::Tabs:
        return true;
    case StartStage::Engine:
    case StartStage::Look:
    case StartStage::Screen:
    case StartStage::Loop:
        return false;
    }
    return false;
}

class StartStages {
public:
    // The order the stages run in. The screen is drawn, the load screen on the TV, when the look is
    // loaded; earlyScreen off puts it where the start used to draw it, after the Settings and
    // AdBlock stages and before the Mii.
    static std::vector<StartStage> order(bool earlyScreen)
    {
        if (earlyScreen)
            return { StartStage::Engine, StartStage::Look, StartStage::Screen, StartStage::Bookmarks, StartStage::History, StartStage::Settings, StartStage::AdBlock,
                StartStage::Mii, StartStage::Tabs, StartStage::Loop };
        return { StartStage::Engine, StartStage::Look, StartStage::Bookmarks, StartStage::History, StartStage::Settings, StartStage::AdBlock, StartStage::Screen,
            StartStage::Mii, StartStage::Tabs, StartStage::Loop };
    }

    explicit StartStages(std::vector<StartStage> expected)
        : m_expected(std::move(expected))
    {
    }

    // A stage begins at now, in ms. The line says how long the one before it took and how long the
    // start has gone on.
    std::string enter(StartStage stage, double now)
    {
        if (m_entered == 0)
            m_first = now;
        bool expected = m_entered < m_expected.size() && m_expected[m_entered] == stage;
        if (!expected)
            m_inOrder = false;
        if (stage == StartStage::Screen)
            m_screenDrawn = true;
        else if (startStageSlow(stage) && !m_screenDrawn)
            m_slowBeforeScreen = true;
        char line[160];
        if (m_entered == 0)
            std::snprintf(line, sizeof(line), "startup: %s begins", startStageName(stage));
        else
            std::snprintf(line, sizeof(line), "startup: %s took %.0f ms, %s begins at %.0f ms%s", startStageName(m_last), now - m_lastAt, startStageName(stage),
                now - m_first, expected ? "" : ", out of its order");
        ++m_entered;
        m_last = stage;
        m_lastAt = now;
        return line;
    }

    // Every stage so far came as order() has it.
    bool inOrder() const { return m_inOrder; }
    // No stage that takes long began before the screen was drawn.
    bool screenFirst() const { return !m_slowBeforeScreen; }

private:
    std::vector<StartStage> m_expected;
    size_t m_entered { 0 };
    bool m_inOrder { true };
    bool m_screenDrawn { false };
    bool m_slowBeforeScreen { false };
    StartStage m_last { StartStage::Look };
    double m_first { 0 };
    double m_lastAt { 0 };
};

} // namespace BiscottiWeb
