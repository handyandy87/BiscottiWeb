// LayoutReader against the spec: every layout Biscotti Web ships has to come out as gen_header.py's
// full header has it, field for field, and every texture of theirs read from its BFLIM as the
// spec's table has it. The spec rounds floats to 4 places and rects to 3, so floats compare within
// that.
//
//   layout-reader-test <folder> ...           folders of <layout id>/{blyt,anim,timg}/ files
//   layout-reader-test --titles <folder> ...  folders each holding one region's title, like
//                                             1001220a/content, read through Look as the app does

#include "AllLayouts.h"
#include "LayoutReader.h"
#include "Look.h"
#include "Messages.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <dirent.h>
#include <map>
#include <memory>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

using namespace browser_ui;

namespace {

int failures = 0;
std::string where;

void bad(const std::string& what)
{
    if (failures++ < 40)
        printf("FAIL %s: %s\n", where.c_str(), what.c_str());
}

void same(const char* field, double have, double want, double tolerance = 1e-4)
{
    if (std::fabs(have - want) > tolerance * std::max(1.0, std::fabs(want)))
        bad(std::string(field) + " is " + std::to_string(have) + ", spec " + std::to_string(want));
}

void same(const char* field, const char* have, const char* want)
{
    if (strcmp(have ? have : "", want ? want : ""))
        bad(std::string(field) + " is \"" + (have ? have : "") + "\", spec \"" + (want ? want : "") + "\"");
}

void same(const char* field, const Rgba& have, const Rgba& want)
{
    if (have.r != want.r || have.g != want.g || have.b != want.b || have.a != want.a)
        bad(std::string(field) + " color differs");
}

#define SAME(field) same(#field, have.field, want.field)
#define SAME_INT(field) same(#field, static_cast<double>(have.field), static_cast<double>(want.field), 0)

void samePane(const Pane& have, const Pane& want)
{
    SAME(name);
    SAME_INT(parent);
    SAME_INT(type);
    SAME_INT(visible);
    SAME_INT(influencedAlpha);
    SAME_INT(magnified);
    SAME_INT(originX);
    SAME_INT(originY);
    SAME_INT(parentOriginX);
    SAME_INT(parentOriginY);
    SAME_INT(alpha);
    for (auto field : { &Pane::x, &Pane::y, &Pane::rotX, &Pane::rotY, &Pane::rotZ, &Pane::scaleX, &Pane::scaleY, &Pane::width, &Pane::height, &Pane::magnifyX,
             &Pane::magnifyY })
        same("transform", have.*field, want.*field);
    for (int i = 0; i < 4; ++i) {
        same("rect", have.rect[i], want.rect[i], 1e-3);
        same("vertexColor", have.vertexColors[i], want.vertexColors[i]);
        same("uv", have.uv[i][0], want.uv[i][0]);
        same("uv", have.uv[i][1], want.uv[i][1]);
    }
    SAME_INT(material);
    SAME_INT(window);
    SAME_INT(text);
    SAME(part);
}

void sameMaterial(const Material& have, const Material& want)
{
    SAME(name);
    SAME_INT(owner);
    SAME(black);
    SAME(white);
    SAME_INT(mapCount);
    for (int i = 0; i < 3; ++i) {
        const MapRef& h = have.maps[i];
        const MapRef& w = want.maps[i];
        same("map texture", h.texture, w.texture, 0);
        same("map wrapU", static_cast<int>(h.wrapU), static_cast<int>(w.wrapU), 0);
        same("map wrapV", static_cast<int>(h.wrapV), static_cast<int>(w.wrapV), 0);
        same("map linear", h.linear, w.linear, 0);
        for (auto field : { &MapRef::u, &MapRef::v, &MapRef::rot, &MapRef::scaleU, &MapRef::scaleV })
            same("map srt", h.*field, w.*field);
        same("texgen", static_cast<int>(have.texgen[i]), static_cast<int>(want.texgen[i]), 0);
        same("tev rgb", static_cast<int>(have.tev[i].rgb), static_cast<int>(want.tev[i].rgb), 0);
        same("tev alpha", static_cast<int>(have.tev[i].alpha), static_cast<int>(want.tev[i].alpha), 0);
    }
    for (auto field : { &Material::blend, &Material::blendAlpha }) {
        const Blend& h = have.*field;
        const Blend& w = want.*field;
        same("blend used", h.used, w.used, 0);
        if (h.used && w.used) {
            same("blend op", static_cast<int>(h.op), static_cast<int>(w.op), 0);
            same("blend source", static_cast<int>(h.source), static_cast<int>(w.source), 0);
            same("blend destination", static_cast<int>(h.destination), static_cast<int>(w.destination), 0);
        }
    }
    SAME_INT(alphaCompare);
    SAME(alphaRef);
    SAME_INT(tevCount);
    SAME(indirectScaleU);
    SAME(indirectScaleV);
    same("projection u", have.projection.u, want.projection.u);
    same("projection v", have.projection.v, want.projection.v);
    same("projection scaleU", have.projection.scaleU, want.projection.scaleU);
    same("projection scaleV", have.projection.scaleV, want.projection.scaleV);
    same("projection fitLayout", have.projection.fitLayout, want.projection.fitLayout, 0);
}

void sameWindow(const Window& have, const Window& want)
{
    SAME_INT(kind);
    SAME_INT(oneFrame);
    SAME_INT(drawContent);
    SAME_INT(vertexColorForAll);
    SAME_INT(contentMaterial);
    SAME_INT(frameCount);
    for (int i = 0; i < 4; ++i) {
        SAME_INT(inflation[i]);
        SAME_INT(frameSize[i]);
        same("contentVertexColor", have.contentVertexColors[i], want.contentVertexColors[i]);
        same("contentUv", have.contentUv[i][0], want.contentUv[i][0]);
        same("contentUv", have.contentUv[i][1], want.contentUv[i][1]);
    }
    for (int i = 0; i < 8; ++i) {
        SAME_INT(frameMaterial[i]);
        SAME_INT(frameFlip[i]);
    }
}

void sameText(const Text& have, const Text& want)
{
    SAME(emPx);
    SAME(ascentPx);
    SAME(linePx);
    SAME(charSpace);
    SAME(lineSpace);
    SAME_INT(alignX);
    SAME_INT(alignY);
    SAME(colorTop);
    SAME(colorBottom);
    SAME(stringKey);
    SAME_INT(shadow);
    SAME(shadowX);
    SAME(shadowY);
    SAME(shadowScaleX);
    SAME(shadowScaleY);
    SAME(shadowTop);
    SAME(shadowBottom);
    SAME_INT(bitmapFont);
}

void sameLayout(const Layout& have, const Layout& want)
{
    SAME(name);
    SAME(width);
    SAME(height);
    for (auto [count, wanted, kind] : { std::tuple { have.paneCount, want.paneCount, "panes" }, { have.materialCount, want.materialCount, "materials" },
             { have.windowCount, want.windowCount, "windows" }, { have.textCount, want.textCount, "texts" }, { have.groupCount, want.groupCount, "groups" },
             { have.animationCount, want.animationCount, "animations" } }) {
        if (count != wanted) {
            bad(std::to_string(count) + " " + kind + ", spec " + std::to_string(wanted));
            return;
        }
    }
    std::string layout = where;
    for (uint16_t i = 0; i < want.paneCount; ++i) {
        where = layout + " pane " + want.panes[i].name;
        samePane(have.panes[i], want.panes[i]);
    }
    for (uint16_t i = 0; i < want.materialCount; ++i) {
        where = layout + " material " + want.materials[i].name;
        sameMaterial(have.materials[i], want.materials[i]);
    }
    for (uint16_t i = 0; i < want.windowCount; ++i) {
        where = layout + " window " + std::to_string(i);
        sameWindow(have.windows[i], want.windows[i]);
    }
    for (uint16_t i = 0; i < want.textCount; ++i) {
        where = layout + " text " + std::to_string(i);
        sameText(have.texts[i], want.texts[i]);
    }
    for (uint16_t i = 0; i < want.groupCount; ++i) {
        where = layout + " group " + want.groups[i].name;
        const Group& h = have.groups[i];
        const Group& w = want.groups[i];
        same("name", h.name, w.name);
        same("members", h.memberCount, w.memberCount, 0);
        for (uint16_t m = 0; m < std::min(h.memberCount, w.memberCount); ++m)
            same("member", have.groupMembers[h.firstMember + m], want.groupMembers[w.firstMember + m], 0);
    }
    for (uint16_t i = 0; i < want.animationCount; ++i) {
        where = layout + " animation " + want.animations[i].name;
        const Animation& h = have.animations[i];
        const Animation& w = want.animations[i];
        same("name", h.name, w.name);
        same("frames", h.frames, w.frames, 0);
        same("loop", h.loop, w.loop, 0);
        same("eachGroup", h.eachGroup, w.eachGroup, 0);
        same("groups", h.groupCount, w.groupCount, 0);
        for (uint16_t g = 0; g < std::min(h.groupCount, w.groupCount); ++g)
            same("group", have.animationGroups[h.firstGroup + g], want.animationGroups[w.firstGroup + g], 0);
        same("patterns", h.patternCount, w.patternCount, 0);
        for (uint16_t p = 0; p < std::min(h.patternCount, w.patternCount); ++p)
            same("pattern", have.patterns[h.firstPattern + p], want.patterns[w.firstPattern + p], 0);
        same("tracks", h.trackCount, w.trackCount, 0);
        if (h.trackCount != w.trackCount)
            continue;
        for (uint16_t t = 0; t < w.trackCount; ++t) {
            const Track& ht = have.tracks[h.firstTrack + t];
            const Track& wt = want.tracks[w.firstTrack + t];
            same("track pane", ht.pane, wt.pane, 0);
            same("track material", ht.material, wt.material, 0);
            same("track texMap", ht.texMap, wt.texMap, 0);
            same("track prop", static_cast<int>(ht.prop), static_cast<int>(wt.prop), 0);
            same("track curve", static_cast<int>(ht.curve), static_cast<int>(wt.curve), 0);
            same("track keys", ht.keyCount, wt.keyCount, 0);
            if (ht.keyCount != wt.keyCount)
                continue;
            for (uint16_t k = 0; k < wt.keyCount; ++k) {
                const Key& hk = have.keys[ht.firstKey + k];
                const Key& wk = want.keys[wt.firstKey + k];
                same("key frame", hk.frame, wk.frame);
                same("key value", hk.value, wk.value);
                same("key slope", hk.slope, wk.slope);
            }
        }
    }
    where = layout;
}

bool readFile(const std::string& path, std::vector<uint8_t>& bytes)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    bytes.assign(std::istreambuf_iterator<char>(in), {});
    return true;
}

void sameTexture(const Texture& have, const Texture& want)
{
    SAME_INT(width);
    SAME_INT(height);
    SAME_INT(surfaceFormat);
    SAME_INT(tileMode);
    SAME_INT(swizzle);
    SAME_INT(imageSize);
    SAME_INT(imageOffset);
    SAME_INT(alignment);
    SAME_INT(compMap);
}

// Every file in dir/sub, as "sub/<name>".
void addMembers(const std::string& dir, const char* sub, std::vector<std::pair<std::string, std::vector<uint8_t>>>& files)
{
    std::string folder = dir + "/" + sub;
    DIR* listing = opendir(folder.c_str());
    if (!listing)
        return;
    while (dirent* entry = readdir(listing)) {
        if (entry->d_name[0] == '.')
            continue;
        std::vector<uint8_t> bytes;
        if (readFile(folder + "/" + entry->d_name, bytes))
            files.emplace_back(std::string(sub) + "/" + entry->d_name, std::move(bytes));
    }
    closedir(listing);
}

// Where the files come from: a folder per layout, or a title through Look.
struct Source {
    std::string folder;
    std::unique_ptr<Present::StdioAssetFiles> title, packed;
    std::unique_ptr<BiscottiWeb::Look> look;
    std::map<std::string, BiscottiWeb::LayoutMembers> titleFiles;
    // A folder's files, kept for the members to point at.
    std::deque<std::vector<std::pair<std::string, std::vector<uint8_t>>>> kept;

    BiscottiWeb::LayoutMembers members(const std::string& id)
    {
        if (look)
            return titleFiles[id];
        auto& files = kept.emplace_back();
        addMembers(folder + "/" + id, "blyt", files);
        addMembers(folder + "/" + id, "anim", files);
        BiscottiWeb::LayoutMembers out;
        for (const auto& [name, bytes] : files)
            out[name] = &bytes;
        return out;
    }

    bool texture(const std::string& file, std::vector<uint8_t>& bytes)
    {
        if (look) {
            const Present::Asset* asset = look->texture(file);
            if (asset)
                bytes = asset->bytes;
            return asset;
        }
        return readFile(folder + "/" + file.substr(strlen("layouts/")), bytes);
    }
};

} // namespace

int main(int argc, char** argv)
{
    bool titles = argc > 1 && !strcmp(argv[1], "--titles");
    if (argc < 2 + titles) {
        fprintf(stderr, "usage: layout-reader-test [--titles] <folder> ...\n");
        return 2;
    }
    std::vector<std::string> ids;
    for (const auto& entry : kAllLayouts)
        ids.push_back(entry.first->id);
    std::set<std::string> idSet(ids.begin(), ids.end());
    static const char* const packs[] = { "EU_Dutch", "EU_English", "EU_French", "EU_German",
        "EU_Italian", "EU_Portuguese", "EU_Russian", "EU_Spanish", "JP_Japanese", "US_English",
        "US_French", "US_Portuguese", "US_Spanish" };
    unsigned read = 0, textures = 0, messages = 0;
    for (int arg = 1 + titles; arg < argc; ++arg) {
        Source source;
        source.folder = argv[arg];
        if (titles) {
            source.title = std::make_unique<Present::StdioAssetFiles>(source.folder + "/");
            source.packed = std::make_unique<Present::StdioAssetFiles>(source.folder + "/no-packed-folder/");
            source.look = std::make_unique<BiscottiWeb::Look>(*source.title, *source.packed);
            BiscottiWeb::LookRequest request;
            request.source = Present::AssetSource::Title;
            request.layouts = ids;
            request.messagePacks.assign(std::begin(packs), std::end(packs));
            request.log = [](const std::string& line) {
                if (line.find("title ") != std::string::npos && line.find("(") != std::string::npos)
                    printf("  %s\n", line.c_str());
            };
            source.look->load(request);
            source.titleFiles = source.look->layoutFiles();
            for (const char* pack : packs) {
                where = source.folder + " message pack " + pack;
                const Present::Asset* asset = source.look->messagePack(pack);
                std::map<std::string, std::string> texts;
                if (!asset)
                    bad("not kept");
                else if (!BiscottiWeb::parseMsbt(std::string(asset->bytes.begin(), asset->bytes.end()), texts))
                    bad("not an MSBT");
                else
                    ++messages;
            }
        }
        for (const auto& [names, layout] : kAllLayouts) {
            where = source.folder + " " + names->id;
            std::string why;
            auto got = BiscottiWeb::readLayout(*names, source.members(names->id), why);
            if (!got) {
                bad("not read: " + why);
                continue;
            }
            sameLayout(got->layout, *layout);
            ++read;
        }
        for (int id = 0; id < TextureCount; ++id) {
            const Texture& want = kTextures[id];
            std::string file = want.file;
            size_t slash = file.find('/', 8);
            if (file.compare(0, 8, "layouts/") || slash == std::string::npos || !idSet.count(file.substr(8, slash - 8)))
                continue;
            where = source.folder + " texture " + want.id;
            std::vector<uint8_t> bytes;
            Texture have {};
            if (!source.texture(file, bytes))
                bad("no " + file);
            else if (!BiscottiWeb::textureFromBflim(bytes.data(), bytes.size(), have))
                bad(file + " isn't a BFLIM");
            else {
                sameTexture(have, want);
                ++textures;
            }
        }
    }
    if (failures) {
        printf("%d differences\n", failures);
        return 1;
    }
    printf("ok: %u layouts and %u textures read as the spec has them", read, textures);
    if (titles)
        printf(", and %u message packs", messages);
    printf("\n");
    return 0;
}
