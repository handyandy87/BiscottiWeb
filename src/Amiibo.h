// What a page hears of amiibo: events on its window as the console's NFC reader goes through
// searching, finding and losing a tag. The reader is read only. Plain values, so the Mac checks
// the sequence; Browser.cpp makes the nn::nfp calls and runs the script.

#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace BiscottiWeb {

// nn::nfp's NfpState numbers.
enum class NfcState : uint32_t {
    Uninitialized = 0,
    Initialized = 1,
    Searching = 2,
    Found = 3,
    Removed = 4,
    Mounted = 5,
    MountedRom = 7,
};

class AmiiboWatcher {
public:
    enum class Call {
        StartDetection,
        MountAndRead,
        Unmount,
    };

    struct Step {
        std::vector<Call> calls;
        std::vector<std::string> events;
        bool empty() const { return calls.empty() && events.empty(); }
    };

    // The reader is being set up.
    Step begin()
    {
        m_up = true;
        return { { }, { "AmiiboInitStart" } };
    }

    // nn::nfp's Initialize answered. Searching starts when it worked.
    Step initialized(bool ok)
    {
        if (!ok) {
            m_up = false;
            return { { }, { "AmiiboInitEnd" } };
        }
        m_searching = true;
        return { { Call::StartDetection }, { "AmiiboInitEnd", "AmiiboTagSearchStart" } };
    }

    // The state the reader is in now. A tag found is mounted; one that went is lost, and the search
    // starts again.
    Step poll(NfcState state)
    {
        Step step;
        if (!m_up)
            return step;
        if (state == NfcState::Found && !m_held && !m_reading) {
            m_reading = true;
            step.calls.push_back(Call::MountAndRead);
        } else if ((state == NfcState::Removed || state == NfcState::Initialized) && (m_held || m_reading)) {
            if (m_held)
                step.events.push_back("AmiiboTagLost");
            m_held = m_reading = false;
            step.calls.push_back(Call::Unmount);
            step.calls.push_back(Call::StartDetection);
            step.events.push_back("AmiiboTagSearchStart");
        }
        return step;
    }

    // MountAndRead's answer. A tag that couldn't be read goes back to searching without a word.
    Step read(bool ok)
    {
        Step step;
        m_reading = false;
        if (ok) {
            m_held = true;
            step.events.push_back("AmiiboTagDetected");
        } else {
            step.calls.push_back(Call::Unmount);
            step.calls.push_back(Call::StartDetection);
        }
        return step;
    }

    // The page or the browser has done with the reader.
    Step cancel()
    {
        Step step;
        if (m_searching && !m_held)
            step.events.push_back("AmiiboTagSearchCancel");
        if (m_held)
            step.calls.push_back(Call::Unmount);
        m_up = m_searching = m_held = m_reading = false;
        return step;
    }

    bool up() const { return m_up; }
    bool held() const { return m_held; }

private:
    bool m_up { false };
    bool m_searching { false };
    bool m_held { false };
    bool m_reading { false };
};

// A tag's read-only info as the page's event carries it, with the ids in hex: the character, the
// series, the numbering and the figure type, which together name the figure.
inline std::string amiiboInfoJson(const uint8_t character[3], uint8_t series, uint16_t numbering, uint8_t figureType)
{
    char text[160];
    snprintf(text, sizeof(text), "{\"characterId\":\"%02x%02x%02x\",\"seriesId\":\"%02x\",\"numberingId\":\"%04x\",\"figureType\":\"%02x\"}",
        character[0], character[1], character[2], series, numbering, figureType);
    return text;
}

// The script that fires one of the events on the page's window, with info on the event as detail
// and as info. info is JSON, or empty for an event with none.
inline std::string amiiboScript(const std::string& name, const std::string& info)
{
    std::string detail = info.empty() ? "null" : info;
    return "(function(){var d=" + detail + ";var e=new CustomEvent('" + name + "',{detail:d});e.info=d;window.dispatchEvent(e);})();";
}

// Fired on the window when the browser comes back from the HOME Menu.
inline std::string foregroundScript()
{
    return "window.dispatchEvent(new Event('WiiUForeground'));";
}

} // namespace BiscottiWeb
