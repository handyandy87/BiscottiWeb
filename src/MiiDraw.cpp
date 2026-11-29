// Mii.h's quads: the face picture where the console browser has its Mii, and the book it holds.

#include "Mii.h"

#include "MiiFigure.h"
#include "Panes.h"

#include <cmath>

namespace BiscottiWeb {

namespace {

// The console browser's Mii, measured on the manual's GamePad shots at 854x480: the face's width
// and how far its middle is right of and above N_AnimMii.
struct Placing {
    float face;
    float right;
    float up;
};
constexpr Placing kToolbar { 34, 0, 28 };
constexpr Placing kBook { 48, 3, 44 };
// How much of the picture's width the face takes, and where its middle is down the picture, for
// a face framed the way Mii Studio frames one.
constexpr float kFaceShare = 0.8f;
constexpr float kFaceMiddle = 0.5f;
// The side the picture is kept at, the book's, so neither place magnifies it.
constexpr int kKeptSide = static_cast<int>(kBook.face / kFaceShare + 0.5f);

} // namespace

int miiKeptSide()
{
    return kKeptSide;
}

namespace {

// The picture and its book with the face width, its middle right of and above at, and how far the
// book has unfolded (the book's own style says when it is open or closed outright).
void emitPlaced(std::vector<Quad>& quads, const Image& picture, const PanePoint& at, float faceWidth, float right, float up, MiiPose pose,
    const MiiBookStyle* book)
{
    if (!picture.width || !picture.height)
        return;
    float side = faceWidth / kFaceShare * at.scaleX;
    float middleX = at.x + right * at.scaleX;
    float middleY = at.y - up * at.scaleY;
    float left = middleX - side / 2;
    float top = middleY - side * kFaceMiddle - pose.lift * at.scaleY;
    float pivotX = middleX;
    float pivotY = top + side;
    float turn = pose.angle * 3.14159265f / 180;
    float cosine = std::cos(turn);
    float sine = std::sin(turn);
    Quad quad;
    quad.image = &picture;
    quad.material = spareMaterial(SparePane::Default);
    const float xs[4] = { left, left + side, left, left + side };
    const float ys[4] = { top, top, top + side, top + side };
    for (int corner = 0; corner < 4; ++corner) {
        float dx = xs[corner] - pivotX;
        float dy = ys[corner] - pivotY;
        quad.x[corner] = pivotX + dx * cosine - dy * sine;
        quad.y[corner] = pivotY + dx * sine + dy * cosine;
        quad.u[corner] = corner & 1 ? 1 : 0;
        quad.v[corner] = corner & 2 ? 1 : 0;
        for (int channel = 0; channel < 4; ++channel)
            quad.color[corner][channel] = 1;
    }
    for (int channel = 0; channel < 4; ++channel)
        quad.white[channel] = 1;
    quads.push_back(quad);
    if (!book)
        return;
    MiiBookPlace bookPlace;
    bookPlace.faceX = middleX;
    bookPlace.faceY = middleY - pose.lift * at.scaleY;
    bookPlace.faceWidth = faceWidth;
    bookPlace.scaleX = at.scaleX;
    bookPlace.scaleY = at.scaleY;
    bookPlace.pivotX = pivotX;
    bookPlace.pivotY = pivotY;
    bookPlace.pose = pose;
    for (const MiiBookPiece& piece : miiBookPieces(*book, bookPlace)) {
        Quad flat;
        for (int corner = 0; corner < 4; ++corner) {
            flat.x[corner] = piece.x[corner];
            flat.y[corner] = piece.y[corner];
            flat.color[corner][0] = (piece.rgb >> 16 & 0xff) / 255.0f;
            flat.color[corner][1] = (piece.rgb >> 8 & 0xff) / 255.0f;
            flat.color[corner][2] = (piece.rgb & 0xff) / 255.0f;
            flat.color[corner][3] = 1;
        }
        for (int channel = 0; channel < 4; ++channel)
            flat.white[channel] = 1;
        quads.push_back(flat);
    }
}

} // namespace

void emitMii(std::vector<Quad>& quads, const Image& picture, const PanePoint& at, MiiPlace place, MiiPose pose, const MiiBookStyle* book)
{
    const Placing& placing = place == MiiPlace::Book ? kBook : kToolbar;
    emitPlaced(quads, picture, at, placing.face, placing.right, placing.up, pose, book);
}

void emitMiiForm(std::vector<Quad>& quads, const Image& picture, const PanePoint& at, const MiiForm& form, const MiiBookStyle* book)
{
    auto between = [&](float from, float to, float by) { return from + (to - from) * by; };
    MiiBookStyle style;
    if (book)
        style = *book;
    style.open = form.open >= 1;
    style.unfold = form.open;
    emitPlaced(quads, picture, at, between(kToolbar.face, kBook.face, form.size), between(kToolbar.right, kBook.right, form.size),
        between(kToolbar.up, kBook.up, form.rise), form.pose, book ? &style : nullptr);
}

void emitMiiFigure(std::vector<Quad>& quads, const MiiFigureQuad& figure, const PanePoint& at)
{
    if (figure.texture < 0)
        return;
    float left = at.x - figure.anchorX * at.scaleX;
    float top = at.y - figure.anchorY * at.scaleY;
    float right = left + figure.width * at.scaleX;
    float bottom = top + figure.height * at.scaleY;
    Quad quad;
    quad.texture = figure.texture;
    const float xs[4] = { left, right, left, right };
    const float ys[4] = { top, top, bottom, bottom };
    for (int corner = 0; corner < 4; ++corner) {
        quad.x[corner] = xs[corner];
        quad.y[corner] = ys[corner];
        quad.u[corner] = corner & 1 ? 1 : 0;
        quad.v[corner] = corner & 2 ? 1 : 0;
        for (int channel = 0; channel < 4; ++channel)
            quad.color[corner][channel] = 1;
    }
    for (int channel = 0; channel < 4; ++channel)
        quad.white[channel] = 1;
    quads.push_back(quad);
}

} // namespace BiscottiWeb
