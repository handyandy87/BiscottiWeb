// The video player's settings menu: one list of what the video offers (captions, audio, quality,
// speed, loop),
// each opening its own list of choices, both shown in the browser's DropdownList. This says what
// the lists hold, what a pick asks of the element, and what each site's last picks were, so the
// next video there starts with them. It draws nothing.

#pragma once

#include "OwnText.h"

#include "BiscottiBrowsing.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace BiscottiWeb {

// A command's name, for the log.
inline const char* commandName(Biscotti::MediaCommand command)
{
    switch (command) {
    case Biscotti::MediaCommand::Play: return "play";
    case Biscotti::MediaCommand::Pause: return "pause";
    case Biscotti::MediaCommand::Seek: return "seek";
    case Biscotti::MediaCommand::BeginScrub: return "scrub start";
    case Biscotti::MediaCommand::EndScrub: return "scrub end";
    case Biscotti::MediaCommand::Quality: return "quality";
    case Biscotti::MediaCommand::Rate: return "rate";
    case Biscotti::MediaCommand::Captions: return "captions";
    case Biscotti::MediaCommand::SetQuality: return "quality pick";
    case Biscotti::MediaCommand::SetAudio: return "audio pick";
    case Biscotti::MediaCommand::Loop: return "loop";
    case Biscotti::MediaCommand::PreviousTrack: return "previous track";
    case Biscotti::MediaCommand::NextTrack: return "next track";
    case Biscotti::MediaCommand::SessionSeekTo: return "session seekto";
    case Biscotti::MediaCommand::SessionSeekBy: return "session seek by";
    }
    return "?";
}

namespace PlayerMenu {

enum class Row {
    Captions,
    Quality,
    Speed,
    Audio,
    Loop,
};

inline const char* name(Row row)
{
    switch (row) {
    case Row::Captions: return "captions";
    case Row::Quality: return "quality";
    case Row::Speed: return "speed";
    case Row::Audio: return "audio";
    case Row::Loop: return "loop";
    }
    return "?";
}

// The rates the speed list offers, up to what the element plays at.
constexpr double kSpeeds[] = { 0.5, 0.75, 1, 1.25, 1.5, 2 };

// Whether the speed list has anything to pick between.
inline bool offersSpeeds(double maxRate)
{
    int count = 0;
    for (double speed : kSpeeds)
        count += speed <= maxRate + 1e-9;
    return count > 1;
}

inline std::vector<double> speeds(double maxRate)
{
    std::vector<double> out;
    for (double speed : kSpeeds) {
        if (speed <= maxRate + 1e-9)
            out.push_back(speed);
    }
    return out;
}

// Loop for media with an end, which live has none of.
inline bool loops(const Biscotti::MediaElement& element)
{
    return std::isfinite(element.duration) && element.duration > 0;
}

// Captions with any track, audio with two tracks or more, quality for a stream with two variants
// or more, speed once the element plays faster than 1, and loop for media with an end. A video
// with none of them has no menu.
inline std::vector<Row> rows(const Biscotti::MediaElement& element)
{
    std::vector<Row> out;
    if (!element.video)
        return out;
    if (element.captionTracks > 0)
        out.push_back(Row::Captions);
    if (element.audioInfo.size() > 1)
        out.push_back(Row::Audio);
    if (element.qualities.size() > 1)
        out.push_back(Row::Quality);
    if (offersSpeeds(element.maxRate))
        out.push_back(Row::Speed);
    if (loops(element))
        out.push_back(Row::Loop);
    return out;
}

// rows(element) isn't empty, without making the list, for the frames that only ask.
inline bool hasRows(const Biscotti::MediaElement& element)
{
    return element.video && (element.captionTracks > 0 || element.audioInfo.size() > 1 || element.qualities.size() > 1 || offersSpeeds(element.maxRate) || loops(element));
}

inline std::string languageName(const std::string& code)
{
    static const char* const names[][2] = {
        { "en", "Own_Language_English" },
        { "es", "Own_Language_Spanish" },
        { "fr", "Own_Language_French" },
        { "de", "Own_Language_German" },
        { "it", "Own_Language_Italian" },
        { "pt", "Own_Language_Portuguese" },
        { "nl", "Own_Language_Dutch" },
        { "ru", "Own_Language_Russian" },
        { "ja", "Own_Language_Japanese" },
        { "ko", "Own_Language_Korean" },
        { "zh", "Own_Language_Chinese" },
        { "ar", "Own_Language_Arabic" },
        { "hi", "Own_Language_Hindi" },
        { "sv", "Own_Language_Swedish" },
        { "pl", "Own_Language_Polish" },
    };
    std::string base = code.substr(0, code.find('-'));
    for (auto& entry : names) {
        if (base == entry[0])
            return ownText(entry[1]);
    }
    return { };
}

// A track among tracks by its label, its language's name or code, or its place, with the language
// added when another track has the same label.
inline std::string trackName(const std::vector<Biscotti::MediaTrack>& tracks, int index)
{
    Biscotti::MediaTrack track;
    if (index >= 0 && index < static_cast<int>(tracks.size()))
        track = tracks[index];
    auto plain = [](const Biscotti::MediaTrack& one) -> std::string {
        if (!one.label.empty())
            return one.label;
        if (std::string language = languageName(one.language); !language.empty())
            return language;
        return one.language;
    };
    std::string text = plain(track);
    if (text.empty())
        return ownText("Own_Player_Track", { std::to_string(index + 1) });
    for (int other = 0; other < static_cast<int>(tracks.size()); ++other) {
        if (other != index && plain(tracks[other]) == text && !track.language.empty() && text != track.language)
            return ownText("Own_Player_TrackLanguage", { text, track.language });
    }
    return text;
}

// A caption track by the same rules.
inline std::string trackName(const Biscotti::MediaElement& element, int index)
{
    return trackName(element.captionInfo, index);
}

// 720p, with the frame rate past 30 and the bit rate when another variant has the same name.
inline std::string qualityName(const std::vector<Biscotti::MediaQuality>& qualities, int index)
{
    auto& quality = qualities[index];
    auto base = [](const Biscotti::MediaQuality& one) -> std::string {
        if (!one.height)
            return one.name.empty() ? std::string() : one.name;
        return ownText("Own_Player_Resolution", { std::to_string(one.height),
            one.frameRate > 31 ? std::to_string(static_cast<int>(std::lround(one.frameRate))) : "" });
    };
    std::string text = base(quality);
    if (text.empty())
        text = ownText("Own_Player_Variant", { std::to_string(index + 1) });
    for (int other = 0; other < static_cast<int>(qualities.size()); ++other) {
        if (other != index && base(qualities[other]) == base(quality)) {
            char rate[24];
            std::snprintf(rate, sizeof rate, "%.1f", quality.bandwidth / 1e6);
            return ownText("Own_Player_QualityBitrate", { text, rate });
        }
    }
    return text;
}

// The variants' indexes by height and then bandwidth, top first, the order the quality list shows.
inline std::vector<int> topFirst(const std::vector<Biscotti::MediaQuality>& qualities)
{
    std::vector<int> order;
    for (int index = 0; index < static_cast<int>(qualities.size()); ++index)
        order.push_back(index);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        auto& x = qualities[a];
        auto& y = qualities[b];
        return x.height != y.height ? x.height > y.height : x.bandwidth > y.bandwidth;
    });
    return order;
}

// Own_Player_NormalSpeed for 1, otherwise Own_Player_SpeedMultiplier.
inline std::string speedName(double speed)
{
    if (std::fabs(speed - 1) < 1e-9)
        return ownText("Own_Player_NormalSpeed");
    char text[16];
    std::snprintf(text, sizeof text, "%g", speed);
    return ownText("Own_Player_SpeedMultiplier", { text });
}

// The choices a row offers and which is chosen.
struct Choices {
    std::vector<std::string> labels;
    int chosen { -1 };
};

// Captions: Off, then the tracks. Audio: the tracks. Quality: Auto with what it plays now, then
// the variants by height, top first. Speed: the rates, rate being the element's now. Loop: Off, On.
inline Choices choices(Row row, const Biscotti::MediaElement& element, double rate)
{
    Choices out;
    switch (row) {
    case Row::Captions:
        out.labels.push_back(ownText("Own_Common_Off"));
        for (int index = 0; index < element.captionTracks; ++index)
            out.labels.push_back(trackName(element, index));
        out.chosen = element.captionTrack + 1;
        break;
    case Row::Quality: {
        std::string automatic = ownText("Own_Player_AutoQuality");
        if (element.autoQuality && element.quality >= 0 && element.quality < static_cast<int>(element.qualities.size()))
            automatic = ownText("Own_Player_AutoQualityCurrent", { qualityName(element.qualities, element.quality) });
        out.labels.push_back(automatic);
        out.chosen = 0;
        auto order = topFirst(element.qualities);
        for (int index : order) {
            out.labels.push_back(qualityName(element.qualities, index));
            if (!element.autoQuality && index == element.quality)
                out.chosen = static_cast<int>(out.labels.size()) - 1;
        }
        break;
    }
    case Row::Speed: {
        auto list = speeds(element.maxRate);
        for (size_t index = 0; index < list.size(); ++index) {
            out.labels.push_back(speedName(list[index]));
            if (std::fabs(list[index] - rate) < 1e-6)
                out.chosen = static_cast<int>(index);
        }
        break;
    }
    case Row::Audio:
        for (int index = 0; index < static_cast<int>(element.audioInfo.size()); ++index)
            out.labels.push_back(trackName(element.audioInfo, index));
        out.chosen = element.audioTrack;
        break;
    case Row::Loop:
        out.labels = { ownText("Own_Common_Off"), ownText("Own_Common_On") };
        out.chosen = element.loop ? 1 : 0;
        break;
    }
    return out;
}

// The settings list's line for a row: what it is and what it's on now.
inline std::string rowLabel(Row row, const Biscotti::MediaElement& element, double rate)
{
    // A page that set playbackRate to 0 holds the media where it is. The list has no row for that.
    if (row == Row::Speed && std::fabs(rate) < 1e-6)
        return ownText("Own_Player_SpeedPaused");
    auto list = choices(row, element, rate);
    std::string now = list.chosen >= 0 && list.chosen < static_cast<int>(list.labels.size()) ? list.labels[list.chosen] : "";
    switch (row) {
    case Row::Captions: return ownText("Own_Player_Captions", { now });
    case Row::Quality: return ownText("Own_Player_Quality", { now });
    case Row::Speed: return ownText("Own_Player_Speed", { now });
    case Row::Audio: return ownText("Own_Player_Audio", { now });
    case Row::Loop: return ownText("Own_Player_Loop", { now });
    }
    return now;
}

// What a pick of choice in row asks of the element, by the order choices() gives.
struct Pick {
    bool valid { false };
    Biscotti::MediaCommand command { Biscotti::MediaCommand::Captions };
    double value { 0 };
};

inline Pick pick(Row row, const Biscotti::MediaElement& element, int choice)
{
    Pick out;
    switch (row) {
    case Row::Captions:
        if (choice < 0 || choice > element.captionTracks)
            return out;
        return { true, Biscotti::MediaCommand::Captions, static_cast<double>(choice - 1) };
    case Row::Quality: {
        if (choice == 0)
            return { true, Biscotti::MediaCommand::SetQuality, -1 };
        auto order = topFirst(element.qualities);
        if (choice < 1 || choice > static_cast<int>(order.size()))
            return out;
        return { true, Biscotti::MediaCommand::SetQuality, static_cast<double>(order[choice - 1]) };
    }
    case Row::Speed: {
        auto list = speeds(element.maxRate);
        if (choice < 0 || choice >= static_cast<int>(list.size()))
            return out;
        return { true, Biscotti::MediaCommand::Rate, list[choice] };
    }
    case Row::Audio:
        if (choice < 0 || choice >= static_cast<int>(element.audioInfo.size()))
            return out;
        return { true, Biscotti::MediaCommand::SetAudio, static_cast<double>(choice) };
    case Row::Loop:
        if (choice < 0 || choice > 1)
            return out;
        return { true, Biscotti::MediaCommand::Loop, static_cast<double>(choice) };
    }
    return out;
}

// A pick of choice on the list as it showed from shown, put to the element as it is now. A
// caption or audio track and a variant are matched by what they are, not their place, and no
// pick comes back when the one shown is gone, or is one of two alike and the list changed, since
// tracks only have a label and a language to tell them apart. Speeds and loop are values, so they
// carry over.
inline Pick pickShown(Row row, const Biscotti::MediaElement& shown, const Biscotti::MediaElement& now, int choice)
{
    Pick out = pick(row, shown, choice);
    if (!out.valid)
        return out;
    auto sameTrack = [](const Biscotti::MediaTrack& a, const Biscotti::MediaTrack& b) { return a.label == b.label && a.language == b.language; };
    auto sameQuality = [](const Biscotti::MediaQuality& a, const Biscotti::MediaQuality& b) {
        return a.name == b.name && a.width == b.width && a.height == b.height && a.bandwidth == b.bandwidth;
    };
    // The index in now of the item at index in from: the same index on a list that's the same, the
    // one match on one that changed, -1 for none or more than one alike.
    auto find = [](const auto& from, const auto& to, int index, auto same) {
        if (index < 0 || index >= static_cast<int>(from.size()))
            return -1;
        bool sameList = from.size() == to.size();
        for (size_t each = 0; sameList && each < from.size(); ++each)
            sameList = same(from[each], to[each]);
        if (sameList)
            return index;
        int inFrom = 0;
        for (auto& item : from)
            inFrom += same(from[index], item);
        int found = -1;
        int inTo = 0;
        for (int each = 0; each < static_cast<int>(to.size()); ++each) {
            if (same(from[index], to[each])) {
                found = each;
                ++inTo;
            }
        }
        return inFrom == 1 && inTo == 1 ? found : -1;
    };
    int index = static_cast<int>(out.value);
    switch (row) {
    case Row::Captions:
        if (index < 0)
            return out;
        index = find(shown.captionInfo, now.captionInfo, index, sameTrack);
        if (index < 0 || index >= now.captionTracks)
            return { };
        break;
    case Row::Quality:
        if (index < 0)
            return now.qualities.size() > 1 ? out : Pick { };
        index = find(shown.qualities, now.qualities, index, sameQuality);
        if (index < 0)
            return { };
        break;
    case Row::Audio:
        index = find(shown.audioInfo, now.audioInfo, index, sameTrack);
        if (index < 0)
            return { };
        break;
    case Row::Speed:
        return out.value <= std::max(now.maxRate, 1.0) ? out : Pick { };
    case Row::Loop:
        return out;
    }
    out.value = index;
    return out;
}

// A site's last picks. captions: empty for none made, "off", or the track's language, or its
// label when it has none. quality: 0 for Auto or none made, otherwise the lines picked. audio:
// empty for none made, or the track's language, or its label when it has none.
struct SitePicks {
    std::string captions;
    unsigned quality { 0 };
    std::string audio;
};

// The track a remembered caption pick means on element, -1 for off, -2 for no opinion.
inline int rememberedTrack(const SitePicks& picks, const Biscotti::MediaElement& element)
{
    if (picks.captions.empty() || !element.captionTracks)
        return -2;
    if (picks.captions == "off")
        return -1;
    for (int index = 0; index < static_cast<int>(element.captionInfo.size()); ++index) {
        auto& track = element.captionInfo[index];
        if (track.language == picks.captions || (track.language.empty() && track.label == picks.captions))
            return index;
    }
    std::string base = picks.captions.substr(0, picks.captions.find('-'));
    for (int index = 0; index < static_cast<int>(element.captionInfo.size()); ++index) {
        auto& language = element.captionInfo[index].language;
        if (!language.empty() && language.substr(0, language.find('-')) == base)
            return index;
    }
    return -2;
}

// What a caption pick is remembered as.
inline std::string captionsKey(const Biscotti::MediaElement& element, int track)
{
    if (track < 0)
        return "off";
    if (track >= static_cast<int>(element.captionInfo.size()))
        return "";
    auto& info = element.captionInfo[track];
    return info.language.empty() ? info.label : info.language;
}

// The audio track a remembered pick means on element: the one with that language, or label for a
// pick of one with none, then one in the same language family. -1 for no opinion.
inline int rememberedAudio(const SitePicks& picks, const Biscotti::MediaElement& element)
{
    if (picks.audio.empty() || element.audioInfo.size() < 2)
        return -1;
    for (int index = 0; index < static_cast<int>(element.audioInfo.size()); ++index) {
        auto& track = element.audioInfo[index];
        if (track.language == picks.audio || (track.language.empty() && track.label == picks.audio))
            return index;
    }
    std::string base = picks.audio.substr(0, picks.audio.find('-'));
    for (int index = 0; index < static_cast<int>(element.audioInfo.size()); ++index) {
        auto& language = element.audioInfo[index].language;
        if (!language.empty() && language.substr(0, language.find('-')) == base)
            return index;
    }
    return -1;
}

// What an audio pick is remembered as.
inline std::string audioKey(const Biscotti::MediaElement& element, int track)
{
    if (track < 0 || track >= static_cast<int>(element.audioInfo.size()))
        return "";
    auto& info = element.audioInfo[track];
    return info.language.empty() ? info.label : info.language;
}

// The variant a remembered quality means: the highest with that many lines or fewer, -1 for Auto
// or none.
inline int rememberedQuality(const SitePicks& picks, const Biscotti::MediaElement& element)
{
    if (!picks.quality || element.qualities.size() < 2)
        return -1;
    int best = -1;
    for (int index = 0; index < static_cast<int>(element.qualities.size()); ++index) {
        auto& quality = element.qualities[index];
        if (quality.height > picks.quality)
            continue;
        if (best < 0 || quality.height > element.qualities[best].height
            || (quality.height == element.qualities[best].height && quality.bandwidth > element.qualities[best].bandwidth))
            best = index;
    }
    return best;
}

// The site's picks one element has had, as bits: captions, quality, audio.
constexpr unsigned kSitePickCaptions = 1;
constexpr unsigned kSitePickQuality = 2;
constexpr unsigned kSitePickAudio = 4;

// What a site's kept picks ask of element now, done being the picks it has had. A pick counts as
// had once it matches a track or variant the element has, so a track that comes later still gets
// it, and a pick the element already shows asks nothing. A list that empties, as it does for a new
// source, takes its pick again.
inline std::vector<Pick> sitePicks(const SitePicks& picks, const Biscotti::MediaElement& element, unsigned& done)
{
    std::vector<Pick> out;
    if (!element.captionTracks)
        done &= ~kSitePickCaptions;
    if (element.qualities.size() < 2)
        done &= ~kSitePickQuality;
    if (element.audioInfo.size() < 2)
        done &= ~kSitePickAudio;
    if (!(done & kSitePickCaptions)) {
        int track = rememberedTrack(picks, element);
        if (track != -2) {
            done |= kSitePickCaptions;
            if (track != element.captionTrack)
                out.push_back({ true, Biscotti::MediaCommand::Captions, static_cast<double>(track) });
        }
    }
    if (!(done & kSitePickQuality)) {
        int index = rememberedQuality(picks, element);
        if (index >= 0) {
            done |= kSitePickQuality;
            if (element.autoQuality || index != element.quality)
                out.push_back({ true, Biscotti::MediaCommand::SetQuality, static_cast<double>(index) });
        }
    }
    if (!(done & kSitePickAudio)) {
        int index = rememberedAudio(picks, element);
        if (index >= 0) {
            done |= kSitePickAudio;
            if (index != element.audioTrack)
                out.push_back({ true, Biscotti::MediaCommand::SetAudio, static_cast<double>(index) });
        }
    }
    return out;
}

// The site's picks one element has had, and the ones it refused.
struct SitePickState {
    unsigned done { 0 };
    // Bits of done the element refused, at readyState refusedReady.
    unsigned refused { 0 };
    int refusedReady { 0 };
};

// sitePicks over state. A pick the element refused is asked again once its readyState is past the one
// it refused at, so it's tried at most once for each of readyState's five steps.
inline std::vector<Pick> sitePicks(const SitePicks& picks, const Biscotti::MediaElement& element, SitePickState& state)
{
    if (state.refused && element.readyState > state.refusedReady) {
        state.done &= ~state.refused;
        state.refused = 0;
    }
    auto out = sitePicks(picks, element, state.done);
    state.refused &= state.done;
    return out;
}

inline unsigned sitePickBit(Biscotti::MediaCommand command)
{
    return command == Biscotti::MediaCommand::Captions ? kSitePickCaptions
        : command == Biscotti::MediaCommand::SetQuality ? kSitePickQuality
        : command == Biscotti::MediaCommand::SetAudio   ? kSitePickAudio
                                                     : 0;
}

// The element refused the kept pick sitePicks asked with command.
inline void sitePickRefused(SitePickState& state, Biscotti::MediaCommand command, const Biscotti::MediaElement& element)
{
    state.refused |= sitePickBit(command) & state.done;
    state.refusedReady = element.readyState;
}

// The site pick bit of a row, 0 for one that isn't kept.
inline unsigned sitePickBit(Row row)
{
    return row == Row::Captions ? kSitePickCaptions : row == Row::Quality ? kSitePickQuality : row == Row::Audio ? kSitePickAudio : 0;
}

// What came of a choice in a row's list.
enum class Answer {
    // Closed with no pick, or the element is gone.
    None,
    // The track or variant shown is gone from the element, so the list shows again.
    Changed,
    // The element refused the command and keeps what it had. Nothing is kept for the site.
    Refused,
    // The element took it, and the site keeps it from now on over what it had.
    Applied,
};

// player.txt: a line a site, host then captions=..., quality=... and audio=..., tab separated.
class Sites {
public:
    void parse(const std::string& text)
    {
        m_picks.clear();
        std::istringstream lines(text);
        std::string line;
        while (std::getline(lines, line)) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            std::istringstream fields(line);
            std::string host;
            if (!std::getline(fields, host, '\t') || host.empty())
                continue;
            SitePicks picks;
            std::string field;
            while (std::getline(fields, field, '\t')) {
                if (field.rfind("captions=", 0) == 0)
                    picks.captions = field.substr(9);
                else if (field.rfind("quality=", 0) == 0)
                    picks.quality = static_cast<unsigned>(std::strtoul(field.c_str() + 8, nullptr, 10));
                else if (field.rfind("audio=", 0) == 0)
                    picks.audio = field.substr(6);
            }
            if (m_picks.size() < kMaxSites || m_picks.count(host))
                m_picks[host] = picks;
        }
    }

    std::string text() const
    {
        std::string out;
        for (auto& [host, picks] : m_picks) {
            if (picks.captions.empty() && !picks.quality && picks.audio.empty())
                continue;
            out += host + "\tcaptions=" + picks.captions + "\tquality=" + std::to_string(picks.quality);
            if (!picks.audio.empty())
                out += "\taudio=" + picks.audio;
            out += "\n";
        }
        return out;
    }

    SitePicks find(const std::string& host) const
    {
        auto found = m_picks.find(host);
        return found == m_picks.end() ? SitePicks { } : found->second;
    }

    // A pick's key comes from a page's own track label, so one with a tab or a line break would
    // add a field or a line to player.txt. Such a pick isn't kept.
    static bool storable(const std::string& key) { return key.find_first_of("\t\r\n") == std::string::npos; }

    void clear() { m_picks.clear(); }
    size_t size() const { return m_picks.size(); }

    // True when it changed what's kept. A new host past kMaxSites isn't kept.
    bool setCaptions(const std::string& host, const std::string& key)
    {
        if (host.empty() || key.empty() || !storable(key) || !room(host) || find(host).captions == key)
            return false;
        m_picks[host].captions = key;
        return true;
    }

    // A captions command from anywhere, the CC button and Y included, kept as the pick it is: the
    // track it turns on, or off.
    bool keepCaptionsCommand(const std::string& host, const Biscotti::MediaElement& element, int track)
    {
        return setCaptions(host, captionsKey(element, track));
    }

    bool setQuality(const std::string& host, unsigned lines)
    {
        if (host.empty() || !room(host) || find(host).quality == lines)
            return false;
        m_picks[host].quality = lines;
        return true;
    }

    bool setAudio(const std::string& host, const std::string& key)
    {
        if (host.empty() || key.empty() || !storable(key) || !room(host) || find(host).audio == key)
            return false;
        m_picks[host].audio = key;
        return true;
    }

    // A pick from row's list kept for host, as the track, variant height or audio track it is.
    // Speed and loop aren't kept. True when it changed what's kept.
    bool keepPick(const std::string& host, Row row, const Biscotti::MediaElement& element, const Pick& pick)
    {
        int index = static_cast<int>(pick.value);
        switch (row) {
        case Row::Captions: return keepCaptionsCommand(host, element, index);
        case Row::Quality: return setQuality(host, index < 0 || index >= static_cast<int>(element.qualities.size()) ? 0 : element.qualities[index].height);
        case Row::Audio: return setAudio(host, audioKey(element, index));
        case Row::Speed:
        case Row::Loop: return false;
        }
        return false;
    }

    static constexpr size_t kMaxSites = 200;

private:
    bool room(const std::string& host) const { return m_picks.size() < kMaxSites || m_picks.count(host); }

    std::map<std::string, SitePicks> m_picks;
};

// A choice in row's list shown from shown, put to now (null when the element is gone) by send,
// which returns whether the element took the command. kept says whether sites changed.
template<typename Send>
Answer answer(Row row, const Biscotti::MediaElement& shown, const Biscotti::MediaElement* now, int choice, Send&& send, Sites& sites, const std::string& host,
    bool& kept)
{
    kept = false;
    if (!now)
        return Answer::None;
    auto out = pickShown(row, shown, *now, choice);
    if (!out.valid)
        return pick(row, shown, choice).valid ? Answer::Changed : Answer::None;
    if (!send(out))
        return Answer::Refused;
    kept = sites.keepPick(host, row, *now, out);
    return Answer::Applied;
}

} // namespace PlayerMenu
} // namespace BiscottiWeb
