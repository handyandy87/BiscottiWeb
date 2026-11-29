// MiiSkeleton.h's posing. Euler rotations apply x first, then y, then z.

#include "MiiSkeleton.h"

#include <algorithm>
#include <cmath>

namespace BiscottiWeb {

namespace {

// Rotation rows from Euler x, y, z radians.
void eulerRows(const float* r, float* out)
{
    float cx = std::cos(r[0]), sx = std::sin(r[0]);
    float cy = std::cos(r[1]), sy = std::sin(r[1]);
    float cz = std::cos(r[2]), sz = std::sin(r[2]);
    float rows[9] = {
        cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx,
        sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx,
        -sy, cy * sx, cy * cx,
    };
    std::copy(rows, rows + 9, out);
}

// Rotation rows from a quaternion x, y, z, w, normalized first. A zero one is no rotation.
void quaternionRows(const float* q, float* out)
{
    float length = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    float x = 0, y = 0, z = 0, w = 1;
    if (length > 0) {
        x = q[0] / length;
        y = q[1] / length;
        z = q[2] / length;
        w = q[3] / length;
    }
    float rows[9] = {
        1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w),
        2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
        2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y),
    };
    std::copy(rows, rows + 9, out);
}

struct Local {
    float scale[3];
    float rotate[4];
    float translate[3];
    bool euler;
};

Local localOf(const BfresSkeleton& skeleton, const BoundAnim* bound, size_t index, float frame)
{
    const BfresBone& bone = skeleton.bones[index];
    Local local;
    std::copy(bone.scale, bone.scale + 3, local.scale);
    std::copy(bone.rotate, bone.rotate + 4, local.rotate);
    std::copy(bone.translate, bone.translate + 3, local.translate);
    local.euler = skeleton.flags & kBfresRotationEuler;
    int which = bound && index < bound->boneAnims.size() ? bound->boneAnims[index] : -1;
    if (which < 0)
        return local;
    const BfresBoneAnim& anim = bound->anim->bones[which];
    bool animRotates = anim.hasRotate;
    if (anim.hasScale)
        std::copy(anim.scale, anim.scale + 3, local.scale);
    if (anim.hasRotate)
        std::copy(anim.rotate, anim.rotate + 4, local.rotate);
    if (anim.hasTranslate)
        std::copy(anim.translate, anim.translate + 3, local.translate);
    for (const BfresCurve& curve : anim.curves) {
        float value = evaluateCurve(curve, frame);
        if (curve.target >= kTargetRotateX) {
            local.rotate[(curve.target - kTargetRotateX) / 4] = value;
            animRotates = true;
        } else if (curve.target >= kTargetTranslateX) {
            local.translate[(curve.target - kTargetTranslateX) / 4] = value;
        } else {
            local.scale[(curve.target - kTargetScaleX) / 4] = value;
        }
    }
    if (animRotates)
        local.euler = bound->anim->flags & kBfresRotationEuler;
    return local;
}

} // namespace

Mat34 multiply(const Mat34& a, const Mat34& b)
{
    Mat34 out;
    for (int r = 0; r < 3; ++r) {
        const float* row = a.m + 4 * r;
        for (int c = 0; c < 4; ++c)
            out.m[4 * r + c] = row[0] * b.m[c] + row[1] * b.m[4 + c] + row[2] * b.m[8 + c] + (c == 3 ? row[3] : 0);
    }
    return out;
}

BoundAnim bindAnim(const BfresSkeleton& skeleton, const BfresSkeletalAnim& anim)
{
    BoundAnim bound;
    bound.anim = &anim;
    bound.boneAnims.assign(skeleton.bones.size(), -1);
    for (size_t i = 0; i < skeleton.bones.size(); ++i) {
        for (size_t a = 0; a < anim.bones.size(); ++a) {
            if (anim.bones[a].name == skeleton.bones[i].name) {
                bound.boneAnims[i] = static_cast<int>(a);
                break;
            }
        }
    }
    return bound;
}

float evaluateCurve(const BfresCurve& curve, float frame)
{
    double at = std::isfinite(frame) ? frame : curve.startFrame;
    double low = curve.startFrame;
    double span = static_cast<double>(curve.endFrame) - low;
    double added = 0;
    if (span > 0 && (at < low || at > curve.endFrame)) {
        BfresWrap wrap = at < low ? curve.preWrap : curve.postWrap;
        if (wrap != BfresWrap::Clamp) {
            double cycles = std::floor((at - low) / span);
            double inside = at - low - cycles * span;
            if (wrap == BfresWrap::Mirror && std::fmod(cycles, 2.0) != 0)
                inside = span - inside;
            if (wrap == BfresWrap::RelativeRepeat)
                added = cycles * curve.delta;
            at = low + inside;
        }
    }
    at = std::clamp(at, low, static_cast<double>(curve.endFrame));

    size_t perKey = curve.cubic ? 4 : 2;
    size_t keys = curve.frames.size();
    if (!keys || curve.coefficients.size() < keys * perKey)
        return 0;
    if (at <= curve.frames[0])
        return static_cast<float>(curve.coefficients[0] + added);
    if (at >= curve.frames[keys - 1])
        return static_cast<float>(curve.coefficients[(keys - 1) * perKey] + added);
    size_t i = static_cast<size_t>(std::upper_bound(curve.frames.begin(), curve.frames.end(), at) - curve.frames.begin()) - 1;
    double length = static_cast<double>(curve.frames[i + 1]) - curve.frames[i];
    double t = length > 0 ? (at - curve.frames[i]) / length : 0;
    const float* c = curve.coefficients.data() + i * perKey;
    double value = curve.cubic ? c[0] + t * (c[1] + t * (c[2] + t * c[3])) : c[0] + t * c[1];
    return static_cast<float>(value + added);
}

float animFrame(const BfresSkeletalAnim& anim, double elapsedFrames)
{
    if (!std::isfinite(elapsedFrames) || elapsedFrames < 0)
        elapsedFrames = 0;
    if (anim.loop)
        return static_cast<float>(std::fmod(elapsedFrames, static_cast<double>(anim.frameCount)));
    return static_cast<float>(std::min(elapsedFrames, static_cast<double>(anim.frameCount)));
}

void poseSkeleton(const BfresSkeleton& skeleton, const BoundAnim* bound, float frame, std::vector<Mat34>& world)
{
    size_t count = skeleton.bones.size();
    world.assign(count, Mat34());
    std::vector<Local> locals(count);
    bool maya = (skeleton.flags & kBfresScalingMask) == kBfresScalingMaya;
    for (size_t i = 0; i < count; ++i) {
        const Local& local = locals[i] = localOf(skeleton, bound, i, frame);
        float rows[9];
        if (local.euler)
            eulerRows(local.rotate, rows);
        else
            quaternionRows(local.rotate, rows);
        int parent = skeleton.bones[i].parent;
        // Maya's segment scale compensation undoes the parent's own scale before this bone's rotation.
        float undo[3] = { 1, 1, 1 };
        if (maya && parent >= 0 && (skeleton.bones[i].flags & kBfresSegmentScaleCompensate)) {
            for (int k = 0; k < 3; ++k)
                undo[k] = locals[parent].scale[k] ? 1 / locals[parent].scale[k] : 1;
        }
        Mat34 m;
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c)
                m.m[4 * r + c] = undo[r] * rows[3 * r + c] * local.scale[c];
            m.m[4 * r + 3] = local.translate[r];
        }
        world[i] = parent >= 0 ? multiply(world[parent], m) : m;
    }
}

void matrixPalette(const BfresSkeleton& skeleton, const std::vector<Mat34>& world, std::vector<Mat34>& palette)
{
    palette.resize(skeleton.matrixToBone.size());
    for (size_t i = 0; i < palette.size(); ++i)
        palette[i] = skeleton.matrixToBone[i] < world.size() ? world[skeleton.matrixToBone[i]] : Mat34();
}

void MiiBodySequence::wait(double now)
{
    m_clip = Clip::Wait;
    m_startedAt = now;
}

void MiiBodySequence::readBookMark(double now)
{
    m_clip = Clip::ReadBookMark;
    m_startedAt = now;
}

double MiiBodySequence::elapsedFrames(double now) const
{
    return std::max(0.0, (now - m_startedAt) * 60 / 1000);
}

} // namespace BiscottiWeb
