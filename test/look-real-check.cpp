// Look over a real copy of the console's browser title and a packed folder, on the Mac: everything
// Biscotti Web asks for, the textures its layouts draw with and its sounds, read once from the title only
// and once from the packed folder only, then compared asset by asset. Fails when either source is
// missing something the other has, or they differ. Writes the title's globe as straight RGBA for
// look-real.py to compare with the packed PNG.
//   look-real-check <folder holding 1001210a/content> <packed folder> <globe.rgba>

#include "../src/Look.h"
#include "../src/UiSounds.h"
#include "../src/UiTextures.h"
#include "LayoutList.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iterator>
#include <string>
#include <vector>

using namespace BiscottiWeb;
using Present::Asset;
using Present::AssetSource;

namespace {

int failures = 0;

void fail(const std::string& what)
{
    ++failures;
    printf("FAIL %s\n", what.c_str());
}

struct Side {
    Present::StdioAssetFiles title;
    Present::StdioAssetFiles packed;
    Look look { title, packed };
    double ms { 0 };

    Side(const std::string& titles, const std::string& folder, AssetSource source, const LookRequest& asked)
        : title(titles)
        , packed(folder)
    {
        LookRequest request = asked;
        request.source = source;
        request.log = [](const std::string& line) { printf("  %s\n", line.c_str()); };
        auto started = std::chrono::steady_clock::now();
        look.load(request);
        ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    }
};

} // namespace

int main(int argc, char** argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: look-real-check <folder holding 1001210a/content> <packed folder> <globe.rgba>\n");
        return 2;
    }
    std::string titles = std::string(argv[1]) + "/";
    std::string packedFolder = std::string(argv[2]) + "/";

    // As Session::run asks: the packaged layouts' textures and SettingsScreen's extra one, and every
    // UI sound.
    LookRequest request;
    std::vector<int> ids = layoutTextures(kPackagedLayouts, std::size(kPackagedLayouts), { browser_ui::Tex_Config_googleS_q });
    request.textures = textureFiles(ids);
    for (const char* name : kSoundNames)
        request.sounds.push_back(name);

    printf("title only:\n");
    Side title(titles, packedFolder, AssetSource::Title, request);
    printf("packed only:\n");
    Side packed(titles, packedFolder, AssetSource::Packed, request);

    size_t titleTextures = 0, packedTextures = 0, sameTextures = 0, titleTextureBytes = 0, packedTextureBytes = 0;
    for (const std::string& file : request.textures) {
        const Asset* a = title.look.texture(file);
        const Asset* b = packed.look.texture(file);
        titleTextures += a != nullptr;
        packedTextures += b != nullptr;
        titleTextureBytes += a ? a->bytes.size() : 0;
        packedTextureBytes += b ? b->bytes.size() : 0;
        if (a && b && a->bytes == b->bytes)
            ++sameTextures;
        else
            fail("texture " + file + (a ? "" : " not in the title") + (b ? "" : " not packed") + (a && b ? " differs" : ""));
    }
    size_t titleSounds = 0, packedSounds = 0, sameSounds = 0, frames = 0;
    for (const std::string& event : request.sounds) {
        const Asset* a = title.look.sound(event);
        const Asset* b = packed.look.sound(event);
        titleSounds += a != nullptr;
        packedSounds += b != nullptr;
        if (a && b && a->rate == b->rate && a->samples == b->samples) {
            ++sameSounds;
            frames += a->samples.size();
        } else
            fail("sound " + event + (a ? "" : " not in the title") + (b ? "" : " not packed") + (a && b ? " differs" : ""));
    }
    std::string from;
    const char* const kFolder = "/nonexistent/biscottiweb/browser";
    auto same = [&](const char* what, const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
        bool ok = !a.empty() && a == b;
        if (!ok)
            fail(std::string(what) + (a.empty() ? " not in the title" : "") + (b.empty() ? " not packed" : "") + " or differs");
        printf("%-12s title %zu bytes, packed %zu bytes, %s\n", what, a.size(), b.size(), ok ? "the same" : "NOT the same");
    };
    same("Skin.dat", title.look.skin(kFolder, from), packed.look.skin(kFolder, from));
    std::string titleCss = title.look.userCss(kFolder, from);
    std::string packedCss = packed.look.userCss(kFolder, from);
    same("UserCss.dat", std::vector<uint8_t>(titleCss.begin(), titleCss.end()), std::vector<uint8_t>(packedCss.begin(), packedCss.end()));
    std::string titleError = title.look.errorTemplate();
    std::string packedError = packed.look.errorTemplate();
    same("error.html", std::vector<uint8_t>(titleError.begin(), titleError.end()), std::vector<uint8_t>(packedError.begin(), packedError.end()));
    const Asset* titleAudio = title.look.audioOnly();
    const Asset* packedAudio = packed.look.audioOnly();
    same("AudioOnly", titleAudio ? titleAudio->bytes : std::vector<uint8_t>(), packedAudio ? packedAudio->bytes : std::vector<uint8_t>());

    const Asset* globe = title.look.favicon();
    SiteIcon icon;
    if (!globe || globe->format != Present::AssetFormat::Bflim || !bflimIcon(globe->bytes.data(), globe->bytes.size(), icon))
        fail("the title's globe didn't decode");
    else {
        FILE* file = fopen(argv[3], "wb");
        for (uint32_t pixel : icon.pixels) {
            uint32_t a = pixel >> 24;
            auto straight = [&](int shift) { return static_cast<uint8_t>(a ? std::min<uint32_t>(255, ((pixel >> shift) & 0xff) * 255 / a) : 0); };
            uint8_t rgba[4] = { straight(16), straight(8), straight(0), static_cast<uint8_t>(a) };
            fwrite(rgba, 1, 4, file);
        }
        fclose(file);
        printf("globe        title BFLIM %zu bytes, %dx%d decoded to %s\n", globe->bytes.size(), icon.width, icon.height, argv[3]);
    }
    const Asset* packedGlobe = packed.look.favicon();
    if (!packedGlobe || packedGlobe->format != Present::AssetFormat::Png)
        fail("no packed globe");

    printf("textures     asked %zu, title %zu (%zu bytes), packed %zu (%zu bytes), the same %zu\n", request.textures.size(), titleTextures,
        titleTextureBytes, packedTextures, packedTextureBytes, sameTextures);
    printf("sounds       asked %zu, title %zu, packed %zu, the same %zu (%zu frames)\n", request.sounds.size(), titleSounds, packedSounds,
        sameSounds, frames);
    printf("load         title %.0f ms, packed %.0f ms\n", title.ms, packed.ms);
    if (failures) {
        printf("look-real-check: %d failed\n", failures);
        return 1;
    }
    printf("look-real-check: every asset Biscotti Web asks for is in both, the same\n");
    return 0;
}
