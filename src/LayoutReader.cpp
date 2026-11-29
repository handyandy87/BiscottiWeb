#include "LayoutReader.h"

#include "NativeAssets.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

namespace BiscottiWeb {

using namespace browser_ui;

namespace {

// Big-endian reads that come back 0 past the end and remember they did.
class Bytes {
public:
    Bytes(const uint8_t* data, size_t size)
        : m_data(data)
        , m_size(size)
    {
    }

    bool ok() const { return m_ok; }
    size_t size() const { return m_size; }

    uint8_t u8(size_t at)
    {
        if (at >= m_size) {
            m_ok = false;
            return 0;
        }
        return m_data[at];
    }
    uint16_t u16(size_t at) { return static_cast<uint16_t>(u8(at) << 8 | u8(at + 1)); }
    int16_t i16(size_t at) { return static_cast<int16_t>(u16(at)); }
    uint32_t u32(size_t at) { return static_cast<uint32_t>(u16(at)) << 16 | u16(at + 2); }
    float f32(size_t at)
    {
        uint32_t bits = u32(at);
        float value;
        memcpy(&value, &bits, sizeof(value));
        return value;
    }
    Rgba rgba(size_t at) { return { u8(at), u8(at + 1), u8(at + 2), u8(at + 3) }; }

    // The NUL-ended name at at, read no further than end.
    std::string raw(size_t at, size_t end)
    {
        end = std::min(end, m_size);
        std::string out;
        for (size_t i = at; i < end && m_data[i]; ++i)
            out.push_back(static_cast<char>(m_data[i]));
        if (at >= end)
            m_ok = false;
        return out;
    }
    // The same without the trailing spaces some names carry.
    std::string name(size_t at, size_t end)
    {
        std::string out = raw(at, end);
        while (!out.empty() && out.back() == ' ')
            out.pop_back();
        return out;
    }
    std::string tag(size_t at)
    {
        std::string out;
        for (size_t i = 0; i < 4; ++i)
            out.push_back(static_cast<char>(u8(at + i)));
        return out;
    }

private:
    const uint8_t* m_data;
    size_t m_size;
    bool m_ok { true };
};

constexpr Rgba kWhite { 255, 255, 255, 255 };
constexpr float kDefaultUv[4][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } };

struct SrcMap {
    std::string texture;
    uint8_t wrapU { 0 }, wrapV { 0 };
    bool linear { false };
    float u { 0 }, v { 0 }, rot { 0 }, scaleU { 1 }, scaleV { 1 };
    uint8_t texgen { 0 };
};

struct SrcMaterial {
    std::string name, rawName;
    Rgba black {}, white {};
    std::vector<SrcMap> maps;
    Blend blend {}, blendAlpha {};
    Compare compare { Compare::Always };
    float compareRef { 0 };
    uint8_t tevCount { 0 };
    TevStage tev[3] {};
    float indirectScaleU { 0 }, indirectScaleV { 0 };
    Projection projection { 0, 0, 1, 1, false };
};

struct SrcFrame {
    uint16_t material;
    uint8_t flip;
};

struct SrcPane {
    std::string name;
    PaneType type { PaneType::Null };
    bool visible { false }, influencedAlpha { false }, magnified { false };
    OriginX originX { OriginX::Center };
    OriginY originY { OriginY::Center };
    OriginX parentX { OriginX::Center };
    OriginY parentY { OriginY::Center };
    uint8_t alpha { 255 };
    float tx { 0 }, ty { 0 }, rotX { 0 }, rotY { 0 }, rotZ { 0 }, scaleX { 1 }, scaleY { 1 }, width { 0 }, height { 0 };
    int material { -1 };
    Rgba vertexColors[4] { kWhite, kWhite, kWhite, kWhite };
    bool hasUv { false };
    float uv[4][2] {};
    std::string part;
    float magnifyX { 1 }, magnifyY { 1 };
    // A text pane's.
    std::string font;
    OriginX textX { OriginX::Center };
    OriginY textY { OriginY::Center };
    Rgba colors[2] {};
    float fontHeight { 0 }, charSpace { 0 }, lineSpace { 0 };
    bool shadow { false };
    float shadowX { 0 }, shadowY { 0 }, shadowScaleX { 1 }, shadowScaleY { 1 };
    Rgba shadowColors[2] {};
    // A window's.
    int16_t inflation[4] {};
    uint16_t frameSize[4] {};
    uint8_t windowFlags { 0 };
    std::vector<SrcFrame> frames;
    Rgba contentColors[4] {};
    uint16_t contentMaterial { 0 };
    bool hasContentUv { false };
    float contentUv[4][2] {};
    std::vector<size_t> children;
};

struct SrcLayout {
    float width { 0 }, height { 0 };
    std::vector<std::string> textures, fonts;
    std::vector<SrcMaterial> materials;
    std::vector<SrcPane> panes;
    // Group names in the order they first come, each with its members' pane names.
    std::vector<std::pair<std::string, std::vector<std::string>>> groups;
};

bool fail(std::string& why, const std::string& what)
{
    why = what;
    return false;
}

const char* const kWindowKinds = "around, horizontal, horizontal_no_content";

std::vector<std::string> nameList(Bytes& in, size_t sec, size_t end)
{
    std::vector<std::string> names;
    uint16_t count = in.u16(sec + 8);
    for (uint16_t i = 0; i < count && in.ok(); ++i)
        names.push_back(in.name(sec + 12 + in.u32(sec + 12 + 4 * i), end));
    return names;
}

bool readUv(Bytes& in, size_t at, float out[4][2])
{
    if (!in.u8(at))
        return false;
    for (int corner = 0; corner < 4; ++corner) {
        out[corner][0] = in.f32(at + 2 + corner * 8);
        out[corner][1] = in.f32(at + 2 + corner * 8 + 4);
    }
    return true;
}

Blend readBlend(Bytes& in, size_t at, bool& good)
{
    uint8_t op = in.u8(at), source = in.u8(at + 1), destination = in.u8(at + 2);
    if (op > 5 || source > 9 || destination > 9)
        good = false;
    return { true, static_cast<BlendOp>(op), static_cast<BlendFactor>(source), static_cast<BlendFactor>(destination) };
}

bool readMaterials(Bytes& in, size_t sec, size_t end, SrcLayout& lyt, std::string& why)
{
    uint16_t count = in.u16(sec + 8);
    bool good = true;
    for (uint16_t index = 0; index < count && in.ok(); ++index) {
        size_t o = sec + in.u32(sec + 12 + 4 * index);
        SrcMaterial mat;
        mat.rawName = in.raw(o, end);
        mat.name = in.name(o, end);
        mat.black = in.rgba(o + 0x1C);
        mat.white = in.rgba(o + 0x20);
        uint32_t flags = in.u32(o + 0x24);
        unsigned mapCount = flags & 3, srtCount = (flags >> 2) & 3;
        for (unsigned i = 0; i < mapCount; ++i) {
            uint16_t texture = in.u16(o + 0x28 + 4 * i);
            uint8_t s = in.u8(o + 0x2A + 4 * i), t = in.u8(o + 0x2B + 4 * i);
            if (texture >= lyt.textures.size())
                return fail(why, "material " + mat.name + " names texture " + std::to_string(texture) + " of " + std::to_string(lyt.textures.size()));
            SrcMap map;
            map.texture = lyt.textures[texture];
            // Wrap 3 reads as clamp.
            map.wrapU = (s & 3) == 3 ? 0 : s & 3;
            map.wrapV = (t & 3) == 3 ? 0 : t & 3;
            map.linear = (s >> 2) & 3;
            mat.maps.push_back(map);
        }
        size_t at = o + 0x28 + 4 * mapCount;
        for (unsigned i = 0; i < std::min(srtCount, mapCount); ++i) {
            SrcMap& map = mat.maps[i];
            map.u = in.f32(at + 20 * i);
            map.v = in.f32(at + 20 * i + 4);
            map.rot = in.f32(at + 20 * i + 8);
            map.scaleU = in.f32(at + 20 * i + 12);
            map.scaleV = in.f32(at + 20 * i + 16);
        }
        at += 20 * srtCount;
        unsigned texgens = (flags >> 4) & 3;
        for (unsigned i = 0; i < std::min(texgens, mapCount); ++i) {
            uint8_t source = in.u8(at + 8 * i + 1);
            if (source > 6)
                good = false;
            // tex0 to tex2 read a uv set, the rest a projection, TexGen's after Uv.
            mat.maps[i].texgen = source >= 3 ? source - 2 : 0;
        }
        at += 8 * texgens;
        unsigned stages = (flags >> 6) & 7;
        if (stages > 3)
            return fail(why, "material " + mat.name + " has " + std::to_string(stages) + " TEV stages");
        mat.tevCount = stages;
        for (unsigned i = 0; i < stages; ++i) {
            uint8_t rgb = in.u8(at + 4 * i), alpha = in.u8(at + 4 * i + 1);
            if (rgb > 11 || alpha > 11)
                good = false;
            mat.tev[i] = { static_cast<Tev>(rgb), static_cast<Tev>(alpha) };
        }
        at += 4 * stages;
        if (flags & 0x200) {
            uint8_t func = in.u8(at);
            if (func > 7)
                good = false;
            mat.compare = static_cast<Compare>(func);
            mat.compareRef = in.f32(at + 4);
            at += 8;
        }
        if (flags & 0x400) {
            mat.blend = readBlend(in, at, good);
            at += 4;
        }
        if (flags & 0x1000) {
            mat.blendAlpha = readBlend(in, at, good);
            at += 4;
        }
        if (flags & 0x4000) {
            mat.indirectScaleU = in.f32(at + 4);
            mat.indirectScaleV = in.f32(at + 8);
            at += 12;
        }
        if ((flags >> 15) & 3)
            mat.projection = { in.f32(at), in.f32(at + 4), in.f32(at + 8), in.f32(at + 12), (in.u8(at + 16) & 1) != 0 };
        if (!good)
            return fail(why, "material " + mat.name + " has a mode past the known ones");
        lyt.materials.push_back(std::move(mat));
    }
    return true;
}

OriginX originX(unsigned bits) { return static_cast<OriginX>(bits == 3 ? 0 : bits); }
OriginY originY(unsigned bits) { return static_cast<OriginY>(bits == 3 ? 0 : bits); }

SrcPane readPane(Bytes& in, size_t sec, const std::string& magic)
{
    SrcPane pane;
    static const char* const kMagics[] = { "pan1", "pic1", "txt1", "wnd1", "bnd1", "prt1" };
    for (int type = 0; type < 6; ++type) {
        if (magic == kMagics[type])
            pane.type = static_cast<PaneType>(type);
    }
    uint8_t flags = in.u8(sec + 8), origin = in.u8(sec + 9), flagEx = in.u8(sec + 11);
    pane.alpha = in.u8(sec + 10);
    pane.name = in.name(sec + 12, sec + 0x24);
    pane.visible = flags & 1;
    pane.influencedAlpha = flags & 2;
    pane.magnified = flagEx & 2;
    pane.originX = originX(origin & 3);
    pane.originY = originY((origin >> 2) & 3);
    if (origin >> 4) {
        pane.parentX = originX((origin >> 4) & 3);
        pane.parentY = originY((origin >> 6) & 3);
    }
    pane.tx = in.f32(sec + 0x2C);
    pane.ty = in.f32(sec + 0x30);
    pane.rotX = in.f32(sec + 0x38);
    pane.rotY = in.f32(sec + 0x3C);
    pane.rotZ = in.f32(sec + 0x40);
    pane.scaleX = in.f32(sec + 0x44);
    pane.scaleY = in.f32(sec + 0x48);
    pane.width = in.f32(sec + 0x4C);
    pane.height = in.f32(sec + 0x50);
    return pane;
}

bool readBflyt(Bytes in, SrcLayout& lyt, std::string& why)
{
    if (in.tag(0) != "FLYT")
        return fail(why, "not a BFLYT");
    size_t o = in.u16(6);
    unsigned sections = in.u16(0x10);
    std::vector<size_t> stack;
    size_t last = SIZE_MAX;
    int groupDepth = 0;
    for (unsigned n = 0; n < sections && in.ok(); ++n) {
        std::string magic = in.tag(o);
        uint32_t size = in.u32(o + 4);
        size_t end = o + size;
        if (size < 8 || end > in.size())
            return fail(why, magic + " section runs past the file");
        if (magic == "lyt1") {
            lyt.width = in.f32(o + 12);
            lyt.height = in.f32(o + 16);
        } else if (magic == "txl1")
            lyt.textures = nameList(in, o, end);
        else if (magic == "fnl1")
            lyt.fonts = nameList(in, o, end);
        else if (magic == "mat1") {
            if (!readMaterials(in, o, end, lyt, why))
                return false;
        } else if (magic == "pan1" || magic == "pic1" || magic == "txt1" || magic == "wnd1" || magic == "bnd1" || magic == "prt1") {
            SrcPane pane = readPane(in, o, magic);
            if (magic == "pic1") {
                for (int i = 0; i < 4; ++i)
                    pane.vertexColors[i] = in.rgba(o + 0x54 + 4 * i);
                pane.material = in.u16(o + 0x64);
                pane.hasUv = readUv(in, o + 0x66, pane.uv);
            } else if (magic == "txt1") {
                pane.material = in.u16(o + 0x58);
                uint16_t font = in.u16(o + 0x5A);
                if (font >= lyt.fonts.size())
                    return fail(why, "text pane " + pane.name + " names font " + std::to_string(font));
                pane.font = lyt.fonts[font];
                pane.textX = originX(in.u8(o + 0x5C) & 3);
                pane.textY = originY((in.u8(o + 0x5C) >> 2) & 3);
                pane.colors[0] = in.rgba(o + 0x68);
                pane.colors[1] = in.rgba(o + 0x6C);
                pane.fontHeight = in.f32(o + 0x74);
                pane.charSpace = in.f32(o + 0x78);
                pane.lineSpace = in.f32(o + 0x7C);
                if ((in.u8(o + 0x5E) & 1) && size >= 0x9C) {
                    pane.shadow = true;
                    pane.shadowX = in.f32(o + 0x84);
                    pane.shadowY = -in.f32(o + 0x88);
                    pane.shadowScaleX = in.f32(o + 0x8C);
                    pane.shadowScaleY = in.f32(o + 0x90);
                    pane.shadowColors[0] = in.rgba(o + 0x94);
                    pane.shadowColors[1] = in.rgba(o + 0x98);
                }
            } else if (magic == "wnd1") {
                for (int i = 0; i < 4; ++i) {
                    pane.inflation[i] = in.i16(o + 0x54 + 2 * i);
                    pane.frameSize[i] = in.u16(o + 0x5C + 2 * i);
                }
                unsigned frames = in.u8(o + 0x64);
                pane.windowFlags = in.u8(o + 0x65);
                if (((pane.windowFlags >> 2) & 3) == 3)
                    return fail(why, "window " + pane.name + " isn't " + kWindowKinds);
                if (frames > 8)
                    return fail(why, "window " + pane.name + " has " + std::to_string(frames) + " frames");
                size_t content = o + in.u32(o + 0x68), frameTable = o + in.u32(o + 0x6C);
                for (unsigned i = 0; i < frames; ++i) {
                    size_t frame = o + in.u32(frameTable + 4 * i);
                    pane.frames.push_back({ in.u16(frame), in.u8(frame + 2) });
                }
                for (int i = 0; i < 4; ++i)
                    pane.contentColors[i] = in.rgba(content + 4 * i);
                pane.contentMaterial = in.u16(content + 16);
                pane.hasContentUv = readUv(in, content + 18, pane.contentUv);
            } else if (magic == "prt1") {
                uint32_t props = in.u32(o + 0x54);
                pane.magnifyX = in.f32(o + 0x58);
                pane.magnifyY = in.f32(o + 0x5C);
                pane.part = in.name(o + 0x60 + 40 * static_cast<size_t>(props), end);
            }
            lyt.panes.push_back(std::move(pane));
            size_t index = lyt.panes.size() - 1;
            if (index && stack.empty())
                return fail(why, "pane " + lyt.panes[index].name + " comes after the root with no parent");
            if (index)
                lyt.panes[stack.back()].children.push_back(index);
            last = index;
        } else if (magic == "pas1") {
            if (last == SIZE_MAX)
                return fail(why, "children start before any pane");
            stack.push_back(last);
        } else if (magic == "pae1") {
            if (stack.empty())
                return fail(why, "more children ends than starts");
            stack.pop_back();
        } else if (magic == "grp1") {
            // The top-level group is the layout's RootGroup, which lists nothing.
            if (groupDepth) {
                std::string name = in.name(o + 8, o + 0x2A);
                std::vector<std::string> members;
                uint16_t count = in.u16(o + 0x2A);
                for (uint16_t i = 0; i < count; ++i)
                    members.push_back(in.name(o + 0x2C + i * 0x18, o + 0x2C + (i + 1) * 0x18));
                auto found = std::find_if(lyt.groups.begin(), lyt.groups.end(), [&](const auto& group) { return group.first == name; });
                if (found != lyt.groups.end())
                    found->second = std::move(members);
                else
                    lyt.groups.emplace_back(name, std::move(members));
            }
        } else if (magic == "grs1")
            ++groupDepth;
        else if (magic == "gre1")
            --groupDepth;
        o = end;
    }
    if (!in.ok())
        return fail(why, "the BFLYT runs past its end");
    if (lyt.panes.empty())
        return fail(why, "the BFLYT has no panes");
    return true;
}

struct SrcKey {
    float frame, value, slope;
};

struct SrcTrack {
    std::string tag;
    uint8_t index, target;
    bool hermite;
    std::vector<SrcKey> keys;
};

struct SrcEntry {
    std::string name, rawName;
    bool material;
    std::vector<SrcTrack> tracks;
};

struct SrcAnimation {
    std::string tag;
    bool tagged { false };
    std::vector<std::string> groups;
    uint16_t frames { 0 };
    bool loop { false };
    bool hasInfo { false };
    std::vector<std::string> textures;
    std::vector<SrcEntry> entries;
};

bool readBflan(Bytes in, SrcAnimation& anim, std::string& why)
{
    if (in.tag(0) != "FLAN")
        return fail(why, "not a BFLAN");
    size_t o = in.u16(6);
    unsigned sections = in.u16(0x10);
    for (unsigned n = 0; n < sections && in.ok(); ++n) {
        std::string magic = in.tag(o);
        uint32_t size = in.u32(o + 4);
        size_t end = o + size;
        if (size < 8 || end > in.size())
            return fail(why, magic + " section runs past the file");
        if (magic == "pat1") {
            uint16_t groups = in.u16(o + 10);
            anim.tag = in.name(o + in.u32(o + 12), end);
            anim.tagged = true;
            size_t table = o + in.u32(o + 16);
            for (uint16_t i = 0; i < groups; ++i)
                anim.groups.push_back(in.name(table + i * 0x24, table + (i + 1) * 0x24));
        } else if (magic == "pai1") {
            anim.hasInfo = true;
            anim.frames = in.u16(o + 8);
            anim.loop = in.u8(o + 10);
            uint16_t textures = in.u16(o + 12), entries = in.u16(o + 14);
            size_t table = o + in.u32(o + 16);
            for (uint16_t t = 0; t < textures; ++t)
                anim.textures.push_back(in.name(o + 20 + in.u32(o + 20 + 4 * t), end));
            for (uint16_t e = 0; e < entries && in.ok(); ++e) {
                size_t eo = o + in.u32(table + 4 * e);
                SrcEntry entry;
                entry.name = in.name(eo, eo + 28);
                entry.rawName = in.raw(eo, eo + 28);
                uint8_t tags = in.u8(eo + 28);
                entry.material = in.u8(eo + 29) == 1;
                for (uint8_t t = 0; t < tags && in.ok(); ++t) {
                    size_t at = eo + in.u32(eo + 32 + 4 * t);
                    std::string tag = in.tag(at);
                    uint8_t count = in.u8(at + 4);
                    for (uint8_t g = 0; g < count && in.ok(); ++g) {
                        size_t go = at + in.u32(at + 8 + 4 * g);
                        SrcTrack track;
                        track.tag = tag;
                        track.index = in.u8(go);
                        track.target = in.u8(go + 1);
                        track.hermite = in.u8(go + 2) == 2;
                        uint16_t keys = in.u16(go + 4);
                        size_t ko = go + in.u32(go + 8);
                        for (uint16_t k = 0; k < keys; ++k) {
                            if (track.hermite)
                                track.keys.push_back({ in.f32(ko + 12 * k), in.f32(ko + 12 * k + 4), in.f32(ko + 12 * k + 8) });
                            else
                                track.keys.push_back({ in.f32(ko + 8 * k), static_cast<float>(in.u16(ko + 8 * k + 4)), 0 });
                        }
                        entry.tracks.push_back(std::move(track));
                    }
                }
                anim.entries.push_back(std::move(entry));
            }
        }
        o = end;
    }
    if (!in.ok())
        return fail(why, "the BFLAN runs past its end");
    if (!anim.hasInfo)
        return fail(why, "the BFLAN has no pai1");
    return true;
}

// The spec's name for an animated prop: the tag's own name for its target, or "<tag>_<target>".
std::string propName(const std::string& tag, unsigned target)
{
    static const struct {
        const char* tag;
        std::vector<const char*> names;
    } kTargets[] = {
        { "FLPA", { "x", "y", "z", "rot_x", "rot_y", "rot_z", "scale_x", "scale_y", "width", "height" } },
        { "FLVC", { "lt_r", "lt_g", "lt_b", "lt_a", "rt_r", "rt_g", "rt_b", "rt_a", "lb_r", "lb_g", "lb_b", "lb_a", "rb_r", "rb_g", "rb_b", "rb_a", "alpha" } },
        { "FLVI", { "visible" } },
        { "FLMC", { "black_r", "black_g", "black_b", "black_a", "white_r", "white_g", "white_b", "white_a" } },
        { "FLTS", { "tex_u", "tex_v", "tex_rot", "tex_scale_u", "tex_scale_v" } },
        { "FLTP", { "tex_pattern" } },
        { "FLIM", { "ind_rot", "ind_scale_u", "ind_scale_v" } },
        { "FLAC", { "alpha_ref" } },
    };
    for (const auto& known : kTargets) {
        if (tag == known.tag && target < known.names.size())
            return known.names[target];
    }
    std::string lower = tag;
    for (char& c : lower)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return lower + "_" + std::to_string(target);
}

int propIndex(const std::string& name)
{
    for (size_t i = 0; i < std::size(kPropNames); ++i) {
        if (name == kPropNames[i])
            return static_cast<int>(i);
    }
    return -1;
}

// A path's last part without its last extension, as Python's Path.stem has it.
std::string stem(const std::string& path)
{
    size_t slash = path.rfind('/');
    std::string base = slash == std::string::npos ? path : path.substr(slash + 1);
    size_t dot = base.rfind('.');
    return dot == std::string::npos || dot == 0 ? base : base.substr(0, dot);
}

// Where each pane lands at rest, walked in draw order from the root.
struct Placed {
    size_t source;
    int parent;
    float x, y;
    double rect[4];
};

void place(const SrcLayout& lyt, size_t index, int parent, double ax, double ay, double sx, double sy, const double* box, std::vector<Placed>& out)
{
    const SrcPane& p = lyt.panes[index];
    double x = p.tx, y = -static_cast<double>(p.ty);
    if (box && p.parentX != OriginX::Center)
        ax = p.parentX == OriginX::Left ? box[0] : box[0] + box[2];
    if (box && p.parentY != OriginY::Center)
        ay = p.parentY == OriginY::Top ? box[1] : box[1] + box[3];
    double px = ax + x * sx, py = ay + y * sy;
    double csx = sx * p.scaleX, csy = sy * p.scaleY;
    double w = p.width * csx, h = p.height * csy;
    double left = p.originX == OriginX::Center ? px - w / 2 : p.originX == OriginX::Left ? px : px - w;
    double top = p.originY == OriginY::Center ? py - h / 2 : p.originY == OriginY::Top ? py : py - h;
    Placed placed { index, parent, static_cast<float>(x), static_cast<float>(y), { left, top, w, h } };
    out.push_back(placed);
    int self = static_cast<int>(out.size() - 1);
    double here[4] = { left, top, w, h };
    for (size_t child : p.children)
        place(lyt, child, self, px, py, csx, csy, here, out);
}

template <typename T>
bool sameNames(const char* kind, const std::vector<T>& have, const char* const* names, uint16_t count, std::string& why)
{
    if (have.size() != count)
        return fail(why, std::to_string(have.size()) + " " + kind + "s where the names have " + std::to_string(count));
    for (uint16_t i = 0; i < count; ++i) {
        if (have[i] != names[i])
            return fail(why, std::string(kind) + " " + std::to_string(i) + " is " + have[i] + ", not " + names[i]);
    }
    return true;
}

} // namespace

int textureIdNamed(const std::string& id)
{
    auto found = std::lower_bound(std::begin(kTextureNames), std::end(kTextureNames), id,
        [](const char* name, const std::string& wanted) { return strcmp(name, wanted.c_str()) < 0; });
    if (found == std::end(kTextureNames) || id != *found)
        return -1;
    return static_cast<int>(found - std::begin(kTextureNames));
}

bool textureFromBflim(const uint8_t* bytes, size_t size, Texture& texture)
{
    Present::BflimInfo info;
    if (!Present::readBflim(bytes, size, info))
        return false;
    texture.width = static_cast<uint16_t>(info.width);
    texture.height = static_cast<uint16_t>(info.height);
    texture.surfaceFormat = info.surfaceFormat;
    texture.tileMode = info.tileMode;
    texture.swizzle = info.swizzle;
    texture.imageSize = info.imageSize;
    // A layout's BFLIM starts with its image.
    texture.imageOffset = 0;
    texture.alignment = info.alignment;
    texture.compMap = info.compMap;
    return true;
}

std::unique_ptr<ReadLayout> readLayout(const LayoutNames& names, const LayoutMembers& members, std::string& why)
{
    std::string layoutFile;
    for (const auto& [member, bytes] : members) {
        if (member.rfind("blyt/", 0) == 0 && member.size() > 6 && member.compare(member.size() - 6, 6, ".bflyt") == 0) {
            layoutFile = member;
            break;
        }
    }
    if (layoutFile.empty()) {
        why = "no BFLYT";
        return nullptr;
    }
    if (stem(layoutFile) != names.name) {
        why = layoutFile + " isn't " + names.name;
        return nullptr;
    }
    SrcLayout lyt;
    const std::vector<uint8_t>& lytBytes = *members.at(layoutFile);
    if (!readBflyt(Bytes(lytBytes.data(), lytBytes.size()), lyt, why)) {
        why = layoutFile + ": " + why;
        return nullptr;
    }

    // Two materials can differ only by a trailing space in the file. The later one gets a _ on its
    // name, and animations find them by the name the file has.
    std::map<std::string, std::string> byRaw;
    for (SrcMaterial& mat : lyt.materials) {
        auto taken = [&](const std::string& name) {
            for (const auto& [raw, given] : byRaw) {
                if (given == name)
                    return true;
            }
            return false;
        };
        while (taken(mat.name)) {
            auto own = byRaw.find(mat.rawName);
            if (own != byRaw.end() && own->second == mat.name)
                break;
            mat.name += "_";
        }
        byRaw[mat.rawName] = mat.name;
    }
    // Materials with the same name are one, in the first one's place with the last one's look.
    std::vector<std::string> materialNames;
    std::vector<size_t> slot, last;
    for (size_t index = 0; index < lyt.materials.size(); ++index) {
        auto found = std::find(materialNames.begin(), materialNames.end(), lyt.materials[index].name);
        slot.push_back(static_cast<size_t>(found - materialNames.begin()));
        if (found == materialNames.end()) {
            materialNames.push_back(lyt.materials[index].name);
            last.push_back(index);
        } else
            last[slot.back()] = index;
    }

    std::vector<Placed> placed;
    place(lyt, 0, -1, lyt.width / 2.0, lyt.height / 2.0, 1.0, 1.0, nullptr, placed);
    if (placed.size() != lyt.panes.size()) {
        why = "only " + std::to_string(placed.size()) + " of " + std::to_string(lyt.panes.size()) + " panes hang off the root";
        return nullptr;
    }

    std::vector<std::string> paneNames, groupNames;
    for (const Placed& at : placed)
        paneNames.push_back(lyt.panes[at.source].name);
    for (const auto& group : lyt.groups)
        groupNames.push_back(group.first);
    if (!sameNames("pane", paneNames, names.panes, names.paneCount, why) || !sameNames("material", materialNames, names.materials, names.materialCount, why)
        || !sameNames("group", groupNames, names.groups, names.groupCount, why))
        return nullptr;

    auto out = std::make_unique<ReadLayout>();
    auto keep = [&](const std::string& text) { return out->strings.emplace_back(text).c_str(); };
    auto paneNamed = [&](const std::string& name) -> int {
        for (size_t i = 0; i < paneNames.size(); ++i) {
            if (paneNames[i] == name)
                return static_cast<int>(i);
        }
        return -1;
    };
    auto materialNamed = [&](const std::string& name) -> int {
        for (size_t i = 0; i < materialNames.size(); ++i) {
            if (materialNames[i] == name)
                return static_cast<int>(i);
        }
        return -1;
    };
    auto textureOf = [&](const std::string& name) { return textureIdNamed(std::string(names.id) + "/" + stem(name)); };

    // Each material's owner is the last pane in draw order that draws with it.
    std::vector<int> owners(materialNames.size(), -1);
    for (size_t i = 0; i < placed.size(); ++i) {
        const SrcPane& p = lyt.panes[placed[i].source];
        auto own = [&](unsigned material) {
            if (material < slot.size())
                owners[slot[material]] = static_cast<int>(i);
        };
        if (p.type == PaneType::Picture || p.type == PaneType::Text)
            own(static_cast<unsigned>(p.material));
        if (p.type == PaneType::Window) {
            own(p.contentMaterial);
            for (const SrcFrame& frame : p.frames)
                own(frame.material);
        }
    }

    for (size_t index = 0; index < materialNames.size(); ++index) {
        const SrcMaterial& src = lyt.materials[last[index]];
        Material mat {};
        mat.name = keep(src.name);
        mat.owner = static_cast<int16_t>(owners[index]);
        mat.black = src.black;
        mat.white = src.white;
        mat.mapCount = static_cast<uint8_t>(src.maps.size());
        for (int map = 0; map < 3; ++map) {
            MapRef& ref = mat.maps[map];
            ref = { -1, Wrap::Clamp, Wrap::Clamp, false, 0, 0, 0, 1, 1 };
            mat.texgen[map] = TexGen::Uv;
            if (map >= static_cast<int>(src.maps.size()))
                continue;
            const SrcMap& from = src.maps[map];
            int texture = textureOf(from.texture);
            if (texture < 0) {
                why = "material " + src.name + "'s texture " + from.texture + " isn't a known one";
                return nullptr;
            }
            ref = { static_cast<int16_t>(texture), static_cast<Wrap>(from.wrapU), static_cast<Wrap>(from.wrapV), from.linear, from.u, from.v, from.rot,
                from.scaleU, from.scaleV };
            mat.texgen[map] = static_cast<TexGen>(from.texgen);
        }
        mat.blend = src.blend;
        mat.blendAlpha = src.blendAlpha;
        mat.alphaCompare = src.compare;
        mat.alphaRef = src.compareRef;
        mat.tevCount = src.tevCount;
        for (int stage = 0; stage < 3; ++stage)
            mat.tev[stage] = stage < src.tevCount ? src.tev[stage] : TevStage { Tev::Replace, Tev::Replace };
        mat.indirectScaleU = src.indirectScaleU;
        mat.indirectScaleV = src.indirectScaleV;
        mat.projection = src.projection;
        out->materials.push_back(mat);
    }

    for (const Placed& at : placed) {
        const SrcPane& p = lyt.panes[at.source];
        Pane pane {};
        pane.name = keep(p.name);
        pane.parent = static_cast<int16_t>(at.parent);
        pane.type = p.type;
        pane.visible = p.visible;
        pane.influencedAlpha = p.influencedAlpha;
        pane.magnified = p.magnified;
        pane.originX = p.originX;
        pane.originY = p.originY;
        pane.parentOriginX = p.parentX;
        pane.parentOriginY = p.parentY;
        pane.alpha = p.alpha;
        pane.x = at.x;
        pane.y = at.y;
        pane.rotX = p.rotX;
        pane.rotY = p.rotY;
        pane.rotZ = p.rotZ;
        pane.scaleX = p.scaleX;
        pane.scaleY = p.scaleY;
        pane.width = p.width;
        pane.height = p.height;
        for (int i = 0; i < 4; ++i)
            pane.rect[i] = static_cast<float>(at.rect[i]);
        pane.material = -1;
        pane.window = -1;
        pane.text = -1;
        if (p.type == PaneType::Picture || p.type == PaneType::Text) {
            if (p.material < 0 || p.material >= static_cast<int>(lyt.materials.size())) {
                why = "pane " + p.name + " names material " + std::to_string(p.material);
                return nullptr;
            }
            pane.material = static_cast<int16_t>(slot[p.material]);
        }
        for (int i = 0; i < 4; ++i) {
            pane.vertexColors[i] = p.vertexColors[i];
            pane.uv[i][0] = p.hasUv ? p.uv[i][0] : kDefaultUv[i][0];
            pane.uv[i][1] = p.hasUv ? p.uv[i][1] : kDefaultUv[i][1];
        }
        pane.part = keep(p.part);
        pane.magnifyX = p.magnifyX;
        pane.magnifyY = p.magnifyY;
        if (p.type == PaneType::Window) {
            pane.window = static_cast<int16_t>(out->windows.size());
            Window window {};
            window.kind = static_cast<WindowKind>((p.windowFlags >> 2) & 3);
            window.oneFrame = p.frames.size() == 1;
            window.drawContent = !(p.windowFlags & 0x10);
            window.vertexColorForAll = p.windowFlags & 2;
            for (int i = 0; i < 4; ++i) {
                window.inflation[i] = p.inflation[i];
                window.frameSize[i] = p.frameSize[i];
                window.contentVertexColors[i] = p.contentColors[i];
                window.contentUv[i][0] = p.hasContentUv ? p.contentUv[i][0] : kDefaultUv[i][0];
                window.contentUv[i][1] = p.hasContentUv ? p.contentUv[i][1] : kDefaultUv[i][1];
            }
            if (p.contentMaterial >= lyt.materials.size()) {
                why = "window " + p.name + " names material " + std::to_string(p.contentMaterial);
                return nullptr;
            }
            window.contentMaterial = static_cast<int16_t>(slot[p.contentMaterial]);
            window.frameCount = static_cast<uint8_t>(p.frames.size());
            for (int i = 0; i < 8; ++i) {
                bool has = i < static_cast<int>(p.frames.size());
                if (has && p.frames[i].material >= lyt.materials.size()) {
                    why = "window " + p.name + " names material " + std::to_string(p.frames[i].material);
                    return nullptr;
                }
                window.frameMaterial[i] = has ? static_cast<int16_t>(slot[p.frames[i].material]) : -1;
                window.frameFlip[i] = has ? p.frames[i].flip : 0;
            }
            out->windows.push_back(window);
        }
        if (p.type == PaneType::Text) {
            pane.text = static_cast<int16_t>(out->texts.size());
            // The fonts are the console's CafeStd at an em the pane's height makes: 1000 units, 1060
            // up, 220 down.
            double h = p.fontHeight;
            Text text {};
            text.emPx = static_cast<float>(std::round(h * 1000 / 1280 * 1000) / 1000);
            text.ascentPx = static_cast<float>(std::round(h * 1060 / 1280 * 1000) / 1000);
            text.linePx = p.fontHeight;
            text.charSpace = p.charSpace;
            text.lineSpace = p.lineSpace;
            text.alignX = p.textX;
            text.alignY = p.textY;
            text.colorTop = p.colors[0];
            text.colorBottom = p.colors[1];
            text.stringKey = keep("");
            text.shadow = p.shadow;
            text.shadowX = p.shadow ? p.shadowX : 0;
            text.shadowY = p.shadow ? p.shadowY : 0;
            text.shadowScaleX = p.shadow ? p.shadowScaleX : 1;
            text.shadowScaleY = p.shadow ? p.shadowScaleY : 1;
            text.shadowTop = p.shadow ? p.shadowColors[0] : Rgba {};
            text.shadowBottom = p.shadow ? p.shadowColors[1] : Rgba {};
            text.bitmapFont = p.font.rfind("barimonoL", 0) == 0 ? 2 : p.font.rfind("barimono", 0) == 0 ? 1 : 0;
            out->texts.push_back(text);
        }
        out->panes.push_back(pane);
    }

    for (const auto& [name, list] : lyt.groups) {
        Group group {};
        group.name = keep(name);
        group.firstMember = static_cast<uint16_t>(out->groupMembers.size());
        group.memberCount = static_cast<uint16_t>(list.size());
        for (const std::string& member : list) {
            int pane = paneNamed(member);
            if (pane < 0) {
                why = "group " + name + " lists " + member + ", which isn't a pane";
                return nullptr;
            }
            out->groupMembers.push_back(static_cast<int16_t>(pane));
        }
        out->groups.push_back(group);
    }

    std::vector<std::string> animationNames;
    for (const auto& [member, bytes] : members) {
        if (member.rfind("anim/", 0) != 0)
            continue;
        SrcAnimation src;
        if (!readBflan(Bytes(bytes->data(), bytes->size()), src, why)) {
            why = member + ": " + why;
            return nullptr;
        }
        Animation anim {};
        std::string name = src.tagged ? src.tag : stem(member);
        animationNames.push_back(name);
        anim.name = keep(name);
        anim.frames = src.frames;
        anim.loop = src.loop;
        anim.eachGroup = false;
        anim.firstGroup = static_cast<uint16_t>(out->animationGroups.size());
        anim.groupCount = static_cast<uint16_t>(src.groups.size());
        for (const std::string& group : src.groups) {
            auto found = std::find(groupNames.begin(), groupNames.end(), group);
            if (found == groupNames.end()) {
                why = member + " plays group " + group + ", which the layout doesn't have";
                return nullptr;
            }
            out->animationGroups.push_back(static_cast<int16_t>(found - groupNames.begin()));
        }
        anim.firstPattern = static_cast<uint16_t>(out->patterns.size());
        anim.patternCount = static_cast<uint16_t>(src.textures.size());
        for (const std::string& texture : src.textures) {
            int id = textureOf(texture);
            if (id < 0) {
                why = member + " swaps in " + texture + ", which isn't a known texture";
                return nullptr;
            }
            out->patterns.push_back(static_cast<int16_t>(id));
        }
        anim.firstTrack = static_cast<uint16_t>(out->tracks.size());
        for (const SrcEntry& entry : src.entries) {
            for (const SrcTrack& from : entry.tracks) {
                std::string prop = propName(from.tag, from.target);
                int propAt = propIndex(prop);
                if (propAt < 0) {
                    why = member + " animates " + prop + ", which isn't a known prop";
                    return nullptr;
                }
                Track track {};
                track.pane = -1;
                track.material = -1;
                if (entry.material) {
                    auto raw = byRaw.find(entry.rawName);
                    track.material = static_cast<int16_t>(materialNamed(raw != byRaw.end() ? raw->second : entry.name));
                    track.texMap = from.index;
                } else
                    track.pane = static_cast<int16_t>(paneNamed(entry.name));
                track.prop = static_cast<Prop>(propAt);
                track.curve = from.hermite ? Curve::Hermite : Curve::Step;
                track.firstKey = static_cast<uint16_t>(out->keys.size());
                track.keyCount = static_cast<uint16_t>(from.keys.size());
                bool flip = from.tag == "FLPA" && prop == "y";
                for (const SrcKey& key : from.keys)
                    out->keys.push_back({ key.frame, flip ? -key.value : key.value, flip ? -key.slope : key.slope });
                out->tracks.push_back(track);
            }
        }
        anim.trackCount = static_cast<uint16_t>(out->tracks.size() - anim.firstTrack);
        out->animations.push_back(anim);
    }
    if (!sameNames("animation", animationNames, names.animations, names.animationCount, why))
        return nullptr;

    Layout& view = out->layout;
    view.name = keep(names.name);
    view.width = lyt.width;
    view.height = lyt.height;
    view.panes = out->panes.data();
    view.paneCount = static_cast<uint16_t>(out->panes.size());
    view.materials = out->materials.data();
    view.materialCount = static_cast<uint16_t>(out->materials.size());
    view.windows = out->windows.data();
    view.windowCount = static_cast<uint16_t>(out->windows.size());
    view.texts = out->texts.data();
    view.textCount = static_cast<uint16_t>(out->texts.size());
    view.groups = out->groups.data();
    view.groupCount = static_cast<uint16_t>(out->groups.size());
    view.groupMembers = out->groupMembers.data();
    view.animations = out->animations.data();
    view.animationCount = static_cast<uint16_t>(out->animations.size());
    view.animationGroups = out->animationGroups.data();
    view.tracks = out->tracks.data();
    view.keys = out->keys.data();
    view.patterns = out->patterns.data();
    return out;
}

} // namespace BiscottiWeb
