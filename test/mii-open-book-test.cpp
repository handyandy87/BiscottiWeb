// Mac checks of the open book on the browser's own files, packed by mii3d-real-pack.py: the body,
// both books and their clips load, the mesh holds both books under the palette's 64 matrices, Wait
// shows the closed book at the hands and folds the open one away, and ReadBookMark swaps them,
// lifts the open book to the face and goes on into WaitBookMark.
//   mii-open-book-test DIR

#include "../src/MiiFigure.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

using namespace BiscottiWeb;

namespace {

int failures;

void check(bool ok, const std::string& what)
{
    if (!ok) {
        std::printf("mii-open-book-test: failed: %s\n", what.c_str());
        ++failures;
    }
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

// Palette entries that are all zeros, the folded book's.
int foldedMatrices(const MiiFigureUniforms& uniforms)
{
    int folded = 0;
    for (int i = 0; i < uniforms.matrices; ++i) {
        const float* m = uniforms.palette + i * 12;
        if (std::all_of(m, m + 12, [](float value) { return value == 0; }))
            ++folded;
    }
    return folded;
}

// The highest bone of a book, in the body's model units.
float top(const std::vector<Mat34>& bones)
{
    float best = -1e9f;
    for (const Mat34& bone : bones)
        best = std::max(best, bone.m[7]);
    return best;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::fprintf(stderr, "usage: mii-open-book-test DIR\n");
        return 2;
    }
    std::string dir = argv[1];
    MiiBodyFiles files;
    check(files.load(stdioFiles(), dir + "/content", MiiBodyFiles::Body::Female), "loads: " + files.reason());
    check(files.hasOpenBook(), "has the open book: " + files.logLine());
    std::printf("%s\n", files.logLine().c_str());

    MiiFigureMesh mesh;
    std::string reason;
    check(mesh.build(files, reason), "mesh: " + reason);
    check(mesh.matrices() > 0 && mesh.matrices() <= kMiiFigureMaxMatrices, "palette fits: " + std::to_string(mesh.matrices()));

    MiiFigureFit fit;
    MiiFigureView view;
    MiiFigureUniforms uniforms;
    MiiFigureVertex face[4];
    MiiBodySequence sequence;
    MiiBodyFiles::Pose pose;

    sequence.wait(0);
    files.pose(sequence, 1000, pose);
    check(!pose.openBook && !pose.waitingOpen, "Wait holds the closed book");
    check(mesh.frame(pose, fit, view, miiFavoriteColor(0), uniforms, face, reason), "Wait frame: " + reason);
    int foldedOpen = foldedMatrices(uniforms);
    float closedTop = top(pose.bookBones);
    check(foldedOpen > 0, "Wait folds the open book away");

    sequence.readBookMark(2000);
    files.pose(sequence, 2000, pose);
    check(pose.openBook && !pose.waitingOpen, "ReadBookMark swaps in the open book");
    check(mesh.frame(pose, fit, view, miiFavoriteColor(0), uniforms, face, reason), "ReadBookMark frame: " + reason);
    int foldedClosed = foldedMatrices(uniforms);
    check(foldedClosed > 0 && foldedClosed != foldedOpen, "ReadBookMark folds the closed book away instead");

    // 34 frames in, the open book is up at the face, above where the closed one sits.
    files.pose(sequence, 2000 + 34 * 1000.0 / 60, pose);
    float readTop = top(pose.openBookBones);
    float headY = pose.head.m[7];
    std::printf("mii-open-book-test: closed book top %.2f, open book top %.2f, head %.2f\n", closedTop, readTop, headY);
    check(readTop > closedTop + 1, "the open book goes up past the closed one's place");

    files.pose(sequence, 2000 + 120 * 1000.0 / 60, pose);
    check(pose.openBook && pose.waitingOpen, "WaitBookMark after ReadBookMark");
    check(mesh.frame(pose, fit, view, miiFavoriteColor(0), uniforms, face, reason), "WaitBookMark frame: " + reason);
    check(std::fabs(top(pose.openBookBones) - readTop) < 3, "WaitBookMark keeps the book near the face");

    sequence.wait(5000);
    files.pose(sequence, 5000, pose);
    check(!pose.openBook, "Wait again puts the closed book back");

    if (failures)
        return 1;
    std::puts("mii-open-book-test: ok");
    return 0;
}
