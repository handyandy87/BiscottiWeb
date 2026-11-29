// MiiFigure on mii3d-fixtures.py's made-up files: the mesh takes every body and book vertex to the
// same place the pose does, the frame's checks turn down bad matrices, the projection puts the
// anchor where the view says, and the script plays Wait and ReadBookMark on the shell's events.
// Prints what a frame's posing and uniforms cost on this Mac. With MII3D_CONTENT set to a folder
// holding a real preload.oma it runs the same checks on that too.
//
//   mii-figure-test <fixture folder>

#include "../src/MiiFigure.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace BiscottiWeb;

namespace {

int failures = 0;

void check(bool ok, const std::string& what)
{
    if (!ok) {
        if (failures < 40)
            std::printf("FAIL %s\n", what.c_str());
        ++failures;
    }
}

bool near(double got, double want)
{
    return std::fabs(got - want) <= 1e-3 + 1e-4 * std::fabs(want);
}

MiiFileCallbacks stdioFiles()
{
    MiiFileCallbacks files;
    files.open = [](const char* path, uint64_t& size) -> void* {
        FILE* f = std::fopen(path, "rb");
        if (!f)
            return nullptr;
        std::fseek(f, 0, SEEK_END);
        size = static_cast<uint64_t>(std::ftell(f));
        std::fseek(f, 0, SEEK_SET);
        return f;
    };
    files.read = [](void* file, uint8_t* buffer, size_t bytes) -> long { return static_cast<long>(std::fread(buffer, 1, bytes, static_cast<FILE*>(file))); };
    files.close = [](void* file) { std::fclose(static_cast<FILE*>(file)); };
    return files;
}

void apply(const float* rows, const float* p, float w, float* out)
{
    for (int r = 0; r < 3; ++r)
        out[r] = rows[r * 4] * p[0] + rows[r * 4 + 1] * p[1] + rows[r * 4 + 2] * p[2] + rows[r * 4 + 3] * w;
}

// Every mesh vertex through the frame's palette against the same vertex through the pose, the
// way stage A's test poses them.
void checkSkinning(const MiiBodyFiles& files, const MiiFigureMesh& mesh, const MiiBodyFiles::Pose& pose, const MiiFigureUniforms& uniforms,
    const std::string& label)
{
    size_t at = 0;
    int bad = 0;
    for (int part = 0; part < 2; ++part) {
        const BfresModel& model = part ? files.book() : files.body();
        for (const BfresShape& shape : model.shapes) {
            const BfresVertices& buffer = model.buffers[shape.vertexBuffer];
            for (uint32_t v = 0; v < buffer.count; ++v, ++at) {
                const MiiFigureVertex& vertex = mesh.vertices()[at];
                const Mat34& want = part ? pose.bookBones[shape.bone]
                    : shape.skinCount ? pose.bodyPalette[buffer.matrixSlots[v]] : pose.bodyBones[shape.bone];
                int entry = static_cast<int>(vertex.extra[0]);
                if (entry < 0 || entry >= uniforms.matrices) {
                    ++bad;
                    continue;
                }
                float got[3], expected[3], gotNormal[3], expectedNormal[3];
                apply(uniforms.palette + entry * 12, vertex.position, 1, got);
                apply(want.m, &buffer.positions[v * 3], 1, expected);
                apply(uniforms.palette + entry * 12, vertex.normal, 0, gotNormal);
                apply(want.m, &buffer.normals[v * 3], 0, expectedNormal);
                for (int k = 0; k < 3; ++k) {
                    if (!near(got[k], expected[k]) || !near(gotNormal[k], expectedNormal[k]))
                        ++bad;
                }
            }
        }
    }
    check(at == mesh.faceFirstVertex(), label + ": the face follows the body and the book");
    check(!bad, label + ": every vertex lands where the pose puts it (" + std::to_string(bad) + " off)");
}

void checkFiles(const MiiBodyFiles& files, const std::string& label, bool timing)
{
    MiiFigureMesh mesh;
    std::string reason;
    check(mesh.build(files, reason), label + ": mesh builds: " + reason);
    check(mesh.vertices().size() == files.body().vertexCount + files.book().vertexCount + 4, label + ": every vertex and the face's four");
    size_t indices = 0;
    for (const auto& shape : files.body().shapes)
        indices += shape.indices.size();
    for (const auto& shape : files.book().shapes)
        indices += shape.indices.size();
    check(mesh.meshIndexCount() == indices && mesh.indices().size() == indices + 6, label + ": every triangle and the face's two");
    check(mesh.matrices() > 0 && mesh.matrices() <= kMiiFigureMaxMatrices, label + ": palette fits");
    for (uint16_t index : mesh.indices())
        check(index < mesh.vertices().size(), label + ": index in range");

    MiiFigureFit fit;
    MiiFigureView view;
    MiiFigureUniforms uniforms;
    MiiFigureVertex face[4];
    MiiBodySequence sequence;
    sequence.wait(0);
    MiiBodyFiles::Pose pose;
    for (double now : { 0.0, 500.0, 1333.0, 2666.0 }) {
        files.pose(sequence, now, pose);
        check(mesh.frame(pose, fit, view, miiFavoriteColor(0), uniforms, face, reason), label + ": Wait frame: " + reason);
        checkSkinning(files, mesh, pose, uniforms, label + " Wait at " + std::to_string(now));
    }
    sequence.readBookMark(3000);
    for (double now : { 3000.0, 3200.0, 3583.0, 9000.0 }) {
        files.pose(sequence, now, pose);
        check(mesh.frame(pose, fit, view, miiFavoriteColor(5), uniforms, face, reason), label + ": ReadBookMark frame: " + reason);
        checkSkinning(files, mesh, pose, uniforms, label + " ReadBookMark at " + std::to_string(now));
    }
    check(near(uniforms.paints[0], 0x0a / 255.0) && near(uniforms.paints[2], 0xb4 / 255.0), label + ": favorite color goes in the first paint");

    // The face: its bottom edge's middle the fit's drop below the head bone along the bone's up,
    // pulled toward the camera, as wide as the fit says times the bone's scale.
    const Mat34& head = pose.head;
    float scale = std::sqrt(head.m[1] * head.m[1] + head.m[5] * head.m[5] + head.m[9] * head.m[9]);
    float bottomX = (face[2].position[0] + face[3].position[0]) / 2;
    float bottomY = (face[2].position[1] + face[3].position[1]) / 2;
    float flat = std::hypot(head.m[1], head.m[5]);
    float dropX = flat > 1e-3f ? head.m[1] / flat * fit.faceDrop * scale : 0;
    float dropY = flat > 1e-3f ? head.m[5] / flat * fit.faceDrop * scale : fit.faceDrop * scale;
    check(near(bottomX, head.m[3] - dropX) && near(bottomY, head.m[7] - dropY), label + ": face stands the drop below the head bone");
    check(face[0].position[2] > head.m[11], label + ": face in front of the head");
    float width = std::hypot(face[1].position[0] - face[0].position[0], face[1].position[1] - face[0].position[1]);
    check(near(width, fit.faceSide * scale), label + ": face side scales with the bone");
    check(face[0].extra[2] == 0 && face[0].extra[3] == 0 && face[2].extra[2] == 1 && face[2].extra[3] == 1, label + ": face reads the picture top left to bottom right");
    check(static_cast<int>(face[0].extra[1]) == static_cast<int>(MiiFigurePaint::Face), label + ": face is painted with the picture");

    if (!timing)
        return;
    // What a frame costs on the CPU: the pose and the uniforms, as the console's pass does them.
    constexpr int kFrames = 20000;
    auto start = std::chrono::steady_clock::now();
    float sink = 0;
    for (int i = 0; i < kFrames; ++i) {
        files.pose(sequence, i * 1000.0 / 60, pose);
        mesh.frame(pose, fit, view, 0, uniforms, face, reason);
        sink += uniforms.palette[3];
    }
    double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / kFrames;
    std::printf("mii-figure-test: %s, %d matrices, %zu vertices, %.2f us a frame on this Mac (pose and uniforms)%s\n", label.c_str(),
        mesh.matrices(), mesh.vertices().size(), us, sink == 12345 ? " " : "");
}

void checkProjection()
{
    MiiFigureFit fit;
    MiiFigureView view;
    // A body with one triangle on one rigid slot is enough to get a frame.
    BfresModel body;
    body.skeleton.bones.resize(1);
    body.skeleton.matrixToBone = { 0 };
    BfresVertices buffer;
    buffer.count = 3;
    buffer.skinCount = 1;
    buffer.positions = { 0, 0, 0, 1, 0, 0, 0, 1, 0 };
    buffer.normals = { 0, 0, 1, 0, 0, 1, 0, 0, 1 };
    buffer.matrixSlots = { 0, 0, 0 };
    body.buffers.push_back(buffer);
    body.shapes.push_back({ "s", "mt_body", 0, 0, 1, { 0, 1, 2 } });
    BfresModel book;
    MiiFigureMesh mesh;
    std::string reason;
    check(mesh.build(body, book, reason), "one triangle builds: " + reason);
    MiiBodyFiles::Pose pose;
    pose.bodyPalette.resize(1);
    pose.bodyBones.resize(1);
    MiiFigureUniforms uniforms;
    MiiFigureVertex face[4];
    check(mesh.frame(pose, fit, view, 0, uniforms, face, reason), "one triangle frame: " + reason);
    // The model's point at the anchor's height on x 0 lands on the view's anchor.
    float clipX = 0 * uniforms.view[0] + uniforms.view[1];
    float clipY = fit.anchorY * uniforms.view[2] + uniforms.view[3];
    float pixelX = (clipX + 1) / 2 * view.shownWidth();
    float pixelY = (1 - clipY) / 2 * view.shownHeight();
    check(near(pixelX, view.anchorX) && near(pixelY, view.anchorY), "anchor lands on the view's anchor");
    // One model unit is fit.scale GamePad pixels both ways, up being up.
    float upY = (1 - ((fit.anchorY + 1) * uniforms.view[2] + uniforms.view[3])) / 2 * view.shownHeight();
    check(near(pixelY - upY, fit.scale), "a unit up is scale pixels up");
    float nearZ = 10 * uniforms.view[4] + uniforms.view[5];
    float farZ = -10 * uniforms.view[4] + uniforms.view[5];
    check(nearZ < farZ && nearZ > 0 && farZ < 1, "nearer the camera is less depth, inside 0 to 1");

    // Bad poses go to the 2D Mii with a reason and nothing written.
    MiiBodyFiles::Pose bad = pose;
    bad.bodyPalette[0].m[3] = NAN;
    check(!mesh.frame(bad, fit, view, 0, uniforms, face, reason) && reason == "a matrix that isn't finite", "NaN matrix refused: " + reason);
    bad = pose;
    bad.bodyPalette[0].m[5] = INFINITY;
    check(!mesh.frame(bad, fit, view, 0, uniforms, face, reason) && reason == "a matrix that isn't finite", "infinite matrix refused");
    bad = pose;
    bad.head.m[7] = NAN;
    check(!mesh.frame(bad, fit, view, 0, uniforms, face, reason) && reason == "a head matrix that isn't finite", "NaN head refused");
    bad = pose;
    bad.head.m[1] = bad.head.m[5] = bad.head.m[9] = 0;
    check(!mesh.frame(bad, fit, view, 0, uniforms, face, reason) && reason == "a head bone scaled to nothing", "flat head refused");
    bad = pose;
    bad.bodyPalette.clear();
    check(!mesh.frame(bad, fit, view, 0, uniforms, face, reason) && reason == "a pose short of a matrix", "short pose refused");
    MiiFigureMesh empty;
    check(!empty.frame(pose, fit, view, 0, uniforms, face, reason) && reason == "no mesh", "empty mesh refused");

    // Slots up to 63 plus the face's identity fit; one more doesn't.
    for (int slots : { 63, 64 }) {
        BfresModel many;
        many.skeleton.bones.resize(slots);
        BfresVertices lots;
        lots.count = slots;
        lots.skinCount = 1;
        for (int i = 0; i < slots; ++i) {
            many.skeleton.matrixToBone.push_back(static_cast<uint16_t>(i));
            lots.positions.insert(lots.positions.end(), { 0, 0, 0 });
            lots.normals.insert(lots.normals.end(), { 0, 0, 1 });
            lots.matrixSlots.push_back(static_cast<uint8_t>(i));
        }
        many.buffers.push_back(lots);
        many.shapes.push_back({ "s", "mt_body", 0, 0, 1, { 0, 1, 2 } });
        MiiFigureMesh big;
        bool built = big.build(many, book, reason);
        if (slots == 63)
            check(built && big.matrices() == 64, "63 slots and the face fit");
        else
            check(!built && reason == "more than 64 matrices" && big.vertices().empty(), "64 slots refused: " + reason);
    }

    // Broken models refused, each with its reason, leaving nothing built.
    struct Broken {
        const char* what;
        void (*breakIt)(BfresModel&);
    };
    const Broken broken[] = {
        { "a shape without its vertices", [](BfresModel& m) { m.shapes[0].vertexBuffer = 5; } },
        { "a vertex buffer short of its count", [](BfresModel& m) { m.buffers[0].count = 4; } },
        { "a vertex on a matrix slot the skeleton doesn't have", [](BfresModel& m) { m.buffers[0].matrixSlots[1] = 9; } },
        { "an index past its vertices", [](BfresModel& m) { m.shapes[0].indices[2] = 3; } },
        { "a shape on a bone the skeleton doesn't have", [](BfresModel& m) { m.shapes[0].skinCount = 0; m.shapes[0].bone = 4; } },
        { "no whole triangles", [](BfresModel& m) { m.shapes[0].indices.pop_back(); } },
    };
    for (const Broken& b : broken) {
        BfresModel model = body;
        b.breakIt(model);
        MiiFigureMesh refused;
        check(!refused.build(model, book, reason) && reason == b.what && refused.vertices().empty() && refused.indices().empty(),
            std::string("refused: ") + b.what + " got " + reason);
    }
    BfresModel skinnedBook = body;
    check(!mesh.build(body, skinnedBook, reason) && reason == "a skinned book", "skinned book refused");
}

void checkScript()
{
    // The shell's events against stage A's sequence: Wait from showing, ReadBookMark from the
    // button through the book, Wait again from frame 0 after it closes.
    MiiFigureScript script;
    script.shown(true, 1000);
    check(script.sequence().clip() == MiiBodySequence::Clip::Wait && near(script.sequence().elapsedFrames(1000), 0), "showing starts Wait");
    script.shown(true, 2000);
    check(near(script.sequence().elapsedFrames(2000), 60), "showing again doesn't restart Wait");
    script.bookButton(3000);
    check(script.sequence().clip() == MiiBodySequence::Clip::ReadBookMark && near(script.sequence().elapsedFrames(3000), 0), "button starts ReadBookMark");
    script.shown(false, 3200);
    script.shown(true, 3300);
    check(script.sequence().clip() == MiiBodySequence::Clip::ReadBookMark && near(script.sequence().elapsedFrames(3300), 18),
        "moving into the book keeps ReadBookMark going");
    script.bookClosed(8000);
    check(script.sequence().clip() == MiiBodySequence::Clip::Wait && near(script.sequence().elapsedFrames(8000), 0), "closing goes back to Wait");
    script.bookClosed(9000);
    check(near(script.sequence().elapsedFrames(9000), 60), "closing twice doesn't restart Wait");
    script.shown(false, 9500);
    check(!script.showing(), "hidden");
    script.shown(true, 10000);
    check(near(script.sequence().elapsedFrames(10000), 0), "showing after hiding restarts Wait");
    MiiFigureScript fresh;
    fresh.bookClosed(500);
    check(fresh.sequence().clip() == MiiBodySequence::Clip::Wait, "closing a book never opened stays in Wait");
}

void checkFit()
{
    MiiFigureFit fit;
    check(parseMiiFigureFit("8,6,9.5", fit) && fit.scale == 8 && fit.faceSide == 6 && fit.anchorY == 9.5f
            && fit.faceDrop == MiiFigureFit().faceDrop, "fit parses");
    check(parseMiiFigureFit("8,6,9.5,1.25", fit) && fit.anchorY == 9.5f && fit.faceDrop == 1.25f, "fit parses a drop");
    MiiFigureFit kept;
    for (const char* text : { "", "8,6", "8,6,9,1,2", "8,6,9,", "8,6,9,500", "0,6,9", "8,-1,9", "8,6,x", "nan,6,9", "8 ,6,9", "1e9,6,9", "8,6,9 " })
        check(!parseMiiFigureFit(text, kept) && kept.scale == MiiFigureFit().scale, std::string("fit refused: ") + text);
    check(!parseMiiFigureFit(nullptr, kept), "no fit");
    check(miiFavoriteColor(0) == 0xd21e14 && miiFavoriteColor(11) == 0x181814 && miiFavoriteColor(12) == miiFavoriteColor(0)
            && miiFavoriteColor(-1) == miiFavoriteColor(0),
        "favorite colors, red for out of range");
    // Bytes 0x18 and 0x19 as the console's FFLStoreData has them: a man born on 5 January with red
    // as his color, a woman born on 31 December with black, and a favorite man in yellow.
    auto man = miiBodyBits(0xa2, 0x00);
    check(!man.female && man.favoriteColor == 0, "body bits: man in red");
    auto woman = miiBodyBits(0xf9, 0x2f);
    check(woman.female && woman.favoriteColor == 11, "body bits: woman in black");
    auto favorite = miiBodyBits(0x22, 0x48);
    check(!favorite.female && favorite.favoriteColor == 2, "body bits: favorite man in yellow");
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::printf("usage: mii-figure-test <fixture folder>\n");
        return 2;
    }
    std::string dir = argv[1];
    for (auto body : { MiiBodyFiles::Body::Female, MiiBodyFiles::Body::Male }) {
        MiiBodyFiles files;
        check(files.load(stdioFiles(), dir + "/content", body), "fixture loads: " + files.reason());
        if (files.loaded())
            checkFiles(files, body == MiiBodyFiles::Body::Female ? "fixture female" : "fixture male", body == MiiBodyFiles::Body::Female);
    }
    if (const char* real = std::getenv("MII3D_CONTENT")) {
        for (auto body : { MiiBodyFiles::Body::Female, MiiBodyFiles::Body::Male }) {
            MiiBodyFiles files;
            check(files.load(stdioFiles(), real, body), "real files load: " + files.reason());
            if (files.loaded())
                checkFiles(files, body == MiiBodyFiles::Body::Female ? "real female" : "real male", true);
        }
    }
    checkProjection();
    checkScript();
    checkFit();
    if (failures) {
        std::printf("mii-figure-test: %d failed\n", failures);
        return 1;
    }
    std::printf("mii-figure-test: all passed\n");
    return 0;
}
