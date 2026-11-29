// Reads the parts of a Wii U BFRES (version 3.4 and up, big endian) that a skinned figure needs: a
// model's skeleton, vertex and index buffers and shapes, and skeletal (FSKA) animations with their
// curves. Plain C++ with explicit byte reads, so the same code runs on the console and the Mac.
//
// Every offset and count from the file is checked against the file before it's used, and a file
// that fails a check gives a reason instead of a model.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace BiscottiWeb {

// Limits on what a file may ask for, well above anything the browser's figures use.
constexpr size_t kMaxBfresBones = 256;
constexpr size_t kMaxBfresVertices = 65536;
constexpr size_t kMaxBfresIndices = 1u << 20;
constexpr size_t kMaxBfresShapes = 256;
constexpr size_t kMaxBfresCurves = 4096;
constexpr int kMaxBfresFrames = 100000;

// Skeleton and FSKA flags.
constexpr uint32_t kBfresRotationEuler = 1u << 12;
constexpr uint32_t kBfresScalingMask = 3u << 8;
constexpr uint32_t kBfresScalingMaya = 2u << 8;
// Bone flag: the parent's scale doesn't reach this bone, with Maya scaling.
constexpr uint32_t kBfresSegmentScaleCompensate = 1u << 23;

struct BfresBone {
    std::string name;
    // -1 for a root. Always lower than the bone's own index.
    int parent { -1 };
    uint32_t flags { 0 };
    float scale[3] { 1, 1, 1 };
    // Euler x, y, z radians and 1, or a quaternion x, y, z, w, by the skeleton's rotation mode.
    float rotate[4] { 0, 0, 0, 1 };
    float translate[3] { 0, 0, 0 };
};

struct BfresSkeleton {
    uint32_t flags { 0 };
    std::vector<BfresBone> bones;
    // The bone each skinning matrix slot follows: the smooth slots, then the rigid ones.
    std::vector<uint16_t> matrixToBone;
    int smoothCount { 0 };
};

// One vertex buffer, decoded: 3 floats a position, 3 a normal, and the matrix slot of each vertex
// when it's skinned.
struct BfresVertices {
    uint32_t count { 0 };
    uint8_t skinCount { 0 };
    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<uint8_t> matrixSlots;
};

struct BfresShape {
    std::string name;
    std::string material;
    // The bone an unskinned shape follows.
    int bone { 0 };
    int vertexBuffer { 0 };
    // 0: every vertex in bone's space. 1: each vertex in the space of its matrix slot's bone.
    uint8_t skinCount { 0 };
    // Triangle list, already offset by the mesh's first vertex.
    std::vector<uint32_t> indices;
};

struct BfresModel {
    std::string name;
    BfresSkeleton skeleton;
    std::vector<BfresVertices> buffers;
    std::vector<BfresShape> shapes;
    uint32_t vertexCount { 0 };
};

// Where a curve writes, as a byte offset into the runtime's bone result.
enum BfresTarget : uint8_t {
    kTargetScaleX = 0x04,
    kTargetScaleY = 0x08,
    kTargetScaleZ = 0x0c,
    kTargetTranslateX = 0x10,
    kTargetTranslateY = 0x14,
    kTargetTranslateZ = 0x18,
    kTargetRotateX = 0x20,
    kTargetRotateY = 0x24,
    kTargetRotateZ = 0x28,
    kTargetRotateW = 0x2c,
};

enum class BfresWrap : uint8_t { Clamp, Repeat, Mirror, RelativeRepeat };

struct BfresCurve {
    uint8_t target { 0 };
    // Cubic: 4 coefficients a key, c0 + c1 t + c2 t^2 + c3 t^3 over the key's span. Linear: 2.
    bool cubic { true };
    BfresWrap preWrap { BfresWrap::Clamp };
    BfresWrap postWrap { BfresWrap::Clamp };
    float startFrame { 0 };
    float endFrame { 0 };
    // What one RelativeRepeat cycle adds.
    float delta { 0 };
    std::vector<float> frames;
    // Already scaled, with the offset on each key's first coefficient.
    std::vector<float> coefficients;
};

struct BfresBoneAnim {
    std::string name;
    uint32_t flags { 0 };
    bool hasScale { false };
    bool hasRotate { false };
    bool hasTranslate { false };
    float scale[3] { 1, 1, 1 };
    float rotate[4] { 0, 0, 0, 1 };
    float translate[3] { 0, 0, 0 };
    std::vector<BfresCurve> curves;
};

struct BfresSkeletalAnim {
    std::string name;
    int frameCount { 0 };
    bool loop { false };
    uint32_t flags { 0 };
    std::vector<BfresBoneAnim> bones;
};

// The model called name in the BFRES at data. False with a reason when it isn't there or doesn't
// check out.
bool readBfresModel(const uint8_t* data, size_t size, const char* name, BfresModel&, std::string& reason);

// The skeletal animation called name in the BFRES at data.
bool readBfresSkeletalAnim(const uint8_t* data, size_t size, const char* name, BfresSkeletalAnim&, std::string& reason);

} // namespace BiscottiWeb
