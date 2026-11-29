// Mac checks for PlayerMenu.h: which rows a video gets, the quality list from a master playlist's
// variants (parsed by the engine's own Hls.cpp), the caption list from tracks, the speed list and
// its cap, what each pick asks of the element, a pick on a list that changed or that the element
// refused, and the per-site picks, when they apply, and their file.
//   player-menu-test

#include "../src/OwnText.h"

#include "PlayerMenu.h"

#include "Hls.h"

#include <cstdio>
#include <string>

using namespace BiscottiWeb::PlayerMenu;
using BiscottiWeb::ownText;

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    printf("%s %s\n", ok ? "  ok  " : "  FAIL", what);
    if (!ok)
        ++failures;
}

const char* const kMaster = "#EXTM3U\n"
                            "#EXT-X-STREAM-INF:BANDWIDTH=800000,RESOLUTION=640x360,CODECS=\"avc1.4d401e,mp4a.40.2\"\n"
                            "360.m3u8\n"
                            "#EXT-X-STREAM-INF:BANDWIDTH=3000000,RESOLUTION=1280x720,FRAME-RATE=30.000,CODECS=\"avc1.4d401f,mp4a.40.2\"\n"
                            "720.m3u8\n"
                            "#EXT-X-STREAM-INF:BANDWIDTH=4500000,RESOLUTION=1280x720,FRAME-RATE=60.000,CODECS=\"avc1.4d4020,mp4a.40.2\"\n"
                            "720p60.m3u8\n"
                            "#EXT-X-STREAM-INF:BANDWIDTH=1500000,RESOLUTION=854x480,CODECS=\"avc1.4d401e,mp4a.40.2\"\n"
                            "480.m3u8\n"
                            "#EXT-X-STREAM-INF:BANDWIDTH=1600000,RESOLUTION=854x480,CODECS=\"avc1.4d401e,mp4a.40.2\"\n"
                            "480b.m3u8\n";

Biscotti::MediaElement streamElement()
{
    std::vector<Media::Hls::Variant> variants;
    std::string error;
    Media::Hls::parseMaster(kMaster, "http://example.com/master.m3u8", variants, error);
    Biscotti::MediaElement element;
    element.video = true;
    for (auto& variant : variants)
        element.qualities.push_back({ variant.name, variant.width, variant.height, variant.bandwidth, variant.frameRate });
    element.quality = 0;
    element.autoQuality = true;
    return element;
}

// hasRows answers what rows() would, for the bar's menu button.
static void sameAsRows(const Biscotti::MediaElement& element, const char* what)
{
    check(hasRows(element) == !rows(element).empty(), what);
}

void rowsByVideo()
{
    printf("rows\n");
    Biscotti::MediaElement file;
    file.video = true;
    check(rows(file).empty(), "a file with no tracks has no menu");
    sameAsRows(file, "hasRows: no tracks");
    file.captionTracks = 1;
    file.captionInfo = { { "English", "en" } };
    check(rows(file) == std::vector<Row> { Row::Captions }, "one caption track gives the captions row");
    auto stream = streamElement();
    check(rows(stream) == std::vector<Row> { Row::Quality }, "a stream with variants gives the quality row");
    stream.maxRate = 2;
    check(rows(stream) == (std::vector<Row> { Row::Quality, Row::Speed }), "speed shows once the element plays other rates");
    stream.qualities.resize(1);
    stream.maxRate = 0;
    check(rows(stream).empty(), "one variant and every rate at 1: no menu");
    sameAsRows(stream, "hasRows: one variant");
    sameAsRows(streamElement(), "hasRows: variants");
    sameAsRows(file, "hasRows: a caption track");
    Biscotti::MediaElement audio = file;
    audio.video = false;
    check(rows(audio).empty(), "an <audio> has none");
    sameAsRows(audio, "hasRows: an <audio>");
}

void quality()
{
    printf("quality\n");
    auto element = streamElement();
    check(element.qualities.size() == 5, "the master's five variants");
    auto list = choices(Row::Quality, element, 1);
    check(list.labels.size() == 6 && list.labels[0] == ownText("Own_Player_AutoQualityCurrent", { ownText("Own_Player_Resolution", { "360", "" }) }) && list.chosen == 0, "Auto first, with what it plays now");
    check(list.labels[1] == ownText("Own_Player_Resolution", { "720", "60" }) && list.labels[2] == ownText("Own_Player_Resolution", { "720", "" }), "top first, the frame rate past 30 in the name");
    check(list.labels[3] == ownText("Own_Player_QualityBitrate", { ownText("Own_Player_Resolution", { "480", "" }), "1.6" }) && list.labels[4] == ownText("Own_Player_QualityBitrate", { ownText("Own_Player_Resolution", { "480", "" }), "1.5" }), "two of the same height carry their bit rate");
    check(list.labels[5] == ownText("Own_Player_Resolution", { "360", "" }), "the lowest last");
    check(rowLabel(Row::Quality, element, 1) == ownText("Own_Player_Quality", { ownText("Own_Player_AutoQualityCurrent", { ownText("Own_Player_Resolution", { "360", "" }) }) }), "the row says what it's on");

    auto picked = pick(Row::Quality, element, 2);
    check(picked.valid && picked.command == Biscotti::MediaCommand::SetQuality && picked.value == 1, "a pick asks for that variant by its index");
    check(pick(Row::Quality, element, 0).value == -1, "Auto hands the pick back to the player");
    check(!pick(Row::Quality, element, 6).valid, "past the end asks nothing");

    element.autoQuality = false;
    element.quality = 1;
    list = choices(Row::Quality, element, 1);
    check(list.labels[0] == ownText("Own_Player_AutoQuality") && list.chosen == 2, "picked by hand, the check moves to it");
}

void captions()
{
    printf("captions\n");
    Biscotti::MediaElement element;
    element.video = true;
    element.captionTracks = 4;
    element.captionTrack = -1;
    element.captionInfo = { { "English", "en" }, { "", "es" }, { "", "" }, { "English", "en-GB" } };
    auto list = choices(Row::Captions, element, 1);
    check(list.labels.size() == 5 && list.labels[0] == ownText("Own_Common_Off") && list.chosen == 0, "Off first and chosen while none shows");
    check(list.labels[1] == ownText("Own_Player_TrackLanguage", { "English", "en" }) && list.labels[4] == ownText("Own_Player_TrackLanguage", { "English", "en-GB" }), "two labels alike carry their languages");
    check(list.labels[2] == ownText("Own_Language_Spanish") && list.labels[3] == ownText("Own_Player_Track", { "3" }), "a language with no label, and neither");
    element.captionTrack = 1;
    check(choices(Row::Captions, element, 1).chosen == 2, "the showing track is chosen");
    check(rowLabel(Row::Captions, element, 1) == ownText("Own_Player_Captions", { ownText("Own_Language_Spanish") }), "and named in the row");
    auto picked = pick(Row::Captions, element, 0);
    check(picked.valid && picked.command == Biscotti::MediaCommand::Captions && picked.value == -1, "Off asks for no track");
    check(pick(Row::Captions, element, 3).value == 2, "a track by its place");
    check(!pick(Row::Captions, element, 5).valid, "past the end asks nothing");
}

void speed()
{
    printf("speed\n");
    check(speeds(0).empty() && speeds(1).size() == 3, "nothing past 1 while the element plays every rate at 1");
    check(speeds(1.5).back() == 1.5 && speeds(2).back() == 2 && speeds(4).back() == 2, "capped by the element's rate and at 2");
    Biscotti::MediaElement element;
    element.video = true;
    element.maxRate = 1.5;
    auto list = choices(Row::Speed, element, 1.25);
    check(list.labels.size() == 5 && list.labels[2] == ownText("Own_Player_NormalSpeed") && list.labels[0] == ownText("Own_Player_SpeedMultiplier", { "0.5" }) && list.chosen == 3, "0.5x to 1.5x, the rate now checked");
    auto picked = pick(Row::Speed, element, 4);
    check(picked.valid && picked.command == Biscotti::MediaCommand::Rate && picked.value == 1.5, "a pick sets playbackRate");
    element.maxRate = 2;
    check(speeds(2).size() == 6 && speeds(2)[4] == 1.5 && speeds(2)[5] == 2, "0.5, 0.75, 1, 1.25, 1.5 and 2, nothing between 1.5 and 2");
    check(rowLabel(Row::Speed, element, 0) == ownText("Own_Player_SpeedPaused") && choices(Row::Speed, element, 0).chosen == -1, "a page's rate 0 reads Paused with no row checked");
    check(rowLabel(Row::Speed, element, 1.5) == ownText("Own_Player_Speed", { ownText("Own_Player_SpeedMultiplier", { "1.5" }) }), "any other rate reads as itself");
}

void sites()
{
    printf("sites\n");
    Sites sites;
    sites.parse("www.youtube.com\tcaptions=en\tquality=720\r\nbroken\nvimeo.com\tcaptions=off\tquality=0\n\tquality=1\n");
    check(sites.find("www.youtube.com").captions == "en" && sites.find("www.youtube.com").quality == 720, "a site's line comes back");
    check(sites.find("vimeo.com").captions == "off" && sites.find("broken").captions.empty(), "off, and a line with nothing");
    check(sites.find("nowhere").captions.empty() && !sites.find("nowhere").quality, "an unknown site has no picks");
    check(!sites.setCaptions("vimeo.com", "off") && sites.setCaptions("vimeo.com", "fr"), "only a change counts");
    check(sites.setQuality("example.com", 480) && !sites.setCaptions("", "en"), "a new site, and no host keeps nothing");
    {
        Sites capped;
        check(!capped.setQuality("nochange.example", 0) && capped.size() == 0, "no change makes no entry");
        for (size_t at = 0; at < Sites::kMaxSites + 20; ++at)
            capped.setQuality("h" + std::to_string(at) + ".example", 720);
        check(capped.size() == Sites::kMaxSites, "sites past the cap aren't kept");
        check(capped.setQuality("h0.example", 480), "a kept site still changes at the cap");
        capped.clear();
        check(capped.size() == 0, "clear empties it");
    }
    Sites again;
    again.parse(sites.text());
    check(again.find("vimeo.com").captions == "fr" && again.find("example.com").quality == 480 && again.find("www.youtube.com").quality == 720,
        "the file text reads back the same");

    Biscotti::MediaElement element;
    element.video = true;
    element.captionTracks = 2;
    element.captionInfo = { { "Deutsch", "de" }, { "English", "en-US" } };
    check(rememberedTrack({ "en", 0, "" }, element) == 1, "en finds en-US");
    check(rememberedTrack({ "off", 0, "" }, element) == -1 && rememberedTrack({ "ja", 0, "" }, element) == -2 && rememberedTrack({ }, element) == -2,
        "off, a language it lacks, and no pick");
    check(captionsKey(element, 1) == "en-US" && captionsKey(element, -1) == "off", "what a pick is kept as");
    {
        Sites kept;
        check(kept.keepCaptionsCommand("one.example", element, -1) && kept.find("one.example").captions == "off", "the CC button turning captions off is kept");
        check(!kept.keepCaptionsCommand("one.example", element, -1) && kept.keepCaptionsCommand("one.example", element, 1)
            && kept.find("one.example").captions == "en-US", "turning them back on is kept, a repeat isn't a change");
        check(!kept.keepCaptionsCommand("", element, 1), "no host keeps nothing");
    }
    auto stream = streamElement();
    check(stream.qualities[rememberedQuality({ "", 720, "" }, stream)].frameRate == 60, "720 finds the best 720 variant");
    check(stream.qualities[rememberedQuality({ "", 600, "" }, stream)].bandwidth == 1600000, "600 finds the best under it");
    check(rememberedQuality({ "", 200, "" }, stream) == -1 && rememberedQuality({ }, stream) == -1, "none fits, or Auto");
}

void audioAndLoop()
{
    printf("audio and loop\n");
    Biscotti::MediaElement element;
    element.video = true;
    element.duration = 120;
    check(rows(element) == std::vector<Row> { Row::Loop }, "a file with an end has loop and nothing else");
    sameAsRows(element, "hasRows: loop only");
    element.duration = INFINITY;
    check(rows(element).empty(), "live has no loop");
    sameAsRows(element, "hasRows: live");
    element.duration = 120;
    element.audioInfo = { { "English", "en" }, { "Commentary", "en" }, { "", "fr" } };
    element.audioTrack = 1;
    element.captionTracks = 1;
    element.captionInfo = { { "English", "en" } };
    check(rows(element) == (std::vector<Row> { Row::Captions, Row::Audio, Row::Loop }), "audio follows captions, loop goes last");
    sameAsRows(element, "hasRows: audio tracks");
    auto list = choices(Row::Audio, element, 1);
    check(list.labels.size() == 3 && list.labels[0] == "English" && list.labels[2] == ownText("Own_Language_French") && list.chosen == 1, "the tracks by label, then language");
    check(rowLabel(Row::Audio, element, 1) == ownText("Own_Player_Audio", { "Commentary" }), "the row says the one playing");
    auto picked = pick(Row::Audio, element, 2);
    check(picked.valid && picked.command == Biscotti::MediaCommand::SetAudio && picked.value == 2, "a pick asks for that track");
    check(!pick(Row::Audio, element, 3).valid, "a pick past the end asks for nothing");
    element.audioInfo.resize(1);
    check(rows(element) == (std::vector<Row> { Row::Captions, Row::Loop }), "one track has no audio row");

    auto loop = choices(Row::Loop, element, 1);
    check(loop.labels == (std::vector<std::string> { ownText("Own_Common_Off"), ownText("Own_Common_On") }) && loop.chosen == 0, "loop is off or on");
    element.loop = true;
    check(rowLabel(Row::Loop, element, 1) == ownText("Own_Player_Loop", { ownText("Own_Common_On") }), "and says which");
    auto off = pick(Row::Loop, element, 0);
    check(off.valid && off.command == Biscotti::MediaCommand::Loop && off.value == 0, "Off takes the loop attribute off");

    element.audioInfo = { { "Deutsch", "de" }, { "English", "en-US" }, { "Director", "" } };
    check(rememberedAudio({ "", 0, "en" }, element) == 1, "en finds en-US");
    check(rememberedAudio({ "", 0, "Director" }, element) == 2, "a track with no language by its label");
    check(rememberedAudio({ "", 0, "ja" }, element) == -1 && rememberedAudio({ }, element) == -1, "a language it lacks, and no pick");
    check(audioKey(element, 0) == "de" && audioKey(element, 2) == "Director" && audioKey(element, 5).empty(), "what a pick is kept as");
    Sites sites;
    sites.parse("www.example.com\tcaptions=\tquality=0\taudio=de\n");
    check(sites.find("www.example.com").audio == "de", "audio= reads back");
    check(!sites.setAudio("www.example.com", "de") && sites.setAudio("other.net", "fr"), "only a change counts");
    Sites again;
    again.parse(sites.text());
    check(again.find("other.net").audio == "fr" && again.find("www.example.com").audio == "de", "an audio pick alone keeps its line");
}

// A track label is the page's own text, so a tab or a line break in one can't reach player.txt.
void hostileLabels()
{
    printf("hostile labels\n");
    Sites sites;
    check(!sites.setCaptions("a.example", "x\tquality=240") && !sites.setCaptions("a.example", "x\nb.example\tcaptions=y"), "captions keys with a tab or a line break aren't kept");
    check(!sites.setAudio("a.example", "x\tcaptions=en") && !sites.setAudio("a.example", "x\r"), "audio keys with a tab or a line break aren't kept");
    check(sites.text().empty(), "nothing was written for them");
    check(sites.setCaptions("a.example", "Director's cut") && sites.setAudio("a.example", "en"), "an ordinary label with a space and a quote is kept");
    Sites again;
    again.parse(sites.text());
    check(again.find("a.example").captions == "Director's cut" && again.find("a.example").quality == 0, "and reads back whole");
}


// A pick on a list that changed while it was open goes to the same track or variant it showed, or
// to nothing when that one is gone.
void changedList()
{
    printf("changed list\n");
    Biscotti::MediaElement shown;
    shown.video = true;
    shown.captionTracks = 2;
    shown.captionInfo = { { "English", "en" }, { "French", "fr" } };
    shown.audioInfo = { { "English", "en" }, { "French", "fr" } };
    shown.audioTrack = 0;
    auto now = shown;
    now.captionTracks = 3;
    now.captionInfo = { { "German", "de" }, { "English", "en" }, { "French", "fr" } };
    auto picked = pickShown(Row::Captions, shown, now, 2);
    check(picked.valid && picked.value == 2, "French shown second is French at its new place");
    check(pickShown(Row::Captions, shown, now, 0).value == -1, "Off stays off");
    now.captionTracks = 1;
    now.captionInfo = { { "English", "en" } };
    check(!pickShown(Row::Captions, shown, now, 2).valid, "a track gone since gives no pick");
    check(pickShown(Row::Captions, shown, shown, 1).value == 0, "an unchanged list picks by place");
    {
        // Two English tracks with the same label can't be told apart once the list changes.
        Biscotti::MediaElement twins;
        twins.audioInfo = { { "English", "en" }, { "English", "en" }, { "French", "fr" } };
        Biscotti::MediaElement reordered;
        reordered.audioInfo = { { "French", "fr" }, { "English", "en" }, { "English", "en" } };
        check(pickShown(Row::Audio, twins, twins, 1).value == 1, "twins on an unchanged list pick by place");
        check(!pickShown(Row::Audio, twins, reordered, 1).valid, "a twin on a changed list gives no pick");
        check(!pickShown(Row::Audio, twins, reordered, 0).valid, "nor the other twin");
        check(pickShown(Row::Audio, twins, reordered, 2).value == 0, "the one French track still moves with its place");
        Biscotti::MediaElement oneLeft;
        oneLeft.audioInfo = { { "English", "en" }, { "French", "fr" } };
        check(!pickShown(Row::Audio, twins, oneLeft, 1).valid, "one twin left can't say which it is");
    }

    now.audioInfo = { { "French", "fr" }, { "English", "en" } };
    picked = pickShown(Row::Audio, shown, now, 1);
    check(picked.valid && picked.command == Biscotti::MediaCommand::SetAudio && picked.value == 0, "audio follows the track, not the row");
    now.audioInfo.clear();
    check(!pickShown(Row::Audio, shown, now, 0).valid, "audio with its tracks gone gives no pick");

    auto stream = streamElement();
    auto later = stream;
    later.qualities.erase(later.qualities.begin());
    picked = pickShown(Row::Quality, stream, later, 1);
    check(picked.valid && later.qualities[static_cast<int>(picked.value)].height == 720 && later.qualities[static_cast<int>(picked.value)].frameRate == 60,
        "720p60 shown is 720p60 in the shorter list");
    check(!pickShown(Row::Quality, stream, later, 5).valid, "the 360p shown and gone gives no pick");
    check(pickShown(Row::Quality, stream, later, 0).value == -1, "Auto stays Auto");
    later.qualities.clear();
    check(!pickShown(Row::Quality, stream, later, 0).valid, "Auto on a source with no variants left gives no pick");

    Biscotti::MediaElement fast;
    fast.video = true;
    fast.maxRate = 2;
    auto slow = fast;
    slow.maxRate = 1.5;
    check(pickShown(Row::Speed, fast, slow, 4).value == 1.5 && !pickShown(Row::Speed, fast, slow, 5).valid, "a rate past the element's cap now gives no pick");
}

// A site's kept picks go to an element once something matches them, and again for a new source.
void sitePicksOverTime()
{
    printf("site picks over time\n");
    SitePicks picks;
    picks.captions = "fr";
    picks.audio = "fr";
    picks.quality = 480;
    Biscotti::MediaElement element;
    element.video = true;
    unsigned done = 0;
    check(sitePicks(picks, element, done).empty() && !done, "nothing to pick from, nothing had");
    element.captionTracks = 1;
    element.captionInfo = { { "English", "en" } };
    check(sitePicks(picks, element, done).empty() && !(done & kSitePickCaptions), "English alone doesn't use up the French pick");
    element.captionTracks = 2;
    element.captionInfo.push_back({ "French", "fr" });
    auto asked = sitePicks(picks, element, done);
    check(asked.size() == 1 && asked[0].command == Biscotti::MediaCommand::Captions && asked[0].value == 1 && (done & kSitePickCaptions),
        "French arriving later still gets it");
    check(sitePicks(picks, element, done).empty(), "and only once");

    element.audioInfo = { { "English", "en" }, { "Spanish", "es" } };
    element.audioTrack = 0;
    check(sitePicks(picks, element, done).empty() && !(done & kSitePickAudio), "audio waits for a French track too");
    element.audioInfo.push_back({ "French", "fr" });
    asked = sitePicks(picks, element, done);
    check(asked.size() == 1 && asked[0].command == Biscotti::MediaCommand::SetAudio && asked[0].value == 2, "and takes it when it comes");

    auto stream = streamElement();
    unsigned streamDone = 0;
    asked = sitePicks(picks, stream, streamDone);
    check(asked.size() == 1 && asked[0].command == Biscotti::MediaCommand::SetQuality && stream.qualities[static_cast<int>(asked[0].value)].height == 480,
        "quality goes to the variant at or under the lines kept");

    element.captionTracks = 0;
    element.captionInfo.clear();
    element.audioInfo.clear();
    check(sitePicks(picks, element, done).empty() && !(done & (kSitePickCaptions | kSitePickAudio)), "a new source's empty lists take the picks back");
    element.captionTracks = 1;
    element.captionInfo = { { "French", "fr" } };
    element.captionTrack = -1;
    asked = sitePicks(picks, element, done);
    check(asked.size() == 1 && asked[0].value == 0, "and its French track gets the pick again");

    element.captionTrack = 0;
    unsigned fresh = 0;
    check(sitePicks(picks, element, fresh).empty() && (fresh & kSitePickCaptions), "a pick the element already shows asks nothing");
}

// A kept pick the element refused is asked again once it's further along, and not before.
void sitePickRefusals()
{
    printf("site pick refusals\n");
    SitePicks picks;
    picks.audio = "fr";
    Biscotti::MediaElement element;
    element.video = true;
    element.readyState = 1;
    element.audioInfo = { { "English", "en" }, { "French", "fr" } };
    element.audioTrack = 0;
    SitePickState state;
    auto asked = sitePicks(picks, element, state);
    check(asked.size() == 1 && asked[0].command == Biscotti::MediaCommand::SetAudio, "the pick is asked");
    sitePickRefused(state, asked[0].command, element);
    check(sitePicks(picks, element, state).empty(), "not again at the same readyState");
    element.readyState = 3;
    asked = sitePicks(picks, element, state);
    check(asked.size() == 1 && asked[0].value == 1, "asked again once the element is further along");
    check(sitePicks(picks, element, state).empty() && !state.refused, "and once it took it, never again");
    sitePickRefused(state, Biscotti::MediaCommand::SetAudio, element);
    element.readyState = 4;
    check(sitePicks(picks, element, state).size() == 1, "refused at 3, asked at 4");
    sitePickRefused(state, Biscotti::MediaCommand::SetAudio, element);
    check(sitePicks(picks, element, state).empty(), "refused at 4 is the last try");
    element.audioInfo.clear();
    check(sitePicks(picks, element, state).empty() && !state.refused && !state.done, "a new source clears the refusal");
}


// A list's answer goes to the element first, and the site keeps only a pick the element took.
void answers()
{
    printf("answers\n");
    Biscotti::MediaElement shown;
    shown.video = true;
    shown.audioInfo = { { "English", "en" }, { "French", "fr" } };
    shown.audioTrack = 0;
    Sites sites;
    bool kept = true;
    int sent = 0;
    auto refuse = [&](const Pick&) { ++sent; return false; };
    auto take = [&](const Pick&) { ++sent; return true; };
    check(answer(Row::Audio, shown, &shown, 1, refuse, sites, "example.com", kept) == Answer::Refused && sent == 1, "a refused audio switch says so");
    check(!kept && sites.find("example.com").audio.empty(), "and isn't kept for the site");
    check(answer(Row::Audio, shown, &shown, 1, take, sites, "example.com", kept) == Answer::Applied && kept, "a taken one is kept");
    check(sites.find("example.com").audio == "fr", "as its language");
    check(answer(Row::Audio, shown, nullptr, 1, take, sites, "example.com", kept) == Answer::None && sent == 2, "an element gone asks nothing");
    check(answer(Row::Audio, shown, &shown, -1, take, sites, "example.com", kept) == Answer::None && sent == 2, "a list closed asks nothing");
    auto later = shown;
    later.audioInfo = { { "English", "en" } };
    check(answer(Row::Audio, shown, &later, 1, take, sites, "example.com", kept) == Answer::Changed && sent == 2, "a track gone since shows the list again");

    auto stream = streamElement();
    check(answer(Row::Quality, stream, &stream, 3, take, sites, "example.com", kept) == Answer::Applied && sites.find("example.com").quality == 480,
        "a quality taken keeps its lines");
    check(answer(Row::Quality, stream, &stream, 1, refuse, sites, "example.com", kept) == Answer::Refused && sites.find("example.com").quality == 480,
        "a refused one leaves the lines kept before");
    check(sitePickBit(Row::Speed) == 0 && sitePickBit(Row::Audio) == kSitePickAudio, "speed has no site pick");
}

} // namespace

int main()
{
    rowsByVideo();
    quality();
    captions();
    speed();
    sites();
    audioAndLoop();
    hostileLabels();
    changedList();
    sitePicksOverTime();
    sitePickRefusals();
    answers();
    printf("%s\n", failures ? "player-menu-test: FAILED" : "player-menu-test: all passed");
    return failures ? 1 : 0;
}
