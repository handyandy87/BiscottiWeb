// MiiFigure.h's mesh, frame and script.

#include "MiiFigure.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace BiscottiWeb {

namespace {

constexpr uint32_t kFavoriteColors[12] = {
    0xd21e14, 0xff6e19, 0xffd820, 0x78d220, 0x00782d, 0x0a48b4,
    0x3caade, 0xf55a7d, 0x7328ad, 0x483818, 0xe0e0e0, 0x181814,
};
constexpr uint32_t kPants = 0x505058;
constexpr uint32_t kPages = 0xf4f0e6;
constexpr uint32_t kSpine = 0xd8d2c4;
// How far in front of the head bone the face picture sits, in model units at the bone's scale, so
// the neck and shoulders stay behind it.
constexpr float kFaceForward = 2.0f;
// Model z onto depth: z from -32 to 32 lands between 0 and 1, nearer the camera lower, which fits
// both of GX2's clip depth ranges.
constexpr float kDepthScale = -1.0f / 64;
constexpr float kDepthMiddle = 0.5f;

MiiFigurePaint bodyPaint(const std::string& material)
{
    return material == "mt_body" ? MiiFigurePaint::Favorite : MiiFigurePaint::Pants;
}

MiiFigurePaint bookPaint(const std::string& material)
{
    if (material == "MiiColor")
        return MiiFigurePaint::Favorite;
    if (material == "blinn2")
        return MiiFigurePaint::Spine;
    return MiiFigurePaint::Pages;
}

void setColor(float* out, uint32_t rgb)
{
    out[0] = ((rgb >> 16) & 0xff) / 255.0f;
    out[1] = ((rgb >> 8) & 0xff) / 255.0f;
    out[2] = (rgb & 0xff) / 255.0f;
    out[3] = 1;
}

bool finite(const Mat34& matrix)
{
    for (float value : matrix.m) {
        if (!std::isfinite(value))
            return false;
    }
    return true;
}

} // namespace

uint32_t miiFavoriteColor(int index)
{
    return index >= 0 && index < 12 ? kFavoriteColors[index] : kFavoriteColors[0];
}

MiiBodyBits miiBodyBits(uint8_t low, uint8_t high)
{
    unsigned word = low | high << 8;
    return { (word & 1) != 0, static_cast<int>(word >> 10 & 0xf) };
}

bool parseMiiFigureFit(const char* text, MiiFigureFit& fit)
{
    if (!text)
        return false;
    // Three values, or four with the face's drop.
    float values[4] = { 0, 0, 0, MiiFigureFit().faceDrop };
    const char* at = text;
    int count = 0;
    while (count < 4) {
        char* end = nullptr;
        values[count] = std::strtof(at, &end);
        if (end == at || !std::isfinite(values[count]))
            return false;
        at = end;
        ++count;
        if (*at != ',')
            break;
        ++at;
    }
    if (*at || count < 3 || values[0] <= 0 || values[0] > 100 || values[1] <= 0 || values[1] > 100 || std::fabs(values[2]) > 1000
        || std::fabs(values[3]) > 100)
        return false;
    fit = { values[0], values[1], values[2], values[3] };
    return true;
}

int MiiFigureMesh::entryFor(Source source, int index)
{
    for (size_t i = 0; i < m_sources.size(); ++i) {
        if (m_sources[i].source == source && m_sources[i].index == index)
            return static_cast<int>(i);
    }
    m_sources.push_back({ source, static_cast<uint16_t>(index) });
    return static_cast<int>(m_sources.size()) - 1;
}

bool MiiFigureMesh::build(const MiiBodyFiles& files, std::string& reason)
{
    if (!files.loaded()) {
        *this = MiiFigureMesh();
        reason = "files not loaded";
        return false;
    }
    return build(files.body(), files.book(), files.openBook(), reason);
}

bool MiiFigureMesh::build(const BfresModel& body, const BfresModel& book, std::string& reason)
{
    return build(body, book, BfresModel(), reason);
}

bool MiiFigureMesh::build(const BfresModel& body, const BfresModel& book, const BfresModel& openBook, std::string& reason)
{
    *this = MiiFigureMesh();
    if (buildParts(body, book, openBook, reason))
        return true;
    *this = MiiFigureMesh();
    return false;
}

bool MiiFigureMesh::buildParts(const BfresModel& body, const BfresModel& book, const BfresModel& openBook, std::string& reason)
{
    for (int part = 0; part < 3; ++part) {
        const BfresModel& model = part == 2 ? openBook : part ? book : body;
        const Source bookBone = part == 2 ? Source::OpenBookBone : Source::BookBone;
        for (const BfresShape& shape : model.shapes) {
            if (shape.vertexBuffer < 0 || static_cast<size_t>(shape.vertexBuffer) >= model.buffers.size()) {
                reason = "a shape without its vertices";
                return false;
            }
            const BfresVertices& buffer = model.buffers[shape.vertexBuffer];
            if (part && shape.skinCount) {
                reason = "a skinned book";
                return false;
            }
            if (buffer.positions.size() < buffer.count * 3u || buffer.normals.size() < buffer.count * 3u
                || (shape.skinCount && buffer.matrixSlots.size() < buffer.count)) {
                reason = "a vertex buffer short of its count";
                return false;
            }
            if (m_vertices.size() + buffer.count + 4 > 65536) {
                reason = "more vertices than 16-bit indices reach";
                return false;
            }
            uint32_t base = static_cast<uint32_t>(m_vertices.size());
            MiiFigurePaint paint = part ? bookPaint(shape.material) : bodyPaint(shape.material);
            int fixed = -1;
            if (!shape.skinCount) {
                size_t bones = model.skeleton.bones.size();
                if (shape.bone < 0 || static_cast<size_t>(shape.bone) >= bones) {
                    reason = "a shape on a bone the skeleton doesn't have";
                    return false;
                }
                fixed = entryFor(part ? bookBone : Source::BodyBone, shape.bone);
            }
            for (uint32_t v = 0; v < buffer.count; ++v) {
                MiiFigureVertex vertex;
                for (int k = 0; k < 3; ++k) {
                    vertex.position[k] = buffer.positions[v * 3 + k];
                    vertex.normal[k] = buffer.normals[v * 3 + k];
                }
                int entry = fixed;
                if (entry < 0) {
                    uint8_t slot = buffer.matrixSlots[v];
                    if (slot >= model.skeleton.matrixToBone.size()) {
                        reason = "a vertex on a matrix slot the skeleton doesn't have";
                        return false;
                    }
                    entry = entryFor(Source::BodySlot, slot);
                }
                vertex.extra[0] = static_cast<float>(entry);
                vertex.extra[1] = static_cast<float>(paint);
                vertex.extra[2] = 0;
                vertex.extra[3] = 0;
                m_vertices.push_back(vertex);
            }
            for (uint32_t index : shape.indices) {
                if (index >= buffer.count) {
                    reason = "an index past its vertices";
                    return false;
                }
                m_indices.push_back(static_cast<uint16_t>(base + index));
            }
            if (static_cast<int>(m_sources.size()) >= kMiiFigureMaxMatrices) {
                reason = "more than 64 matrices";
                return false;
            }
        }
    }
    m_meshIndices = static_cast<uint32_t>(m_indices.size());
    m_identity = entryFor(Source::Identity, 0);
    m_faceFirst = static_cast<uint32_t>(m_vertices.size());
    static const float corners[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
    for (const auto& corner : corners) {
        MiiFigureVertex vertex { { 0, 0, 0 }, { 0, 0, 1 }, { static_cast<float>(m_identity), static_cast<float>(MiiFigurePaint::Face), corner[0], corner[1] } };
        m_vertices.push_back(vertex);
    }
    for (uint32_t index : { 0u, 3u, 2u, 0u, 2u, 1u })
        m_indices.push_back(static_cast<uint16_t>(m_faceFirst + index));
    if (!m_meshIndices || m_meshIndices % 3) {
        reason = "no whole triangles";
        return false;
    }
    return true;
}

size_t MiiFigureMesh::bytes() const
{
    return m_vertices.size() * sizeof(MiiFigureVertex) + m_indices.size() * sizeof(uint16_t) + m_sources.size() * sizeof(Entry);
}

bool MiiFigureMesh::frame(const MiiBodyFiles::Pose& pose, const MiiFigureFit& fit, const MiiFigureView& view, uint32_t favorite,
    MiiFigureUniforms& out, MiiFigureVertex face[4], std::string& reason) const
{
    if (m_sources.empty() || m_identity < 0) {
        reason = "no mesh";
        return false;
    }
    if (m_sources.size() > static_cast<size_t>(kMiiFigureMaxMatrices)) {
        reason = "more than 64 matrices";
        return false;
    }
    for (size_t i = 0; i < m_sources.size(); ++i) {
        const Entry& entry = m_sources[i];
        Mat34 matrix;
        const std::vector<Mat34>* from = nullptr;
        bool folded = false;
        switch (entry.source) {
        case Source::BodySlot:
            from = &pose.bodyPalette;
            break;
        case Source::BodyBone:
            from = &pose.bodyBones;
            break;
        case Source::BookBone:
            from = &pose.bookBones;
            folded = pose.openBook;
            break;
        case Source::OpenBookBone:
            from = &pose.openBookBones;
            folded = !pose.openBook;
            break;
        case Source::Identity:
            break;
        }
        // The book that isn't in the hands folds to a point, which draws nothing.
        if (folded) {
            from = nullptr;
            std::fill(matrix.m, matrix.m + 12, 0.0f);
        }
        if (from) {
            if (entry.index >= from->size()) {
                reason = "a pose short of a matrix";
                return false;
            }
            matrix = (*from)[entry.index];
        }
        if (!finite(matrix)) {
            reason = "a matrix that isn't finite";
            return false;
        }
        for (int k = 0; k < 12; ++k)
            out.palette[i * 12 + k] = matrix.m[k];
    }
    out.matrices = static_cast<int>(m_sources.size());

    // The face: a square standing on the head bone, turned only in the screen's plane, its bottom
    // edge at the bone and as big as the bone is scaled.
    const Mat34& head = pose.head;
    if (!finite(head)) {
        reason = "a head matrix that isn't finite";
        return false;
    }
    float upX = head.m[1];
    float upY = head.m[5];
    float upZ = head.m[9];
    float size = std::sqrt(upX * upX + upY * upY + upZ * upZ);
    float flat = std::sqrt(upX * upX + upY * upY);
    if (!std::isfinite(size) || size < 1e-3f || size > 100) {
        reason = "a head bone scaled to nothing";
        return false;
    }
    float ux = flat > 1e-3f ? upX / flat : 0;
    float uy = flat > 1e-3f ? upY / flat : 1;
    float rx = uy;
    float ry = -ux;
    float side = fit.faceSide * size;
    float drop = fit.faceDrop * size;
    float baseX = head.m[3] - ux * drop;
    float baseY = head.m[7] - uy * drop;
    float z = head.m[11] + kFaceForward * size;
    // Top left, top right, bottom right, bottom left, as the mesh's face vertices are.
    const float across[4] = { -0.5f, 0.5f, 0.5f, -0.5f };
    const float up[4] = { 1, 1, 0, 0 };
    for (int corner = 0; corner < 4; ++corner) {
        MiiFigureVertex& vertex = face[corner];
        vertex = m_vertices[m_faceFirst + corner];
        vertex.position[0] = baseX + (rx * across[corner] + ux * up[corner]) * side;
        vertex.position[1] = baseY + (ry * across[corner] + uy * up[corner]) * side;
        vertex.position[2] = z;
    }

    float shownWidth = static_cast<float>(view.shownWidth());
    float shownHeight = static_cast<float>(view.shownHeight());
    out.view[0] = 2 * fit.scale / shownWidth;
    out.view[1] = 2 * view.anchorX / shownWidth - 1;
    out.view[2] = 2 * fit.scale / shownHeight;
    out.view[3] = 1 - 2 * (view.anchorY + fit.anchorY * fit.scale) / shownHeight;
    out.view[4] = kDepthScale;
    out.view[5] = kDepthMiddle;
    out.view[6] = 0;
    out.view[7] = 0;
    setColor(out.paints + 4 * static_cast<int>(MiiFigurePaint::Favorite), favorite);
    setColor(out.paints + 4 * static_cast<int>(MiiFigurePaint::Pants), kPants);
    setColor(out.paints + 4 * static_cast<int>(MiiFigurePaint::Pages), kPages);
    setColor(out.paints + 4 * static_cast<int>(MiiFigurePaint::Spine), kSpine);
    setColor(out.paints + 4 * static_cast<int>(MiiFigurePaint::Face), 0xffffff);
    return true;
}

void MiiFigureScript::shown(bool on, double now)
{
    if (on && !m_shown && !m_reading)
        m_sequence.wait(now);
    m_shown = on;
}

void MiiFigureScript::bookButton(double now)
{
    m_reading = true;
    m_sequence.readBookMark(now);
}

void MiiFigureScript::bookClosed(double now)
{
    if (!m_reading)
        return;
    m_reading = false;
    m_sequence.wait(now);
}

} // namespace BiscottiWeb
