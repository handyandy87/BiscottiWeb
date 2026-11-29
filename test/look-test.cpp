// Mac checks for Look over fake files in place of the console's browser title and the packed
// folder: BISCOTTI_WEB_NATIVE_ASSETS's values, the title found, the title missing one asset, no
// title, packed only and neither, each with what falls back to plain and the line it logs, the SD
// card's copies of Skin.dat and UserCss.dat, and the globe's BFLIM decoding.

#include "../src/Look.h"

#include <zlib.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

using namespace BiscottiWeb;
using Present::AssetSource;

static int failures = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

namespace {

using Bytes = std::vector<uint8_t>;

void put32(Bytes& v, size_t at, uint32_t x)
{
    v[at] = x >> 24;
    v[at + 1] = x >> 16;
    v[at + 2] = x >> 8;
    v[at + 3] = x;
}

void put16(Bytes& v, size_t at, uint16_t x)
{
    v[at] = x >> 8;
    v[at + 1] = x;
}

void align(Bytes& v, size_t to)
{
    while (v.size() % to)
        v.push_back(0);
}

Bytes text(const char* string)
{
    return Bytes(string, string + strlen(string));
}

struct File {
    std::string name;
    Bytes data;
};

// A SARC with the files in it, as the browser's layout archives are.
Bytes makeSarc(const std::vector<File>& files)
{
    size_t count = files.size();
    Bytes v(0x20 + count * 16 + 8, 0);
    memcpy(v.data(), "SARC\0\x14\xfe\xff", 8);
    memcpy(v.data() + 0x14, "SFAT", 4);
    put16(v, 0x18, 0xc);
    put16(v, 0x1a, static_cast<uint16_t>(count));
    put32(v, 0x1c, 0x65);
    size_t sfnt = 0x20 + count * 16;
    memcpy(v.data() + sfnt, "SFNT", 4);
    put16(v, sfnt + 4, 8);
    size_t names = v.size();
    std::vector<size_t> nameAt;
    for (const File& file : files) {
        nameAt.push_back(v.size() - names);
        v.insert(v.end(), file.name.begin(), file.name.end());
        v.push_back(0);
        align(v, 4);
    }
    align(v, 0x80);
    size_t data = v.size();
    put32(v, 12, static_cast<uint32_t>(data));
    for (size_t i = 0; i < count; ++i) {
        size_t begin = v.size() - data;
        v.insert(v.end(), files[i].data.begin(), files[i].data.end());
        size_t node = 0x20 + i * 16;
        put32(v, node, static_cast<uint32_t>(i * 7919));
        put32(v, node + 4, 0x01000000 | static_cast<uint32_t>(nameAt[i] / 4));
        put32(v, node + 8, static_cast<uint32_t>(begin));
        put32(v, node + 12, static_cast<uint32_t>(v.size() - data));
        align(v, 0x80);
    }
    put32(v, 8, static_cast<uint32_t>(v.size()));
    return v;
}

// An .oma pack: the files end to end, then their table, zlib compressed.
Bytes makePack(const std::vector<File>& files)
{
    Bytes v;
    std::vector<std::pair<size_t, size_t>> placed;
    for (const File& file : files) {
        align(v, 0x100);
        placed.push_back({ v.size(), file.data.size() });
        v.insert(v.end(), file.data.begin(), file.data.end());
    }
    align(v, 4);
    size_t table = v.size();
    v.resize(table + 4 + files.size() * 16, 0);
    put32(v, table, static_cast<uint32_t>(files.size()));
    size_t names = v.size();
    for (size_t i = 0; i < files.size(); ++i) {
        size_t entry = table + 4 + i * 16;
        put32(v, entry, static_cast<uint32_t>(files[i].name.size() + 1));
        put32(v, entry + 4, static_cast<uint32_t>(v.size() - names));
        put32(v, entry + 8, static_cast<uint32_t>(placed[i].first));
        put32(v, entry + 12, static_cast<uint32_t>(placed[i].second));
        v.insert(v.end(), files[i].name.begin(), files[i].name.end());
        v.push_back(0);
    }
    uLongf size = compressBound(v.size());
    Bytes out(size);
    if (compress2(out.data(), &size, v.data(), v.size(), 6) != Z_OK)
        abort();
    out.resize(size);
    return out;
}

// A BFLIM around image: the FLIM header and the imag block, with the BFLIM format and tile mode.
Bytes makeBflim(Bytes image, uint16_t width, uint16_t height, uint8_t format, uint8_t tileMode)
{
    size_t at = image.size();
    uint32_t imageSize = static_cast<uint32_t>(image.size());
    image.resize(at + 0x28, 0);
    memcpy(image.data() + at, "FLIM", 4);
    put16(image, at + 4, 0xfeff);
    put16(image, at + 6, 0x14);
    put32(image, at + 12, static_cast<uint32_t>(image.size()));
    put16(image, at + 16, 1);
    memcpy(image.data() + at + 0x14, "imag", 4);
    put32(image, at + 0x18, 0x10);
    put16(image, at + 0x1c, width);
    put16(image, at + 0x1e, height);
    put16(image, at + 0x20, 0x200);
    image[at + 0x22] = format;
    image[at + 0x23] = tileMode;
    put32(image, at + 0x24, imageSize);
    return image;
}

Bytes plainBflim(uint8_t fill)
{
    return makeBflim(Bytes(4 * 4 * 4, fill), 4, 4, 9, 4);
}

// A sound pack as sound_pack.py makes it: one event of two frames at 32 kHz.
Bytes makeSoundPack(const char* event)
{
    Bytes pack(12 + 48, 0);
    memcpy(pack.data(), "BSND", 4);
    put32(pack, 4, 1);
    put32(pack, 8, 1);
    memcpy(pack.data() + 12, event, strlen(event));
    put32(pack, 12 + 32, 32000);
    put32(pack, 12 + 36, 2);
    put32(pack, 12 + 40, 64);
    pack.resize(64 + 4, 0);
    put16(pack, 64, 0x0102);
    put16(pack, 66, 0xfffe);
    return pack;
}

class MemoryFiles : public Present::AssetFiles {
public:
    std::map<std::string, Bytes> files;
    bool open = true;
    int begins = 0;

    bool begin(std::string& why) override
    {
        ++begins;
        if (!open)
            why = "libmocha didn't start (-1)";
        return open;
    }
    int64_t size(const std::string& path) override
    {
        auto found = files.find(path);
        return found == files.end() ? -6 : static_cast<int64_t>(found->second.size());
    }
    int read(const std::string& path, size_t cap, Bytes& out) override
    {
        out.clear();
        auto found = files.find(path);
        if (found == files.end())
            return -6;
        if (found->second.size() > cap)
            return Present::kAssetTooBig;
        out = found->second;
        return 0;
    }
    int list(const std::string& path, std::vector<std::string>& names) override
    {
        names.clear();
        std::string prefix = path + "/";
        for (const auto& [name, data] : files) {
            if (name.compare(0, prefix.size(), prefix))
                continue;
            std::string rest = name.substr(prefix.size());
            rest = rest.substr(0, rest.find('/'));
            if (names.empty() || names.back() != rest)
                names.push_back(rest);
        }
        return names.empty() ? -6 : 0;
    }
};

const std::vector<std::string> kTextures = { "layouts/MainDrc/timg/BgTile^s.bflim", "layouts/MainDrc/timg/BgLine^s.bflim",
    "layouts/Toolbar/timg/BtnBack^t.bflim" };
const std::vector<std::string> kSounds = { "SE_SF_BTN_TOUCHOFF" };

// The US title with every family but the sounds: no BFSAR, so it has none.
void addTitle(MemoryFiles& files, bool withError = true, bool withBack = true)
{
    Bytes main = makeSarc({ { "blyt/MainDrc.bflyt", Bytes(40, 1) }, { "timg/BgTile^s.bflim", plainBflim(0x10) },
        { "timg/BgLine^s.bflim", plainBflim(0x11) } });
    std::vector<File> toolbar = { { "blyt/Toolbar.bflyt", Bytes(40, 1) } };
    if (withBack)
        toolbar.push_back({ "timg/BtnBack^t.bflim", plainBflim(0x12) });
    Bytes start = makeSarc({ { "blyt/BmStartPage.bflyt", Bytes(40, 1) }, { "timg/DummyFavicon^o.bflim", plainBflim(0x13) } });
    files.files["1001210a/content/initial.oma"] = makePack({ { "layouts/bodies/MainDrc.arc", main } });
    files.files["1001210a/content/preload.oma"] = makePack({ { "layouts/parts/Toolbar.arc", makeSarc(toolbar) }, { "layouts/parts/BmStartPage.arc", start } });
    files.files["1001210a/content/browser/Skin.dat"] = Bytes(300, 7);
    files.files["1001210a/content/browser/UserCss.dat"] = text("data:text/css,title\n");
    if (withError)
        files.files["1001210a/content/browser/error.html"] = text("<p>title %s");
    files.files["1001210a/content/mediaplayer/AudioOnly.gtx"] = text("Gfx2title");
}

void addPacked(MemoryFiles& files)
{
    files.files["ui/layouts/MainDrc/timg/BgTile^s.bflim"] = plainBflim(0x20);
    files.files["ui/layouts/MainDrc/timg/BgLine^s.bflim"] = plainBflim(0x21);
    files.files["ui/layouts/Toolbar/timg/BtnBack^t.bflim"] = plainBflim(0x22);
    files.files["browser/Skin.dat"] = Bytes(200, 8);
    files.files["browser/UserCss.dat"] = text("  data:text/css,packed  ");
    files.files["browser/error.html"] = text("<p>packed %s");
    files.files["browser/DummyFavicon.png"] = Bytes { 0x89, 'P', 'N', 'G' };
    files.files["mediaplayer/AudioOnly.gtx"] = text("Gfx2packed");
    files.files["browser/sounds.bin"] = makeSoundPack("SE_SF_BTN_TOUCHOFF");
}

struct Run {
    MemoryFiles title;
    MemoryFiles packed;
    std::vector<std::string> lines;
    Look look { title, packed };

    void load(AssetSource source)
    {
        LookRequest request;
        request.source = source;
        request.textures = kTextures;
        request.sounds = kSounds;
        request.log = [this](const std::string& line) { lines.push_back(line); };
        look.load(request);
    }
    bool logged(const char* text) const
    {
        for (const std::string& line : lines) {
            if (line.find(text) != std::string::npos)
                return true;
        }
        return false;
    }
    void dump() const
    {
        for (const std::string& line : lines)
            fprintf(stderr, "  %s\n", line.c_str());
    }
};

const char* const kNoFolder = "/nonexistent/biscottiweb/browser";

// The cache Biscotti Web saves after a start that read the title, and the next start that takes it.
void testCache()
{
    std::vector<uint8_t> saved;
    {
        Run run;
        addTitle(run.title);
        addPacked(run.packed);
        run.look.useCache({ });
        run.load(AssetSource::Auto);
        saved = run.look.freshCache();
        CHECK(!saved.empty() && !run.look.fromCache());
    }
    Run run;
    addTitle(run.title);
    addPacked(run.packed);
    run.look.useCache(saved);
    run.load(AssetSource::Auto);
    CHECK(run.look.fromCache() && run.look.freshCache().empty());
    CHECK(run.logged("look: all 3 textures"));
    CHECK(run.logged("look: all 1 sounds"));
    for (const std::string& file : kTextures)
        CHECK(run.look.texture(file) != nullptr);
}

void testSourceValue()
{
    bool known = false;
    CHECK(lookSource(nullptr, known) == AssetSource::Auto && known);
    CHECK(lookSource("", known) == AssetSource::Auto && known);
    CHECK(lookSource("auto", known) == AssetSource::Auto && known);
    CHECK(lookSource("title", known) == AssetSource::Title && known);
    CHECK(lookSource("packed", known) == AssetSource::Packed && known);
    CHECK(lookSource("Title", known) == AssetSource::Auto && !known);
    CHECK(lookSource("1", known) == AssetSource::Auto && !known);
    CHECK(!strcmp(lookSourceName(AssetSource::Title), "title"));
    CHECK(!strcmp(lookSourceName(AssetSource::Packed), "packed"));
    CHECK(!strcmp(lookSourceName(AssetSource::Auto), "auto"));
    auto layouts = textureLayouts({ "layouts/B/timg/x.bflim", "layouts/A/timg/y.bflim", "layouts/B/timg/z.bflim", "other" });
    CHECK(layouts.size() == 2 && layouts[0] == "A" && layouts[1] == "B");
}

// The title has everything but the sounds, so auto takes those from the packed folder.
void testTitleFound()
{
    Run run;
    addTitle(run.title);
    addPacked(run.packed);
    run.load(AssetSource::Auto);
    CHECK(run.logged("look: BISCOTTI_WEB_NATIVE_ASSETS=auto"));
    CHECK(run.logged("assets: title 1001210a (US)"));
    CHECK(run.logged("assets: textures from title 1001210a, 3,"));
    CHECK(run.logged("assets: sounds from packed, 1,"));
    CHECK(run.logged("look: all 3 textures"));
    CHECK(run.logged("look: all 1 sounds"));
    for (const std::string& file : kTextures) {
        const Present::Asset* texture = run.look.texture(file);
        CHECK(texture && texture->fromTitle);
    }
    CHECK(run.look.missingTextures() == 0);
    const Present::Asset* sound = run.look.sound("SE_SF_BTN_TOUCHOFF");
    CHECK(sound && sound->rate == 32000 && sound->samples.size() == 2 && sound->samples[0] == 0x0102 && sound->samples[1] == -2);
    std::string from;
    CHECK(run.look.skin(kNoFolder, from) == Bytes(300, 7) && from == "the title");
    CHECK(run.look.userCss(kNoFolder, from) == "data:text/css,title" && from == "the title");
    CHECK(run.look.errorTemplate() == "<p>title %s");
    CHECK(run.look.favicon() && run.look.favicon()->format == Present::AssetFormat::Bflim);
    CHECK(run.look.audioOnly() && run.look.audioOnly()->bytes == text("Gfx2title"));
    CHECK(!run.logged("look: no "));
    if (failures)
        run.dump();
}

// The title only, missing error.html and one texture: those two fall back to plain, and the packed
// folder isn't read even though it has both.
void testTitleMissingOne()
{
    Run run;
    addTitle(run.title, false, false);
    addPacked(run.packed);
    run.load(AssetSource::Title);
    CHECK(run.packed.begins == 0);
    CHECK(run.logged("assets: title 1001210a (US)"));
    CHECK(run.logged("look: 1 of 3 textures missing, the first layouts/Toolbar/timg/BtnBack^t.bflim; their quads draw flat"));
    CHECK(run.look.missingTextures() == 1);
    CHECK(!run.look.texture("layouts/Toolbar/timg/BtnBack^t.bflim"));
    CHECK(run.look.texture("layouts/MainDrc/timg/BgTile^s.bflim"));
    CHECK(run.logged("assets: error page not found"));
    CHECK(run.logged("look: no error.html, so the built-in error page"));
    CHECK(run.look.errorTemplate().empty());
    // No BFSAR in this title, so no sounds either, and title only doesn't look further.
    CHECK(run.logged("look: 1 of 1 sounds missing, those stay silent"));
    CHECK(!run.look.sound("SE_SF_BTN_TOUCHOFF"));
    std::string from;
    CHECK(run.look.skin(kNoFolder, from).size() == 300);

    // Auto takes a family the title has none of from the packed folder, and keeps the title's for
    // a family it has some of.
    Run mixed;
    addTitle(mixed.title, false, false);
    addPacked(mixed.packed);
    mixed.load(AssetSource::Auto);
    CHECK(mixed.look.errorTemplate() == "<p>packed %s");
    CHECK(mixed.logged("assets: error page from packed"));
    CHECK(mixed.look.missingTextures() == 1);
    CHECK(mixed.look.sound("SE_SF_BTN_TOUCHOFF"));
    if (failures)
        run.dump();
}

// No browser title: auto reads the packed folder, title draws plain, and a title source that can't
// start says why.
void testNoTitle()
{
    Run run;
    addPacked(run.packed);
    run.load(AssetSource::Auto);
    CHECK(run.logged("assets: no browser title (US -6, EU -6, JP -6)"));
    CHECK(run.logged("assets: textures from packed, 3,"));
    CHECK(run.logged("look: all 3 textures"));
    for (const std::string& file : kTextures)
        CHECK(run.look.texture(file) && !run.look.texture(file)->fromTitle);
    CHECK(run.look.favicon() && run.look.favicon()->format == Present::AssetFormat::Png);
    std::string from;
    CHECK(run.look.userCss(kNoFolder, from) == "data:text/css,packed" && from == "the packed folder");

    Run plain;
    addPacked(plain.packed);
    plain.load(AssetSource::Title);
    CHECK(plain.logged("assets: no browser title"));
    CHECK(plain.logged("look: 3 of 3 textures missing"));
    CHECK(plain.look.missingTextures() == 3);
    CHECK(plain.packed.begins == 0);

    Run off;
    off.title.open = false;
    addPacked(off.packed);
    off.load(AssetSource::Auto);
    CHECK(off.logged("assets: title source off: libmocha didn't start (-1)"));
    CHECK(off.logged("look: all 3 textures"));
    if (failures)
        run.dump();
}

// Packed only never opens the title.
void testPackedOnly()
{
    Run run;
    addTitle(run.title);
    addPacked(run.packed);
    run.load(AssetSource::Packed);
    CHECK(run.title.begins == 0);
    CHECK(run.logged("look: BISCOTTI_WEB_NATIVE_ASSETS=packed, the packed folder only"));
    CHECK(run.logged("assets: textures from packed, 3,"));
    for (const std::string& file : kTextures)
        CHECK(run.look.texture(file) && !run.look.texture(file)->fromTitle);
    std::string from;
    CHECK(run.look.skin(kNoFolder, from) == Bytes(200, 8) && from == "the packed folder");
    CHECK(run.look.errorTemplate() == "<p>packed %s");
    CHECK(run.look.audioOnly() && run.look.audioOnly()->bytes == text("Gfx2packed"));
}

// Neither source: everything plain, and a line for each, and still no failure.
void testNeither()
{
    Run run;
    run.load(AssetSource::Auto);
    CHECK(run.logged("assets: no browser title"));
    CHECK(run.logged("assets: textures not found"));
    CHECK(run.logged("look: 3 of 3 textures missing, the first layouts/MainDrc/timg/BgTile^s.bflim; their quads draw flat"));
    CHECK(run.logged("look: 1 of 1 sounds missing, those stay silent"));
    CHECK(run.logged("look: no Skin.dat, so the engine's own form controls and plain media controls"));
    CHECK(run.logged("look: no UserCss.dat, so no style sheet under the pages"));
    CHECK(run.logged("look: no error.html, so the built-in error page"));
    CHECK(run.logged("look: no bookmark globe, so a bookmark with no icon shows none"));
    CHECK(run.logged("look: no speaker picture, so a video with no picture stays black"));
    for (const std::string& file : kTextures)
        CHECK(!run.look.texture(file));
    CHECK(!run.look.sound("SE_SF_BTN_TOUCHOFF"));
    std::string from;
    CHECK(run.look.skin(kNoFolder, from).empty() && from == "nowhere");
    CHECK(run.look.userCss(kNoFolder, from).empty() && from == "nowhere");
    CHECK(run.look.errorTemplate().empty());
    CHECK(!run.look.favicon());
    CHECK(!run.look.audioOnly());
}

// Skin.dat and UserCss.dat on the SD card win over either source; a UserCss.dat that isn't a data:
// URL is left out.
void testSdCopies()
{
    char folder[] = "/tmp/look-test-XXXXXX";
    if (!mkdtemp(folder)) {
        CHECK(!"mkdtemp");
        return;
    }
    std::string skinPath = std::string(folder) + "/Skin.dat";
    std::string cssPath = std::string(folder) + "/UserCss.dat";
    FILE* file = fopen(skinPath.c_str(), "wb");
    fwrite("skin", 1, 4, file);
    fclose(file);
    file = fopen(cssPath.c_str(), "wb");
    fputs("\n data:text/css,sd \n", file);
    fclose(file);

    Run run;
    addTitle(run.title);
    run.load(AssetSource::Auto);
    std::string from;
    CHECK(run.look.skin(folder, from) == text("skin") && from == skinPath);
    CHECK(run.look.userCss(folder, from) == "data:text/css,sd" && from == cssPath);
    file = fopen(cssPath.c_str(), "wb");
    fputs("body { color: red }", file);
    fclose(file);
    CHECK(run.look.userCss(folder, from).empty() && from == cssPath + ", not a data: URL");
    // One of 4 MiB is read, one past it isn't and the title's is used.
    Bytes big(4 << 20, 9);
    file = fopen(skinPath.c_str(), "wb");
    fwrite(big.data(), 1, big.size(), file);
    fclose(file);
    CHECK(run.look.skin(folder, from) == big && from == skinPath);
    file = fopen(skinPath.c_str(), "ab");
    fputc(9, file);
    fclose(file);
    CHECK(run.look.skin(folder, from) == Bytes(300, 7) && from == "the title");
    remove(skinPath.c_str());
    remove(cssPath.c_str());
    rmdir(folder);
}

uint32_t pixelAt(const SiteIcon& icon, int x, int y)
{
    return icon.pixels[static_cast<size_t>(y) * icon.width + x];
}

void testGlobe()
{
    // BC1, 1D tiled: 8x4 is two blocks, the second at element 1 of the micro tile, 8 bytes in. The
    // first is all red (c0 > c1, indices 0), the second half black with transparent corners
    // (c0 <= c1, index 3).
    Bytes image(512, 0);
    image[0] = 0x00;
    image[1] = 0xf8;
    image[2] = 0x00;
    image[3] = 0x00;
    image[8] = 0x00;
    image[9] = 0x00;
    image[10] = 0x00;
    image[11] = 0x00;
    image[12] = 0x03;
    SiteIcon icon;
    Bytes bc1 = makeBflim(image, 8, 4, 12, 2);
    CHECK(bflimIcon(bc1.data(), bc1.size(), icon));
    CHECK(icon.width == 8 && icon.height == 4);
    CHECK(pixelAt(icon, 0, 0) == 0xffff0000 && pixelAt(icon, 3, 3) == 0xffff0000);
    CHECK(pixelAt(icon, 4, 0) == 0x00000000);
    CHECK(pixelAt(icon, 5, 0) == 0xff000000 && pixelAt(icon, 7, 3) == 0xff000000);

    // BC1, 1D tiled: the block below the first, (0, 1), is element 2, 16 bytes in.
    Bytes tall(512, 0);
    tall[16] = 0x1f;
    tall[17] = 0x00;
    Bytes bc1Tall = makeBflim(tall, 4, 8, 12, 2);
    CHECK(bflimIcon(bc1Tall.data(), bc1Tall.size(), icon));
    CHECK(pixelAt(icon, 0, 4) == 0xff0000ff && pixelAt(icon, 0, 0) == 0xff000000);

    // RGBA8, linear: rows 64 pixels apart, premultiplied.
    Bytes rgba(64 * 2 * 4, 0);
    const uint8_t half[4] = { 0xff, 0x00, 0x80, 0x80 };
    memcpy(&rgba[(64 + 1) * 4], half, 4);
    Bytes linear = makeBflim(rgba, 2, 2, 9, 1);
    CHECK(bflimIcon(linear.data(), linear.size(), icon));
    CHECK(pixelAt(icon, 1, 1) == 0x80800040);
    CHECK(pixelAt(icon, 0, 0) == 0);

    // Not one it decodes: 2D tiled, another format, an image cut short, not a BFLIM.
    Bytes tiled = makeBflim(Bytes(4096, 0), 4, 4, 9, 4);
    CHECK(!bflimIcon(tiled.data(), tiled.size(), icon));
    Bytes bc3 = makeBflim(Bytes(512, 0), 4, 4, 14, 2);
    CHECK(!bflimIcon(bc3.data(), bc3.size(), icon));
    Bytes cut = makeBflim(Bytes(8, 0), 8, 8, 12, 2);
    CHECK(!bflimIcon(cut.data(), cut.size(), icon));
    Bytes junk(64, 0x55);
    CHECK(!bflimIcon(junk.data(), junk.size(), icon));
}

} // namespace

int main()
{
    testSourceValue();
    testTitleFound();
    testTitleMissingOne();
    testNoTitle();
    testPackedOnly();
    testNeither();
    testSdCopies();
    testGlobe();
    testCache();
    if (failures) {
        fprintf(stderr, "look-test: %d failed\n", failures);
        return 1;
    }
    printf("look-test: all passed\n");
    return 0;
}
