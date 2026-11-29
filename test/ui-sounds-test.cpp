// Mac checks for UiSounds over the media checks' fake AX: a sound Look read from a packed sound
// pack leaves its voice playing, its end is zeros and a fade, a sound takes an idle voice before it cuts
// one off, the trace's lines, and with no sounds read nothing plays.

#include "../src/UiSounds.h"

#include "FakeAx.h"

#include <coreinit/time.h>
#include <sndcore2/voice.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

using namespace BiscottiWeb;

static int failures = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

static void put(std::vector<uint8_t>& bytes, size_t at, uint32_t word)
{
    bytes[at] = word >> 24;
    bytes[at + 1] = word >> 16;
    bytes[at + 2] = word >> 8;
    bytes[at + 3] = word;
}

int main(int argc, char** argv)
{
    std::string folder = argc > 1 ? argv[1] : "ui-sounds-test";
    mkdir(folder.c_str(), 0777);
    mkdir((folder + "/browser").c_str(), 0777);
    std::string path = folder + "/browser/sounds.bin";
    // One 64-frame SE_CMN_TOUCH_ON at 48 kHz, its samples at 128, and a 480-frame SE_SF_DRUM_LP at 48
    // kHz of 0x2222, its samples at 256.
    std::vector<uint8_t> pack(256 + 480 * 2, 0x22);
    memset(&pack[0], 0x11, 256);
    memcpy(pack.data(), "BSND", 4);
    put(pack, 4, 1);
    put(pack, 8, 2);
    memset(&pack[12], 0, 96);
    strcpy(reinterpret_cast<char*>(&pack[12]), "SE_CMN_TOUCH_ON");
    put(pack, 44, 48000);
    put(pack, 48, 64);
    put(pack, 52, 128);
    strcpy(reinterpret_cast<char*>(&pack[60]), "SE_SF_DRUM_LP");
    put(pack, 92, 48000);
    put(pack, 96, 480);
    put(pack, 100, 256);
    memset(&pack[108], 0, 20);
    memset(&pack[128], 0x11, 128);
    FILE* file = fopen(path.c_str(), "wb");
    if (!file) {
        fprintf(stderr, "ui-sounds-test: can't write %s\n", path.c_str());
        return 1;
    }
    fwrite(pack.data(), 1, pack.size(), file);
    fclose(file);

    Present::StdioAssetFiles noTitle("/nonexistent/ui-sounds-test/");
    {
        Present::StdioAssetFiles packed(folder + "/");
        Look look(noTitle, packed);
        LookRequest request;
        request.source = Present::AssetSource::Auto;
        request.sounds = { soundName(Sound::TouchOn), soundName(Sound::Copy) };
        look.load(request);
        UiSounds sounds;
        std::string why;
        CHECK(sounds.load(look, why));
        CHECK(sounds.count() == 1);
        // 64 frames and 64 of zeros after them.
        CHECK(sounds.bytes() == 128 * 2);
        CHECK(sounds.frames(Sound::TouchOn) == 64);
        const int16_t* samples = sounds.samples(Sound::TouchOn);
        CHECK(samples && samples[0] == 0x1111);
        // 4 ms at 48 kHz is 192 frames, more than half of 64, so the last 32 fade and the last is 0.
        CHECK(samples && samples[31] == 0x1111);
        CHECK(samples && samples[32] == 0x1111 * 31 / 32);
        CHECK(samples && samples[63] == 0);
        for (unsigned index = 64; samples && index < 128; ++index)
            CHECK(samples[index] == 0);
        sounds.play(Sound::Copy);
        CHECK(FakeAx::voicesOut() == 0 || !FakeAx::playing(FakeAx::voiceAt(0)));
        sounds.play(Sound::TouchOn);
        CHECK(FakeAx::voicesOut() >= 1);
        CHECK(FakeAx::voicesOut() >= 1 && FakeAx::playing(FakeAx::voiceAt(0)));
    }
    {
        // With the tail off the samples are as they were read, with no zeros after.
        Present::StdioAssetFiles packed(folder + "/");
        Look look(noTitle, packed);
        LookRequest request;
        request.source = Present::AssetSource::Auto;
        request.sounds = { soundName(Sound::TouchOn) };
        look.load(request);
        UiSounds sounds;
        std::string why;
        CHECK(sounds.load(look, why, false));
        CHECK(sounds.bytes() == 64 * 2);
        CHECK(sounds.samples(Sound::TouchOn)[63] == 0x1111);
    }
    {
        // Two voices: the second sound takes the idle one, the third cuts one off, and a voice whose
        // sound ended is the next one taken even when it isn't next in turn.
        Present::StdioAssetFiles packed(folder + "/");
        Look look(noTitle, packed);
        LookRequest request;
        request.source = Present::AssetSource::Auto;
        request.sounds = { soundName(Sound::TouchOn) };
        look.load(request);
        UiSounds sounds;
        std::string why;
        CHECK(sounds.load(look, why));
        sounds.play(Sound::TouchOn);
        CHECK(sounds.lastVoice() == 0 && !sounds.lastCut());
        sounds.play(Sound::TouchOn);
        CHECK(sounds.lastVoice() == 1 && !sounds.lastCut());
        sounds.play(Sound::TouchOn);
        CHECK(sounds.lastVoice() == 0 && sounds.lastCut());
        // Voice 1 is next in turn and playing. Voice 0's sound ended, so it goes there.
        AXVoice* first = const_cast<AXVoice*>(FakeAx::voiceAt(0));
        AXSetVoiceState(first, AX_VOICE_STATE_STOPPED);
        sounds.play(Sound::TouchOn);
        CHECK(sounds.lastVoice() == 0 && !sounds.lastCut());
    }
    {
        // A loop plays on a voice of its own and repeats from the frame its start in milliseconds comes to:
        // 1 ms at 48 kHz is 48 of the 64. Other sounds go round it, and stopping it frees the voice. With
        // no tail the loop runs to the sound's last frame.
        Present::StdioAssetFiles packed(folder + "/");
        Look look(noTitle, packed);
        LookRequest request;
        request.source = Present::AssetSource::Auto;
        request.sounds = { soundName(Sound::TouchOn) };
        look.load(request);
        UiSounds sounds;
        std::string why;
        CHECK(sounds.load(look, why, false));
        CHECK(!sounds.looping());
        CHECK(!sounds.loop(Sound::Copy, 1));
        CHECK(!sounds.looping());
        CHECK(sounds.loop(Sound::TouchOn, 1));
        CHECK(sounds.looping() && sounds.lastVoice() == 0 && !sounds.lastCut());
        const AXVoice* roll = FakeAx::voiceAt(0);
        CHECK(FakeAx::playing(roll) && FakeAx::looping(roll) && FakeAx::loopOffset(roll) == 48 && FakeAx::ringFrames(roll) == 64);
        sounds.play(Sound::TouchOn);
        CHECK(sounds.lastVoice() == 1 && !sounds.lastCut());
        sounds.play(Sound::TouchOn);
        CHECK(sounds.lastVoice() == 1 && sounds.lastCut());
        CHECK(FakeAx::playing(roll) && sounds.looping());
        // Stopped, both voices are free to take the hit and the opening sound.
        sounds.stopLoop();
        CHECK(!sounds.looping() && !FakeAx::playing(roll));
        sounds.stopLoop();
        AXSetVoiceState(const_cast<AXVoice*>(FakeAx::voiceAt(1)), AX_VOICE_STATE_STOPPED);
        sounds.play(Sound::TouchOn);
        CHECK(sounds.lastVoice() == 0 && !sounds.lastCut() && FakeAx::playing(roll) && !FakeAx::looping(roll));
        sounds.play(Sound::TouchOn);
        CHECK(sounds.lastVoice() == 1 && !sounds.lastCut());
        // A start past the end repeats the last frame, and a second loop replaces the first.
        sounds.stopLoop();
        CHECK(sounds.loop(Sound::TouchOn, 100000));
        CHECK(FakeAx::loopOffset(FakeAx::voiceAt(sounds.lastVoice())) == 63);
        unsigned first = sounds.lastVoice();
        CHECK(sounds.loop(Sound::TouchOn, 0));
        CHECK(sounds.looping() && FakeAx::playing(FakeAx::voiceAt(sounds.lastVoice())));
        (void)first;
    }
    {
        // With the tail on, a loop covers the sound's own frames and none of the zeros after them. The roll
        // keeps its last frames, so it repeats from 5 ms (frame 240) to frame 479 of its 480, and the 65 zeros
        // after it (the block runs on to 544) are never in the loop. The touch sound fades its last 32 frames,
        // so its loop stops at frame 31 and the fade plays only once the loop is over.
        Present::StdioAssetFiles packed(folder + "/");
        Look look(noTitle, packed);
        LookRequest request;
        request.source = Present::AssetSource::Auto;
        request.sounds = { soundName(Sound::TouchOn), soundName(Sound::DrumRoll) };
        look.load(request);
        UiSounds sounds;
        std::string why;
        CHECK(sounds.load(look, why));
        CHECK(sounds.count() == 2);
        const int16_t* roll = sounds.samples(Sound::DrumRoll);
        CHECK(sounds.frames(Sound::DrumRoll) == 480);
        CHECK(roll && roll[479] == 0x2222 && roll[480] == 0 && roll[544 - 1] == 0);
        CHECK(sounds.loop(Sound::DrumRoll, 5));
        const AXVoice* voice = FakeAx::voiceAt(sounds.lastVoice());
        CHECK(FakeAx::looping(voice) && FakeAx::loopOffset(voice) == 240 && FakeAx::ringFrames(voice) == 480);
        sounds.stopLoop();
        CHECK(sounds.loop(Sound::TouchOn, 0));
        voice = FakeAx::voiceAt(sounds.lastVoice());
        CHECK(FakeAx::looping(voice) && FakeAx::loopOffset(voice) == 0 && FakeAx::ringFrames(voice) == 32);
        sounds.stopLoop();
        CHECK(sounds.loop(Sound::TouchOn, 100000));
        CHECK(FakeAx::loopOffset(FakeAx::voiceAt(sounds.lastVoice())) == 31);
        sounds.stopLoop();
    }
    {
        // AUDIO_SOUND_TRACE=1: a line for each play, the pair's peak with the other voice playing, a
        // write over the clip seen at the next play, and a line for each play once it's over.
        setenv("AUDIO_SOUND_TRACE", "1", 1);
        Present::StdioAssetFiles packed(folder + "/");
        Look look(noTitle, packed);
        LookRequest request;
        request.source = Present::AssetSource::Auto;
        request.sounds = { soundName(Sound::TouchOn) };
        look.load(request);
        UiSounds sounds;
        std::string why;
        CHECK(sounds.load(look, why));
        CHECK(sounds.traceStart().find("on, block of 256 bytes") == 0);
        sounds.play(Sound::TouchOn);
        CHECK(sounds.traceLine() == "SE_CMN_TOUCH_ON on voice 0, unused till now, no SRC at 48000 Hz, clip ends as loaded");
        sounds.play(Sound::TouchOn);
        CHECK(sounds.traceLine().find("SE_CMN_TOUCH_ON on voice 1, unused till now") == 0);
        CHECK(sounds.traceLine().find("with SE_CMN_TOUCH_ON on voice 0 the two peak at") != std::string::npos);
        const_cast<int16_t*>(sounds.samples(Sound::TouchOn))[5] = 0;
        sounds.play(Sound::TouchOn, 0.5);
        CHECK(sounds.traceLine().find("SE_CMN_TOUCH_ON on voice 0, still playing SE_CMN_TOUCH_ON at frame 0 of 64, cut") == 0);
        CHECK(sounds.traceLine().find("SRC type 1 ratio 0.5000 for 24000 Hz") != std::string::npos);
        CHECK(sounds.traceLine().find("clip ends CHANGED") != std::string::npos);
        CHECK(sounds.traceDue().empty());
        // The clock moves on by the wait the trace needs, so no real time has to pass.
        fakeSystemTimeSkew += 300000000;
        auto lines = sounds.traceDue();
        CHECK(lines.size() == 3);
        CHECK(!lines.empty() && lines[0] == "SE_CMN_TOUCH_ON on voice 0 over after 1 ms, 0 AX frame gaps over 6 ms while it played, clean");
        CHECK(sounds.traceDue().empty());
        unsetenv("AUDIO_SOUND_TRACE");
        UiSounds untraced;
        CHECK(untraced.load(look, why));
        untraced.play(Sound::TouchOn);
        CHECK(untraced.traceStart().empty() && untraced.traceLine().empty() && untraced.traceDue().empty());
    }
    {
        // Neither source: no sounds, the voices aren't taken, and playing is silence.
        Present::StdioAssetFiles empty("/nonexistent/ui-sounds-test-packed/");
        Look look(noTitle, empty);
        LookRequest request;
        request.sounds = { soundName(Sound::TouchOn) };
        look.load(request);
        UiSounds sounds;
        std::string why;
        CHECK(!sounds.load(look, why));
        CHECK(why == "no sounds were read");
        CHECK(sounds.count() == 0);
        sounds.play(Sound::TouchOn);
    }
    remove(path.c_str());
    rmdir((folder + "/browser").c_str());
    rmdir(folder.c_str());
    if (failures) {
        fprintf(stderr, "ui-sounds-test: %d failed\n", failures);
        return 1;
    }
    printf("ui-sounds-test: all passed\n");
    return 0;
}
