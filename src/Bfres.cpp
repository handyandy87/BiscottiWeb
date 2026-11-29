// Bfres.h's readers. Offsets in the file are relative to the field that holds them, 0 for none.

#include "Bfres.h"

#include <cmath>
#include <cstring>

namespace BiscottiWeb {

namespace {

constexpr size_t kMaxNameBytes = 256;
constexpr size_t kMaxGroupEntries = 4096;
constexpr size_t kMaxMatrixSlots = 1024;

constexpr uint32_t kGx2AttribUint8 = 0x100;
constexpr uint32_t kGx2AttribUint8x2 = 0x104;
constexpr uint32_t kGx2AttribUint8x4 = 0x10a;
constexpr uint32_t kGx2AttribSnorm10x3x2 = 0x20b;
constexpr uint32_t kGx2AttribFloat16x4 = 0x80f;
constexpr uint32_t kGx2AttribFloat32x3 = 0x811;
constexpr uint32_t kGx2AttribFloat32x4 = 0x813;
constexpr uint32_t kGx2PrimitiveTriangles = 4;

// Big endian reads inside one file. A read outside it gives 0 and marks the view bad, so a run of
// reads can be checked once at the end.
class View {
public:
    View(const uint8_t* data, size_t size)
        : m_data(data)
        , m_size(size)
    {
    }

    size_t size() const { return m_size; }
    bool bad() const { return m_bad; }

    // Whether count items of stride bytes fit from at to the end.
    bool fits(size_t at, size_t count, size_t stride) const
    {
        if (at > m_size)
            return false;
        return stride == 0 || count <= (m_size - at) / stride;
    }

    uint8_t u8(size_t at)
    {
        if (!fits(at, 1, 1))
            return fail();
        return m_data[at];
    }

    uint16_t u16(size_t at)
    {
        if (!fits(at, 1, 2))
            return fail();
        return static_cast<uint16_t>((m_data[at] << 8) | m_data[at + 1]);
    }

    uint32_t u32(size_t at)
    {
        if (!fits(at, 1, 4))
            return fail();
        const uint8_t* p = m_data + at;
        return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) | (static_cast<uint32_t>(p[2]) << 8) | p[3];
    }

    float f32(size_t at)
    {
        uint32_t bits = u32(at);
        float value;
        memcpy(&value, &bits, sizeof(value));
        if (!std::isfinite(value))
            return static_cast<float>(fail());
        return value;
    }

    // The target of the relative offset at at, or 0 when it's 0. A target outside the file, or the
    // file's first byte, marks the view bad.
    size_t rel(size_t at)
    {
        int32_t offset = static_cast<int32_t>(u32(at));
        if (!offset || m_bad)
            return 0;
        long long target = static_cast<long long>(at) + offset;
        if (target <= 0 || static_cast<unsigned long long>(target) >= m_size)
            return fail();
        return static_cast<size_t>(target);
    }

    std::string name(size_t at)
    {
        if (!at || at >= m_size) {
            fail();
            return {};
        }
        size_t stop = at;
        while (stop < m_size && stop - at < kMaxNameBytes && m_data[stop])
            ++stop;
        if (stop >= m_size || m_data[stop]) {
            fail();
            return {};
        }
        return std::string(reinterpret_cast<const char*>(m_data + at), stop - at);
    }

    bool magic(size_t at, const char* tag) { return fits(at, 1, 4) && !memcmp(m_data + at, tag, 4); }

    int fail()
    {
        m_bad = true;
        return 0;
    }

private:
    const uint8_t* m_data;
    size_t m_size;
    bool m_bad { false };
};

struct GroupEntry {
    std::string name;
    size_t data;
};

// An index group: u32 size, s32 count, then a root and count entries of 16 bytes, each with its
// name and data offsets at 8 and 12. Read in order; the search tree isn't used.
bool readGroup(View& view, size_t at, std::vector<GroupEntry>& entries)
{
    entries.clear();
    if (!at)
        return true;
    int32_t count = static_cast<int32_t>(view.u32(at + 4));
    if (count < 0 || static_cast<size_t>(count) > kMaxGroupEntries || !view.fits(at + 8, static_cast<size_t>(count) + 1, 16))
        return false;
    for (int32_t i = 1; i <= count; ++i) {
        size_t entry = at + 8 + 16 * static_cast<size_t>(i);
        GroupEntry e;
        e.name = view.name(view.rel(entry + 8));
        e.data = view.rel(entry + 12);
        if (view.bad() || !e.data)
            return false;
        entries.push_back(std::move(e));
    }
    return !view.bad();
}

// The header's checks, and the group of kind (0 models, 2 skeletal animations).
bool openFile(View& view, int kind, std::vector<GroupEntry>& entries, std::string& reason)
{
    if (view.size() < 0x6c || !view.magic(0, "FRES")) {
        reason = "not a BFRES";
        return false;
    }
    uint32_t version = view.u32(4);
    if (version < 0x03040000 || version >= 0x04000000 || view.u16(8) != 0xfeff) {
        reason = "BFRES version or byte order";
        return false;
    }
    if (view.u32(0x0c) != view.size()) {
        reason = "BFRES size doesn't match";
        return false;
    }
    if (!readGroup(view, view.rel(0x20 + 4 * kind), entries)) {
        reason = "BFRES index group is broken";
        return false;
    }
    return true;
}

const GroupEntry* findEntry(const std::vector<GroupEntry>& entries, const char* name)
{
    for (const GroupEntry& e : entries) {
        if (e.name == name)
            return &e;
    }
    return nullptr;
}

float half(uint16_t h)
{
    int exponent = (h >> 10) & 0x1f;
    int mantissa = h & 0x3ff;
    float value;
    if (exponent == 0)
        value = std::ldexp(static_cast<float>(mantissa), -24);
    else if (exponent == 31)
        value = 0;
    else
        value = std::ldexp(static_cast<float>(mantissa | 0x400), exponent - 25);
    return (h & 0x8000) ? -value : value;
}

// 10 bits signed, x in the lowest bits.
float snorm10(uint32_t word, int shift)
{
    int value = static_cast<int>((word >> shift) & 0x3ff);
    if (value & 0x200)
        value -= 0x400;
    return std::fmax(static_cast<float>(value) / 511.0f, -1.0f);
}

size_t attribBytes(uint32_t format)
{
    switch (format) {
    case kGx2AttribUint8:
        return 1;
    case kGx2AttribUint8x2:
        return 2;
    case kGx2AttribUint8x4:
    case kGx2AttribSnorm10x3x2:
        return 4;
    case kGx2AttribFloat16x4:
        return 8;
    case kGx2AttribFloat32x3:
        return 12;
    case kGx2AttribFloat32x4:
        return 16;
    }
    return 0;
}

// 3 floats from a position or normal attribute.
bool readVector(View& view, size_t at, uint32_t format, float* out)
{
    switch (format) {
    case kGx2AttribFloat16x4:
        for (int i = 0; i < 3; ++i)
            out[i] = half(view.u16(at + 2 * i));
        return true;
    case kGx2AttribFloat32x3:
    case kGx2AttribFloat32x4:
        for (int i = 0; i < 3; ++i)
            out[i] = view.f32(at + 4 * i);
        return true;
    case kGx2AttribSnorm10x3x2: {
        uint32_t word = view.u32(at);
        out[0] = snorm10(word, 0);
        out[1] = snorm10(word, 10);
        out[2] = snorm10(word, 20);
        return true;
    }
    }
    return false;
}

bool readVertices(View& view, size_t at, const BfresSkeleton& skeleton, BfresVertices& out, std::string& reason)
{
    reason = "vertex buffer is broken";
    if (!view.magic(at, "FVTX"))
        return false;
    size_t attribCount = view.u8(at + 4);
    size_t bufferCount = view.u8(at + 5);
    out.count = view.u32(at + 8);
    out.skinCount = view.u8(at + 0x0c);
    size_t attribs = view.rel(at + 0x10);
    size_t buffers = view.rel(at + 0x18);
    if (view.bad() || out.count > kMaxBfresVertices || !attribs || !buffers || !view.fits(attribs, attribCount, 12) || !view.fits(buffers, bufferCount, 0x18))
        return false;
    if (out.skinCount > 1) {
        reason = "smooth skinning";
        return false;
    }
    bool havePosition = false;
    out.positions.assign(out.count * 3, 0);
    out.normals.assign(out.count * 3, 0);
    out.matrixSlots.clear();
    for (size_t a = 0; a < attribCount; ++a) {
        size_t attrib = attribs + 12 * a;
        std::string name = view.name(view.rel(attrib));
        size_t bufferIndex = view.u8(attrib + 4);
        size_t offset = view.u16(attrib + 6);
        uint32_t format = view.u32(attrib + 8);
        int kind = name == "_p0" ? 0 : name == "_n0" ? 1 : name == "_i0" ? 2 : -1;
        if (view.bad() || bufferIndex >= bufferCount)
            return false;
        if (kind < 0)
            continue;
        size_t bytes = attribBytes(format);
        bool slotFormat = format == kGx2AttribUint8 || format == kGx2AttribUint8x2 || format == kGx2AttribUint8x4;
        if (!bytes || (kind == 2) != slotFormat) {
            reason = "vertex format";
            return false;
        }
        size_t buffer = buffers + 0x18 * bufferIndex;
        size_t bufferSize = view.u32(buffer + 4);
        size_t stride = view.u16(buffer + 0x0c);
        size_t data = view.rel(buffer + 0x14);
        if (view.bad() || !data || !stride || offset + bytes > stride || !view.fits(data, 1, bufferSize) || out.count > bufferSize / stride)
            return false;
        for (uint32_t v = 0; v < out.count; ++v) {
            size_t element = data + v * stride + offset;
            if (kind == 2)
                out.matrixSlots.push_back(view.u8(element));
            else
                readVector(view, element, format, (kind ? out.normals.data() : out.positions.data()) + 3 * v);
        }
        havePosition |= kind == 0;
    }
    if (view.bad() || !havePosition)
        return false;
    if (out.skinCount) {
        if (out.matrixSlots.size() != out.count) {
            reason = "skinned vertices without matrix slots";
            return false;
        }
        for (uint8_t slot : out.matrixSlots) {
            if (slot >= skeleton.matrixToBone.size()) {
                reason = "vertex matrix slot out of range";
                return false;
            }
        }
    }
    return true;
}

bool readSkeleton(View& view, size_t at, BfresSkeleton& out, std::string& reason)
{
    reason = "skeleton is broken";
    if (!at || !view.magic(at, "FSKL"))
        return false;
    out.flags = view.u32(at + 4);
    size_t boneCount = view.u16(at + 8);
    size_t smooth = view.u16(at + 0x0a);
    size_t rigid = view.u16(at + 0x0c);
    size_t bones = view.rel(at + 0x14);
    size_t slots = view.rel(at + 0x18);
    if (view.bad() || !boneCount || boneCount > kMaxBfresBones || !bones || !view.fits(bones, boneCount, 0x40))
        return false;
    if (smooth + rigid > kMaxMatrixSlots || (smooth + rigid && (!slots || !view.fits(slots, smooth + rigid, 2))))
        return false;
    out.bones.clear();
    for (size_t i = 0; i < boneCount; ++i) {
        size_t b = bones + 0x40 * i;
        BfresBone bone;
        bone.name = view.name(view.rel(b));
        uint16_t parent = view.u16(b + 6);
        bone.parent = parent == 0xffff ? -1 : parent;
        bone.flags = view.u32(b + 0x10);
        for (int k = 0; k < 3; ++k) {
            bone.scale[k] = view.f32(b + 0x14 + 4 * k);
            bone.translate[k] = view.f32(b + 0x30 + 4 * k);
        }
        for (int k = 0; k < 4; ++k)
            bone.rotate[k] = view.f32(b + 0x20 + 4 * k);
        if (view.bad() || bone.parent >= static_cast<int>(i))
            return false;
        out.bones.push_back(std::move(bone));
    }
    out.smoothCount = static_cast<int>(smooth);
    out.matrixToBone.clear();
    for (size_t i = 0; i < smooth + rigid; ++i) {
        uint16_t bone = view.u16(slots + 2 * i);
        if (bone >= boneCount)
            return false;
        out.matrixToBone.push_back(bone);
    }
    return !view.bad();
}

bool readShape(View& view, size_t at, const std::vector<GroupEntry>& materials, BfresModel& model, BfresShape& out, std::string& reason)
{
    reason = "shape is broken";
    if (!view.magic(at, "FSHP"))
        return false;
    out.name = view.name(view.rel(at + 4));
    size_t material = view.u16(at + 0x0e);
    out.bone = view.u16(at + 0x10);
    out.vertexBuffer = view.u16(at + 0x12);
    out.skinCount = view.u8(at + 0x16);
    size_t meshCount = view.u8(at + 0x17);
    size_t mesh = view.rel(at + 0x24);
    if (view.bad() || !meshCount || !mesh || !view.fits(mesh, 1, 0x1c))
        return false;
    if (out.bone >= static_cast<int>(model.skeleton.bones.size()) || out.vertexBuffer >= static_cast<int>(model.buffers.size()))
        return false;
    const BfresVertices& vertices = model.buffers[out.vertexBuffer];
    if (out.skinCount > 1) {
        reason = "smooth skinning";
        return false;
    }
    if (out.skinCount && vertices.matrixSlots.size() != vertices.count)
        return false;
    out.material = material < materials.size() ? materials[material].name : std::string();

    // The first mesh, the most detailed one.
    uint32_t primitive = view.u32(mesh);
    uint32_t format = view.u32(mesh + 4);
    size_t count = view.u32(mesh + 8);
    size_t buffer = view.rel(mesh + 0x14);
    uint32_t first = view.u32(mesh + 0x18);
    if (view.bad() || !buffer || !view.fits(buffer, 1, 0x18))
        return false;
    size_t bufferSize = view.u32(buffer + 4);
    size_t data = view.rel(buffer + 0x14);
    // GX2 index types: 0 and 1 little endian 16 and 32 bit, 4 and 9 big endian.
    size_t bytes = (format == 0 || format == 4) ? 2 : (format == 1 || format == 9) ? 4 : 0;
    bool little = format < 2;
    if (primitive != kGx2PrimitiveTriangles || !bytes) {
        reason = "mesh isn't a triangle list";
        return false;
    }
    if (view.bad() || !data || count % 3 || count > kMaxBfresIndices || count > bufferSize / bytes || !view.fits(data, count, bytes))
        return false;
    out.indices.resize(count);
    for (size_t i = 0; i < count; ++i) {
        uint32_t index = bytes == 2 ? view.u16(data + 2 * i) : view.u32(data + 4 * i);
        if (little)
            index = bytes == 2 ? static_cast<uint16_t>((index >> 8) | (index << 8)) : __builtin_bswap32(index);
        if (static_cast<uint64_t>(index) + first >= vertices.count) {
            reason = "index past the vertices";
            return false;
        }
        out.indices[i] = index + first;
    }
    return !view.bad();
}

bool readCurve(View& view, size_t at, BfresCurve& out, std::string& reason)
{
    reason = "animation curve is broken";
    uint16_t flags = view.u16(at);
    size_t keyCount = view.u16(at + 2);
    uint32_t target = view.u32(at + 4);
    out.startFrame = view.f32(at + 8);
    out.endFrame = view.f32(at + 0x0c);
    float scale = view.f32(at + 0x10);
    float offset = view.f32(at + 0x14);
    out.delta = view.f32(at + 0x18);
    size_t frames = view.rel(at + 0x1c);
    size_t keys = view.rel(at + 0x20);
    if (view.bad() || !keyCount || !frames || !keys || out.startFrame > out.endFrame)
        return false;
    switch (target) {
    case kTargetScaleX:
    case kTargetScaleY:
    case kTargetScaleZ:
    case kTargetTranslateX:
    case kTargetTranslateY:
    case kTargetTranslateZ:
    case kTargetRotateX:
    case kTargetRotateY:
    case kTargetRotateZ:
    case kTargetRotateW:
        out.target = static_cast<uint8_t>(target);
        break;
    default:
        return false;
    }
    int frameType = flags & 3;
    int keyType = (flags >> 2) & 3;
    int curveType = (flags >> 4) & 7;
    if (curveType > 1) {
        reason = "animation curve type";
        return false;
    }
    if (frameType == 3 || keyType == 3)
        return false;
    out.cubic = curveType == 0;
    out.preWrap = static_cast<BfresWrap>((flags >> 8) & 3);
    out.postWrap = static_cast<BfresWrap>((flags >> 12) & 3);
    static const size_t kSizes[3] = { 4, 2, 1 };
    size_t perKey = out.cubic ? 4 : 2;
    if (!view.fits(frames, keyCount, kSizes[frameType]) || !view.fits(keys, keyCount * perKey, kSizes[keyType]))
        return false;
    out.frames.resize(keyCount);
    for (size_t i = 0; i < keyCount; ++i) {
        size_t f = frames + i * kSizes[frameType];
        float frame = frameType == 0 ? view.f32(f) : frameType == 1 ? static_cast<int16_t>(view.u16(f)) / 32.0f : static_cast<float>(view.u8(f));
        if (i && frame < out.frames[i - 1])
            return false;
        out.frames[i] = frame;
    }
    out.coefficients.resize(keyCount * perKey);
    for (size_t i = 0; i < keyCount * perKey; ++i) {
        size_t k = keys + i * kSizes[keyType];
        float raw = keyType == 0 ? view.f32(k) : keyType == 1 ? static_cast<int16_t>(view.u16(k)) : static_cast<int8_t>(view.u8(k));
        out.coefficients[i] = raw * scale + (i % perKey ? 0.0f : offset);
        if (!std::isfinite(out.coefficients[i]))
            return false;
    }
    return !view.bad();
}

} // namespace

bool readBfresModel(const uint8_t* data, size_t size, const char* name, BfresModel& out, std::string& reason)
{
    out = BfresModel();
    View view(data, size);
    std::vector<GroupEntry> models;
    if (!openFile(view, 0, models, reason))
        return false;
    const GroupEntry* entry = findEntry(models, name);
    if (!entry) {
        reason = std::string("no model ") + name;
        return false;
    }
    size_t at = entry->data;
    reason = "model is broken";
    if (!view.magic(at, "FMDL"))
        return false;
    out.name = name;
    size_t skeleton = view.rel(at + 0x0c);
    size_t buffers = view.rel(at + 0x10);
    size_t shapes = view.rel(at + 0x14);
    size_t materials = view.rel(at + 0x18);
    size_t bufferCount = view.u16(at + 0x20);
    if (view.bad() || !buffers || !shapes || !bufferCount || !view.fits(buffers, bufferCount, 0x20))
        return false;
    if (!readSkeleton(view, skeleton, out.skeleton, reason))
        return false;
    for (size_t i = 0; i < bufferCount; ++i) {
        BfresVertices vertices;
        if (!readVertices(view, buffers + 0x20 * i, out.skeleton, vertices, reason))
            return false;
        out.vertexCount += vertices.count;
        if (out.vertexCount > kMaxBfresVertices) {
            reason = "too many vertices";
            return false;
        }
        out.buffers.push_back(std::move(vertices));
    }
    std::vector<GroupEntry> materialEntries;
    std::vector<GroupEntry> shapeEntries;
    if (!readGroup(view, materials, materialEntries) || !readGroup(view, shapes, shapeEntries) || shapeEntries.empty() || shapeEntries.size() > kMaxBfresShapes) {
        reason = "model is broken";
        return false;
    }
    for (const GroupEntry& e : shapeEntries) {
        BfresShape shape;
        if (!readShape(view, e.data, materialEntries, out, shape, reason))
            return false;
        out.shapes.push_back(std::move(shape));
    }
    reason.clear();
    return true;
}

bool readBfresSkeletalAnim(const uint8_t* data, size_t size, const char* name, BfresSkeletalAnim& out, std::string& reason)
{
    out = BfresSkeletalAnim();
    View view(data, size);
    std::vector<GroupEntry> anims;
    if (!openFile(view, 2, anims, reason))
        return false;
    const GroupEntry* entry = findEntry(anims, name);
    if (!entry) {
        reason = std::string("no animation ") + name;
        return false;
    }
    size_t at = entry->data;
    reason = "animation is broken";
    if (!view.magic(at, "FSKA"))
        return false;
    out.name = name;
    out.flags = view.u32(at + 0x0c);
    int32_t frameCount = static_cast<int32_t>(view.u32(at + 0x10));
    size_t boneCount = view.u16(at + 0x14);
    size_t bones = view.rel(at + 0x20);
    if (view.bad() || frameCount < 1 || frameCount > kMaxBfresFrames || boneCount > kMaxBfresBones || (boneCount && (!bones || !view.fits(bones, boneCount, 0x18))))
        return false;
    if (out.flags & 1) {
        reason = "baked animation";
        return false;
    }
    out.frameCount = frameCount;
    out.loop = out.flags & 4;
    size_t curves = 0;
    for (size_t i = 0; i < boneCount; ++i) {
        size_t b = bones + 0x18 * i;
        BfresBoneAnim bone;
        bone.flags = view.u32(b);
        bone.name = view.name(view.rel(b + 4));
        size_t curveCount = view.u8(b + 0x0a);
        size_t curveArray = view.rel(b + 0x10);
        size_t base = view.rel(b + 0x14);
        bone.hasScale = bone.flags & (1u << 3);
        bone.hasRotate = bone.flags & (1u << 4);
        bone.hasTranslate = bone.flags & (1u << 5);
        size_t floats = (bone.hasScale ? 3 : 0) + (bone.hasRotate ? 4 : 0) + (bone.hasTranslate ? 3 : 0);
        curves += curveCount;
        if (view.bad() || curves > kMaxBfresCurves || (floats && (!base || !view.fits(base, floats, 4))) || (curveCount && (!curveArray || !view.fits(curveArray, curveCount, 0x24))))
            return false;
        size_t f = base;
        if (bone.hasScale) {
            for (int k = 0; k < 3; ++k, f += 4)
                bone.scale[k] = view.f32(f);
        }
        if (bone.hasRotate) {
            for (int k = 0; k < 4; ++k, f += 4)
                bone.rotate[k] = view.f32(f);
        }
        if (bone.hasTranslate) {
            for (int k = 0; k < 3; ++k, f += 4)
                bone.translate[k] = view.f32(f);
        }
        for (size_t c = 0; c < curveCount; ++c) {
            BfresCurve curve;
            if (!readCurve(view, curveArray + 0x24 * c, curve, reason))
                return false;
            bone.curves.push_back(std::move(curve));
        }
        if (view.bad())
            return false;
        out.bones.push_back(std::move(bone));
    }
    reason.clear();
    return true;
}

} // namespace BiscottiWeb
