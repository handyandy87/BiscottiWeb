// Plays a BFRES skeleton: an FSKA animation evaluated at a frame into each bone's model space
// matrix, and the toolbar Mii's order of animations. Plain C++, so the Mac tests run it.

#pragma once

#include "Bfres.h"

#include <vector>

namespace BiscottiWeb {

// A 3x4 affine matrix, row major: m[0..3] is the x row, m[4..7] y, m[8..11] z, and m[3], m[7],
// m[11] the translation. A point p maps to (m[0] p.x + m[1] p.y + m[2] p.z + m[3], ...), the same
// rows a GX2 shader takes as three vec4 uniforms.
struct Mat34 {
    float m[12] { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 };
};

Mat34 multiply(const Mat34& a, const Mat34& b);

// An animation tied to a skeleton by bone name: for each bone, the index of its bone animation,
// -1 for a bone the animation leaves in its bind pose.
struct BoundAnim {
    const BfresSkeletalAnim* anim { nullptr };
    std::vector<int> boneAnims;
};

BoundAnim bindAnim(const BfresSkeleton&, const BfresSkeletalAnim&);

// A curve's value at frame, with its wrap modes outside its own frame range.
float evaluateCurve(const BfresCurve&, float frame);

// The animation's frame for a time in frames since it started: wrapped into [0, frameCount) when
// it repeats, held at frameCount when it doesn't.
float animFrame(const BfresSkeletalAnim&, double elapsedFrames);

// Every bone's model space matrix at frame. A null anim gives the bind pose. world gets one matrix
// a bone, in the skeleton's order.
void poseSkeleton(const BfresSkeleton&, const BoundAnim*, float frame, std::vector<Mat34>& world);

// The skinning palette: the world matrix of each matrix slot's bone. A rigid vertex is in its
// bone's space, so its slot's matrix takes it straight to model space.
void matrixPalette(const BfresSkeleton&, const std::vector<Mat34>& world, std::vector<Mat34>& palette);

// The toolbar Mii's animations: Wait repeats until the bookmarks open, then ReadBookMark plays once
// and holds its last pose until Wait starts again. Times in milliseconds, 60 frames a second.
class MiiBodySequence {
public:
    enum class Clip { Wait, ReadBookMark };

    void wait(double now);
    void readBookMark(double now);

    Clip clip() const { return m_clip; }
    // Frames since the clip started, before any looping or holding.
    double elapsedFrames(double now) const;

private:
    Clip m_clip { Clip::Wait };
    double m_startedAt { 0 };
};

} // namespace BiscottiWeb
