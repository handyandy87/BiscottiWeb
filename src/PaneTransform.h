// How a pane's turns, scale and position compose with its parent's, for Scene. The layouts are
// drawn straight on, so the screen sees x and y and z only matters to the turns of panes under a
// turned one.

#pragma once

#include <cmath>

namespace BiscottiWeb {

// Where a pane's origin point lands and how its axes run there, x' = a x + c y + tx and
// y' = b x + d y + ty. az and cz are where its x and y axes go in z, and e, f and g where its z
// axis goes.
struct Basis {
    float a { 1 }, b { 0 }, c { 0 }, d { 1 }, tx { 0 }, ty { 0 };
    float az { 0 }, cz { 0 }, e { 0 }, f { 0 }, g { 1 };
};

// A pane at x, y from its parent's origin point, turned rotX, rotY and rotZ degrees and scaled,
// under a parent placed at parent. The turn is z after y after x in the layout's y-up space, with
// z toward the viewer, then flipped onto the y-down screen: an entry of the screen's matrix is
// the layout's times -1 where its row or its column is y but not both. The scale applies to the
// pane's own x and y axes before the turn, and the position is carried through the parent's x and
// y axes, z left out.
inline Basis composeBasis(const Basis& parent, float x, float y, float rotX, float rotY, float rotZ, float scaleX, float scaleY)
{
    constexpr float kPi = 3.14159265358979f;
    auto cosine = [](float degrees) { return degrees == 0 ? 1.0f : std::cos(degrees * kPi / 180); };
    auto sine = [](float degrees) { return degrees == 0 ? 0.0f : std::sin(degrees * kPi / 180); };
    float cosX = cosine(rotX), sinX = sine(rotX);
    float cosY = cosine(rotY), sinY = sine(rotY);
    float cosZ = cosine(rotZ), sinZ = sine(rotZ);
    float turn[3][3] = {
        { cosZ * cosY, cosZ * sinY * sinX - sinZ * cosX, cosZ * sinY * cosX + sinZ * sinX },
        { sinZ * cosY, sinZ * sinY * sinX + cosZ * cosX, sinZ * sinY * cosX - cosZ * sinX },
        { -sinY, cosY * sinX, cosY * cosX },
    };
    const float flip[3] = { 1, -1, 1 };
    float axes[3][3];
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
            axes[row][column] = flip[row] * flip[column] * turn[row][column];
    // The pane's own axes, one per column, x and y scaled.
    float a = axes[0][0] * scaleX;
    float b = axes[1][0] * scaleX;
    float xz = axes[2][0] * scaleX;
    float c = axes[0][1] * scaleY;
    float d = axes[1][1] * scaleY;
    float yz = axes[2][1] * scaleY;
    float e = axes[0][2];
    float f = axes[1][2];
    float g = axes[2][2];
    Basis out;
    out.tx = parent.a * x + parent.c * y + parent.tx;
    out.ty = parent.b * x + parent.d * y + parent.ty;
    out.a = parent.a * a + parent.c * b + parent.e * xz;
    out.b = parent.b * a + parent.d * b + parent.f * xz;
    out.az = parent.az * a + parent.cz * b + parent.g * xz;
    out.c = parent.a * c + parent.c * d + parent.e * yz;
    out.d = parent.b * c + parent.d * d + parent.f * yz;
    out.cz = parent.az * c + parent.cz * d + parent.g * yz;
    out.e = parent.a * e + parent.c * f + parent.e * g;
    out.f = parent.b * e + parent.d * f + parent.f * g;
    out.g = parent.az * e + parent.cz * f + parent.g * g;
    return out;
}

// A size or a position along one axis of a pane a part's magnify resizes, or left alone.
inline float magnified(float value, bool resized, float magnify)
{
    return resized ? value * magnify : value;
}

} // namespace BiscottiWeb
