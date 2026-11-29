// Mac checks of CurtainTrace.h: the lines of a quiet show, a gap, a wrap, the AX count, the cap, and
// logs of the three stalls the options report names, written to the folder given as the argument
// for curtain-trace-test.py to read.
#include "../src/CurtainTrace.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

enum class Case { Quiet, Stall, Draw, Ax };

// A show of 4 s at 60 frames a second with the voice at 48000 Hz and AX at 333 frames a second.
// The case decides what happens from t=1000 ms: a 120 ms main loop gap with the offset standing
// still (Stall), the same gap with the offset going on (Draw), or 2 s with the offset standing
// still and the frames on time (Ax).
static std::vector<std::string> show(Case which, size_t* lineCount = nullptr)
{
    std::vector<std::string> out;
    CurtainTrace trace;
    double now = 50000;
    const double begin = now;
    const double loopEnd = 2678.6 * 48;
    double offset = 0;
    double axCount = 100;
    trace.begin(now, 48000, 2678.6, 100, out);
    bool gapped = false;
    while (now - begin < 4000) {
        double step = 1000.0 / 60;
        double audio = step;
        double t = now - begin;
        if (which == Case::Stall && !gapped && t >= 1000) {
            gapped = true;
            step = 120;
            audio = 0;
        }
        if (which == Case::Draw && !gapped && t >= 1000) {
            gapped = true;
            step = 120;
            audio = 120;
        }
        if (which == Case::Ax && t >= 1000 && t < 3000)
            audio = 0;
        now += step;
        offset += audio * 48;
        if (offset >= loopEnd)
            offset -= loopEnd - 2678.6 * 48 * 0.3;
        axCount += step * 0.333;
        trace.frame(now, (now - begin) / (1000.0 / 60), static_cast<int64_t>(offset), static_cast<uint32_t>(axCount), out);
    }
    trace.end(now, out);
    if (lineCount)
        *lineCount = out.size();
    return out;
}

static bool has(const std::vector<std::string>& lines, const char* start)
{
    for (const std::string& line : lines) {
        if (line.compare(0, std::string(start).size(), start) == 0)
            return true;
    }
    return false;
}

int main(int argc, char** argv)
{
    std::vector<std::string> quiet = show(Case::Quiet);
    CHECK(quiet.front() == "ctrace start rate=48000 loop=2679");
    CHECK(quiet.back() == "ctrace end t=4017");
    CHECK(!has(quiet, "ctrace gap"));
    CHECK(has(quiet, "ctrace v 17:"));
    CHECK(has(quiet, "ctrace wrap"));
    CHECK(has(quiet, "ctrace ax 338 in 1017"));
    CHECK(!has(quiet, "ctrace capped"));
    // 4 s at 60 fps is 240 samples, 10 to a line.
    size_t sampleLines = 0;
    for (const std::string& line : quiet)
        sampleLines += line.compare(0, 9, "ctrace v ") == 0;
    CHECK(sampleLines >= 23 && sampleLines <= 26);

    CHECK(has(show(Case::Stall), "ctrace gap 120 t=1017 f=61.0") || has(show(Case::Stall), "ctrace gap 120"));

    // A cap: gaps on every frame cannot pass 20 lines a second, and the count comes out after.
    std::vector<std::string> flood;
    CurtainTrace trace;
    double now = 0;
    trace.begin(now, 48000, 2678.6, 0, flood);
    for (int index = 0; index < 100; ++index) {
        now += 30;
        trace.frame(now, now / 16.67, -1, 0, flood);
    }
    size_t firstSecond = 0;
    for (const std::string& line : flood)
        firstSecond += line.compare(0, 11, "ctrace gap ") == 0;
    CHECK(firstSecond <= 3 * CurtainTrace::kMaxLinesPerSecond + 5);
    CHECK(has(flood, "ctrace capped"));
    std::vector<std::string> before;
    CurtainTrace idle;
    idle.frame(1, 0, 5, 0, before);
    CHECK(before.empty());

    if (argc > 1) {
        const char* names[] = { "stall", "draw", "ax" };
        const Case cases[] = { Case::Stall, Case::Draw, Case::Ax };
        for (int index = 0; index < 3; ++index) {
            std::string path = std::string(argv[1]) + "/" + names[index] + ".log";
            FILE* file = std::fopen(path.c_str(), "w");
            if (!file) {
                std::printf("can't write %s\n", path.c_str());
                return 1;
            }
            // The way the syslog carries them: other lines around, a prefix on ours.
            std::fprintf(file, "I [biscottiweb] curtain: X down, curtain closed, show on\n");
            for (const std::string& line : show(cases[index]))
                std::fprintf(file, "[0123.456] biscottiweb: %s\n", line.c_str());
            std::fprintf(file, "I [biscottiweb] curtain show: over\n");
            std::fclose(file);
        }
    }
    if (failures)
        return 1;
    std::printf("curtain-trace-test: ok\n");
    return 0;
}
