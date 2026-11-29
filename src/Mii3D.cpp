// Mii3D.h through coreinit's file system with libmocha's unlock for the browser's title folder, and
// GX2.

#include "Mii3D.h"

#include "Browser.h"
#include "shaders/mii3d.h"

#include <algorithm>
#include <coreinit/cache.h>
#include <coreinit/filesystem.h>
#include <coreinit/memdefaultheap.h>
#include <coreinit/time.h>
#include <cstdio>
#include <cstring>
#include <gx2/clear.h>
#include <gx2/context.h>
#include <gx2/draw.h>
#include <gx2/mem.h>
#include <gx2/registers.h>
#include <gx2/shaders.h>
#include <gx2/state.h>
#include <gx2/utils.h>
#include <malloc.h>
#include <mocha/mocha.h>

namespace BiscottiWeb {

namespace {

// The browser's content folder for each region, the US one first. The files are the same in each.
const char* const kContentFolders[] = {
    "/vol/storage_mlc01/sys/title/00050030/1001210a/content",
    "/vol/storage_mlc01/sys/title/00050030/1001220a/content",
    "/vol/storage_mlc01/sys/title/00050030/1001200a/content",
};
// FSReadFile wants a buffer aligned to 64 bytes, so reads go through one and get copied out.
constexpr uint32_t kReadChunk = 64 * 1024;
// The outline's width in model units, about a pixel on the GamePad at the default fit.
constexpr float kOutlineWidth = 0.12f;
// What the picture is cleared to: nothing, since the layer blends premultiplied and any color here
// would tint the whole square.
constexpr float kClear[4] = { 0, 0, 0, 0 };
// Stats lines after the first 120 frames drawn, then every 1800 (half a minute at 60).
constexpr unsigned kStatsEvery = 1800;

double nowMilliseconds()
{
    return OSTicksToMicroseconds(OSGetSystemTime()) / 1000.0;
}

void* gpuAllocate(uint32_t size, uint32_t alignment)
{
    return MEMAllocFromDefaultHeapEx(size, std::max<uint32_t>(alignment, 64));
}

void gpuFree(void*& block)
{
    if (block)
        MEMFreeToDefaultHeap(block);
    block = nullptr;
}

// The browser's files through one FS client of the loader's own, unlocked by libmocha so it can
// read a system title's folder.
struct SystemFiles {
    FSClient client { };
    FSCmdBlock block { };
    bool added { false };
    bool mocha { false };
    int unlock { -1 };
    uint8_t* bounce { nullptr };

    bool start()
    {
        FSInit();
        if (FSAddClient(&client, FS_ERROR_FLAG_NONE) != FS_STATUS_OK)
            return false;
        added = true;
        FSInitCmdBlock(&block);
        mocha = Mocha_InitLibrary() == MOCHA_RESULT_SUCCESS;
        if (mocha)
            unlock = static_cast<int>(Mocha_UnlockFSClient(&client));
        bounce = static_cast<uint8_t*>(memalign(64, kReadChunk));
        return bounce;
    }

    void stop()
    {
        free(bounce);
        bounce = nullptr;
        if (added)
            FSDelClient(&client, FS_ERROR_FLAG_NONE);
        added = false;
        if (mocha)
            Mocha_DeInitLibrary();
        mocha = false;
    }

    MiiFileCallbacks callbacks()
    {
        MiiFileCallbacks files;
        files.open = [this](const char* path, uint64_t& size) -> void* {
            FSFileHandle handle = 0;
            if (FSOpenFile(&client, &block, path, "r", &handle, FS_ERROR_FLAG_ALL) != FS_STATUS_OK)
                return nullptr;
            FSStat stat;
            memset(&stat, 0, sizeof(stat));
            if (FSGetStatFile(&client, &block, handle, &stat, FS_ERROR_FLAG_ALL) != FS_STATUS_OK) {
                FSCloseFile(&client, &block, handle, FS_ERROR_FLAG_ALL);
                return nullptr;
            }
            size = stat.size;
            return new FSFileHandle(handle);
        };
        files.read = [this](void* file, uint8_t* buffer, size_t bytes) -> long {
            uint32_t want = static_cast<uint32_t>(std::min<size_t>(bytes, kReadChunk));
            FSStatus got = FSReadFile(&client, &block, bounce, 1, want, *static_cast<FSFileHandle*>(file), 0, FS_ERROR_FLAG_ALL);
            if (got < 0)
                return -1;
            memcpy(buffer, bounce, static_cast<size_t>(got));
            return static_cast<long>(got);
        };
        files.close = [this](void* file) {
            auto* handle = static_cast<FSFileHandle*>(file);
            FSCloseFile(&client, &block, *handle, FS_ERROR_FLAG_ALL);
            delete handle;
        };
        return files;
    }
};

// What the parsed files keep, roughly: their vertices, indices, bones and curves.
size_t keptBytes(const MiiBodyFiles& files)
{
    size_t bytes = 0;
    for (const BfresModel* model : { &files.body(), &files.book() }) {
        bytes += model->skeleton.bones.size() * sizeof(BfresBone) + model->skeleton.matrixToBone.size() * 2;
        for (const auto& buffer : model->buffers)
            bytes += (buffer.positions.size() + buffer.normals.size()) * sizeof(float) + buffer.matrixSlots.size();
        for (const auto& shape : model->shapes)
            bytes += shape.indices.size() * sizeof(uint32_t);
    }
    for (const BfresSkeletalAnim* anim : { &files.waitAnim(), &files.readBookMarkAnim(), &files.bookWaitAnim() }) {
        for (const auto& bone : anim->bones) {
            bytes += sizeof(BfresBoneAnim);
            for (const auto& curve : bone.curves)
                bytes += sizeof(BfresCurve) + (curve.frames.size() + curve.coefficients.size()) * sizeof(float);
        }
    }
    return bytes;
}

} // namespace

Mii3D::Mii3D(Present::Screen& screen, const Image& face, MiiBodyFiles::Body body, uint32_t favorite, const MiiFigureFit& fit)
    : m_screen(screen)
    , m_face(face)
    , m_body(body)
    , m_favorite(favorite)
    , m_fit(fit)
{
}

Mii3D::~Mii3D()
{
    if (m_passSet)
        m_screen.setPass(nullptr);
    if (m_loader.joinable())
        m_loader.join();
    // The GPU's memory stays until the app ends, since a frame can still be reading it.
}

void Mii3D::start()
{
    m_loader = std::thread([this] { load(); });
}

void Mii3D::load()
{
    double started = nowMilliseconds();
    SystemFiles system;
    if (!system.start()) {
        system.stop();
        turnOff("mii3d: no file system client, the 2D Mii stays");
        return;
    }
    int region = -1;
    for (int i = 0; i < 3 && region < 0; ++i) {
        if (m_files.load(system.callbacks(), kContentFolders[i], m_body))
            region = i;
        else if (m_files.reason() != "can't open preload.oma")
            break;
    }
    int unlock = system.unlock;
    bool mocha = system.mocha;
    system.stop();
    say(m_files.logLine());
    if (region < 0) {
        char line[160];
        snprintf(line, sizeof(line), "mii3d: libmocha %s, unlock %d, in %.0f ms; off", mocha ? "up" : "not up", unlock, nowMilliseconds() - started);
        turnOff(line);
        return;
    }
    std::string reason;
    if (!m_mesh.build(m_files, reason)) {
        turnOff("mii3d: mesh not usable (" + reason + "), the 2D Mii stays");
        return;
    }
    char line[200];
    snprintf(line, sizeof(line), "mii3d: read %s's folder in %.0f ms, %d matrices, %u indices, about %u KB kept on the CPU", region == 0 ? "the US" : region == 1 ? "the EU" : "the JP",
        nowMilliseconds() - started, m_mesh.matrices(), static_cast<unsigned>(m_mesh.indices().size()),
        static_cast<unsigned>((keptBytes(m_files) + m_mesh.bytes() + m_face.rgba.size()) / 1024));
    say(line);
    m_loaded.store(true);
}

void Mii3D::say(const std::string& line)
{
    std::lock_guard<std::mutex> locker(m_lock);
    m_lines.push_back(line);
}

void Mii3D::turnOff(const std::string& line)
{
    say(line);
    m_off.store(true);
}

Mii3D::State Mii3D::poll()
{
    std::vector<std::string> lines;
    {
        std::lock_guard<std::mutex> locker(m_lock);
        lines.swap(m_lines);
    }
    for (const auto& line : lines)
        logLine("%s", line.c_str());
    if (m_off.load()) {
        if (m_passSet) {
            m_screen.setPass(nullptr);
            m_passSet = false;
        }
        return State::Off;
    }
    if (!m_loaded.load())
        return State::Loading;
    if (!m_passSet) {
        m_screen.setPass(this);
        m_passSet = true;
    }
    return m_textureId.load() ? State::Drawing : State::Loading;
}

void Mii3D::shown(bool on, double now)
{
    std::lock_guard<std::mutex> locker(m_lock);
    m_script.shown(on, now);
}

void Mii3D::bookButton(double now)
{
    std::lock_guard<std::mutex> locker(m_lock);
    m_script.bookButton(now);
}

void Mii3D::bookClosed(double now)
{
    std::lock_guard<std::mutex> locker(m_lock);
    m_script.bookClosed(now);
}

bool Mii3D::setUpGPU(std::string& why)
{
    m_context = static_cast<GX2ContextState*>(gpuAllocate(sizeof(GX2ContextState), GX2_CONTEXT_STATE_ALIGNMENT));
    if (!m_context) {
        why = "no memory for a context state";
        return false;
    }
    GX2SetupContextStateEx(m_context, TRUE);

    auto& target = m_target.surface;
    target.dim = GX2_SURFACE_DIM_TEXTURE_2D;
    target.width = m_view.width;
    target.height = m_view.height;
    target.depth = 1;
    target.mipLevels = 1;
    target.format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8;
    target.aa = GX2_AA_MODE1X;
    target.use = static_cast<GX2SurfaceUse>(GX2_SURFACE_USE_TEXTURE | GX2_SURFACE_USE_COLOR_BUFFER);
    target.tileMode = GX2_TILE_MODE_DEFAULT;
    m_target.viewNumMips = 1;
    m_target.viewNumSlices = 1;
    m_target.compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A);
    GX2CalcSurfaceSizeAndAlignment(&target);
    GX2InitTextureRegs(&m_target);
    target.image = gpuAllocate(target.imageSize, target.alignment);
    if (!target.image) {
        why = "no memory for the picture";
        return false;
    }
    memset(target.image, 0, target.imageSize);
    GX2Invalidate(GX2_INVALIDATE_MODE_CPU, target.image, target.imageSize);
    m_color.surface = target;
    m_color.viewNumSlices = 1;
    GX2InitColorBufferRegs(&m_color);

    auto& depth = m_depth.surface;
    depth.dim = GX2_SURFACE_DIM_TEXTURE_2D;
    depth.width = m_view.width;
    depth.height = m_view.height;
    depth.depth = 1;
    depth.mipLevels = 1;
    depth.format = GX2_SURFACE_FORMAT_FLOAT_R32;
    depth.aa = GX2_AA_MODE1X;
    depth.use = GX2_SURFACE_USE_DEPTH_BUFFER;
    depth.tileMode = GX2_TILE_MODE_DEFAULT;
    m_depth.viewNumSlices = 1;
    m_depth.depthClear = 1.0f;
    GX2CalcSurfaceSizeAndAlignment(&depth);
    GX2InitDepthBufferRegs(&m_depth);
    depth.image = gpuAllocate(depth.imageSize, depth.alignment);
    if (!depth.image) {
        why = "no memory for the depth buffer";
        return false;
    }

    if (m_face.width <= 0 || m_face.height <= 0 || m_face.rgba.size() < static_cast<size_t>(m_face.width) * m_face.height * 4) {
        why = "no face picture";
        return false;
    }
    auto& face = m_faceTexture.surface;
    face.dim = GX2_SURFACE_DIM_TEXTURE_2D;
    face.width = m_face.width;
    face.height = m_face.height;
    face.depth = 1;
    face.mipLevels = 1;
    face.format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8;
    face.aa = GX2_AA_MODE1X;
    face.use = GX2_SURFACE_USE_TEXTURE;
    face.tileMode = GX2_TILE_MODE_LINEAR_ALIGNED;
    m_faceTexture.viewNumMips = 1;
    m_faceTexture.viewNumSlices = 1;
    m_faceTexture.compMap = GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A);
    GX2CalcSurfaceSizeAndAlignment(&face);
    GX2InitTextureRegs(&m_faceTexture);
    face.image = gpuAllocate(face.imageSize, face.alignment);
    if (!face.image) {
        why = "no memory for the face";
        return false;
    }
    memset(face.image, 0, face.imageSize);
    for (int y = 0; y < m_face.height; ++y)
        memcpy(static_cast<uint8_t*>(face.image) + y * face.pitch * 4, m_face.rgba.data() + y * m_face.width * 4, m_face.width * 4);
    GX2Invalidate(GX2_INVALIDATE_MODE_CPU_TEXTURE, face.image, face.imageSize);
    GX2InitSampler(&m_sampler, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_LINEAR);

    if (!WHBGfxLoadGFDShaderGroup(&m_shader, 0, mii3d_gsh)) {
        why = "the shader didn't load";
        return false;
    }
    m_shaderLoaded = true;
    bool attributes = WHBGfxInitShaderAttribute(&m_shader, "in_position", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32)
        && WHBGfxInitShaderAttribute(&m_shader, "in_normal", 0, 12, GX2_ATTRIB_FORMAT_FLOAT_32_32_32)
        && WHBGfxInitShaderAttribute(&m_shader, "in_extra", 0, 24, GX2_ATTRIB_FORMAT_FLOAT_32_32_32_32);
    if (!attributes || !WHBGfxInitFetchShader(&m_shader)) {
        why = "the shader's fetch shader didn't build";
        return false;
    }
    GX2UniformVar* view = GX2GetVertexUniformVar(m_shader.vertexShader, "view");
    GX2UniformVar* paints = GX2GetVertexUniformVar(m_shader.vertexShader, "paints");
    GX2UniformVar* palette = GX2GetVertexUniformVar(m_shader.vertexShader, "palette");
    if (!view || !paints || !palette || palette->count < static_cast<uint32_t>(kMiiFigureMaxMatrices * 3)) {
        why = "the shader is missing a uniform";
        return false;
    }
    m_viewRegister = view->offset;
    m_paintsRegister = paints->offset;
    m_paletteRegister = palette->offset;

    const auto& vertices = m_mesh.vertices();
    const auto& indices = m_mesh.indices();
    uint32_t vertexBytes = static_cast<uint32_t>(vertices.size() * sizeof(MiiFigureVertex));
    uint32_t indexBytes = static_cast<uint32_t>(indices.size() * sizeof(uint16_t));
    m_vertices = static_cast<MiiFigureVertex*>(gpuAllocate(vertexBytes, GX2_VERTEX_BUFFER_ALIGNMENT));
    m_indices = static_cast<uint16_t*>(gpuAllocate(indexBytes, GX2_INDEX_BUFFER_ALIGNMENT));
    if (!m_vertices || !m_indices) {
        why = "no memory for the mesh";
        return false;
    }
    memcpy(m_vertices, vertices.data(), vertexBytes);
    memcpy(m_indices, indices.data(), indexBytes);
    GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, m_vertices, vertexBytes);
    GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, m_indices, indexBytes);

    char line[200];
    snprintf(line, sizeof(line), "mii3d: GPU set up, %dx%d picture shown at %dx%d, about %u KB on the GPU", m_view.width, m_view.height,
        m_view.shownWidth(), m_view.shownHeight(),
        static_cast<unsigned>((target.imageSize + depth.imageSize + face.imageSize + vertexBytes + indexBytes + sizeof(GX2ContextState)) / 1024));
    say(line);
    return true;
}

void Mii3D::freeGPU()
{
    if (m_shaderLoaded)
        WHBGfxFreeShaderGroup(&m_shader);
    m_shaderLoaded = false;
    gpuFree(m_target.surface.image);
    gpuFree(m_depth.surface.image);
    gpuFree(m_faceTexture.surface.image);
    void* block = m_vertices;
    gpuFree(block);
    m_vertices = nullptr;
    block = m_indices;
    gpuFree(block);
    m_indices = nullptr;
    block = m_context;
    gpuFree(block);
    m_context = nullptr;
}

unsigned Mii3D::draw()
{
    if (m_off.load() || !m_loaded.load())
        return 0;
    if (!m_gpuTried) {
        m_gpuTried = true;
        std::string why;
        if (!setUpGPU(why)) {
            freeGPU();
            turnOff("mii3d: GPU not set up (" + why + "), the 2D Mii stays");
            return 0;
        }
        m_gpuReady = true;
        m_textureId.store(m_screen.addTexture(m_target));
        if (!m_textureId.load()) {
            turnOff("mii3d: the screen didn't take the picture, the 2D Mii stays");
            return 0;
        }
    }
    if (!m_gpuReady)
        return 0;
    MiiBodySequence sequence;
    {
        std::lock_guard<std::mutex> locker(m_lock);
        if (!m_script.showing())
            return 0;
        sequence = m_script.sequence();
    }
    OSTime start = OSGetSystemTime();
    m_files.pose(sequence, nowMilliseconds(), m_pose);
    MiiFigureVertex face[4];
    std::string reason;
    if (!m_mesh.frame(m_pose, m_fit, m_view, m_favorite, m_uniforms, face, reason)) {
        turnOff("mii3d: bad frame (" + reason + "), the 2D Mii from now on");
        return 0;
    }
    MiiFigureVertex* faceVertices = m_vertices + m_mesh.faceFirstVertex();
    memcpy(faceVertices, face, sizeof(face));
    Present::invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, faceVertices, sizeof(face));

    GX2SetContextState(m_context);
    GX2ClearBuffersEx(&m_color, &m_depth, kClear[0], kClear[1], kClear[2], kClear[3], 1.0f, 0, GX2_CLEAR_FLAGS_DEPTH);
    // Clearing leaves the GPU's state behind.
    GX2SetContextState(m_context);
    GX2SetColorBuffer(&m_color, GX2_RENDER_TARGET_0);
    GX2SetDepthBuffer(&m_depth);
    GX2SetViewport(0, 0, static_cast<float>(m_view.width), static_cast<float>(m_view.height), 0.0f, 1.0f);
    GX2SetScissor(0, 0, m_view.width, m_view.height);
    GX2SetDepthOnlyControl(TRUE, TRUE, GX2_COMPARE_FUNC_LESS);
    GX2SetColorControl(GX2_LOGIC_OP_COPY, 0x00, FALSE, TRUE);
    GX2SetAlphaTest(FALSE, GX2_COMPARE_FUNC_ALWAYS, 0.0f);
    GX2SetFetchShader(&m_shader.fetchShader);
    GX2SetVertexShader(m_shader.vertexShader);
    GX2SetPixelShader(m_shader.pixelShader);
    GX2SetAttribBuffer(0, static_cast<uint32_t>(m_mesh.vertices().size() * sizeof(MiiFigureVertex)), sizeof(MiiFigureVertex), m_vertices);
    GX2SetPixelTexture(&m_faceTexture, 0);
    GX2SetPixelSampler(&m_sampler, 0);
    GX2SetVertexUniformReg(m_paintsRegister, kMiiFigurePaints * 4, m_uniforms.paints);
    GX2SetVertexUniformReg(m_paletteRegister, m_uniforms.matrices * 12, m_uniforms.palette);
    // The outline: back faces only, pushed out.
    m_uniforms.view[6] = kOutlineWidth;
    m_uniforms.view[7] = 1;
    GX2SetVertexUniformReg(m_viewRegister, 8, m_uniforms.view);
    GX2SetCullOnlyControl(GX2_FRONT_FACE_CCW, TRUE, FALSE);
    GX2DrawIndexedEx(GX2_PRIMITIVE_MODE_TRIANGLES, m_mesh.meshIndexCount(), GX2_INDEX_TYPE_U16, m_indices, 0, 1);
    // The figure and the face, both sides.
    m_uniforms.view[6] = 0;
    m_uniforms.view[7] = 0;
    GX2SetVertexUniformReg(m_viewRegister, 8, m_uniforms.view);
    GX2SetCullOnlyControl(GX2_FRONT_FACE_CCW, FALSE, FALSE);
    GX2DrawIndexedEx(GX2_PRIMITIVE_MODE_TRIANGLES, static_cast<uint32_t>(m_mesh.indices().size()), GX2_INDEX_TYPE_U16, m_indices, 0, 1);
    Present::invalidate(static_cast<GX2InvalidateMode>(GX2_INVALIDATE_MODE_COLOR_BUFFER | GX2_INVALIDATE_MODE_TEXTURE), m_target.surface.image,
        m_target.surface.imageSize);
    constexpr unsigned kDraws = 3;

    uint32_t micros = static_cast<uint32_t>(OSTicksToMicroseconds(OSGetSystemTime() - start));
    ++m_frames;
    m_draws += kDraws;
    m_micros += micros;
    m_mostMicros = std::max(m_mostMicros, micros);
    if (m_frames >= m_statsDue) {
        char line[160];
        snprintf(line, sizeof(line), "mii3d: %u draws, %u us CPU a frame (most %u) over %u frames", m_draws / m_frames,
            static_cast<unsigned>(m_micros / m_frames), m_mostMicros, m_frames);
        say(line);
        m_frames = m_draws = 0;
        m_micros = 0;
        m_mostMicros = 0;
        m_statsDue = kStatsEvery;
    }
    return kDraws;
}

} // namespace BiscottiWeb
