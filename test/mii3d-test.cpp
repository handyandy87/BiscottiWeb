// The 3D Mii readers, player and loader on the Mac, against the files mii3d-fixtures.py makes and
// the matrices mii3d-reference.py works out from them:
//   mii3d-test <fixture dir>
// with <fixture dir>/expected.txt holding the reference's output.

#include "../src/Bfres.h"
#include "../src/MiiBodyFiles.h"
#include "../src/MiiPack.h"
#include "../src/MiiSkeleton.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <sstream>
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

std::vector<uint8_t> readFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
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

// Callbacks that hand out one file from memory, whatever the path, 1000 bytes a read at most.
MiiFileCallbacks memoryFiles(const std::vector<uint8_t>& data, std::string* openedPath = nullptr)
{
    struct Open {
        size_t at { 0 };
    };
    MiiFileCallbacks files;
    files.open = [&data, openedPath](const char* path, uint64_t& size) -> void* {
        if (openedPath)
            *openedPath = path;
        size = data.size();
        return new Open;
    };
    files.read = [&data](void* file, uint8_t* buffer, size_t bytes) -> long {
        Open* open = static_cast<Open*>(file);
        size_t n = std::min({ bytes, data.size() - open->at, static_cast<size_t>(1000) });
        std::memcpy(buffer, data.data() + open->at, n);
        open->at += n;
        return static_cast<long>(n);
    };
    files.close = [](void* file) { delete static_cast<Open*>(file); };
    return files;
}

void testLoader(const std::string& dir)
{
    std::vector<uint8_t> pack = readFile(dir + "/pack.oma");
    std::vector<uint8_t> sarc = readFile(dir + "/pack-sarc.oma");
    check(!pack.empty() && !sarc.empty(), "fixture packs are there");
    std::string path;
    MiiBodyFiles female;
    check(female.load(memoryFiles(pack, &path), "/vol/content", MiiBodyFiles::Body::Female), "female body loads: " + female.reason());
    check(path == "/vol/content/preload.oma", "loader opens preload.oma in the content folder");
    check(female.logLine() == "mii3d: body files loaded, 32 bones, 670 vertices, book 60 vertices, Wait 160 frames, ReadBookMark 35, open book not usable (no Book.bfres or BookAnim.bfres), the closed one stays", "female log line: " + female.logLine());
    if (female.loaded()) {
        check(female.body().skeleton.bones[female.headBone()].name == "head", "head bone found");
        check(female.book().shapes.size() == 5 && female.book().shapes[0].material == "MiiColor", "book shapes and materials");
    }

    MiiBodyFiles male;
    check(male.load(memoryFiles(pack), "/vol/content", MiiBodyFiles::Body::Male), "male body loads");
    check(male.logLine() == "mii3d: body files loaded, 32 bones, 647 vertices, book 60 vertices, Wait 160 frames, ReadBookMark 35, open book not usable (no Book.bfres or BookAnim.bfres), the closed one stays", "male log line: " + male.logLine());

    MiiBodyFiles fromSarc;
    check(fromSarc.load(memoryFiles(sarc), "x", MiiBodyFiles::Body::Female), "pack as a SARC loads: " + fromSarc.reason());
    check(fromSarc.body().vertexCount == 670, "SARC pack gives the same body");

    MiiBodyFiles fromDisk;
    check(fromDisk.load(stdioFiles(), dir + "/content", MiiBodyFiles::Body::Female), "loads through stdio");

    // The callbacks failing, each way.
    MiiBodyFiles failed;
    check(!failed.load(MiiFileCallbacks(), "x", MiiBodyFiles::Body::Female) && failed.reason() == "no file access", "no callbacks");
    MiiFileCallbacks none = memoryFiles(pack);
    none.open = [](const char*, uint64_t&) -> void* { return nullptr; };
    check(!failed.load(none, "x", MiiBodyFiles::Body::Female) && failed.reason() == "can't open preload.oma", "open fails");
    check(failed.logLine() == "mii3d: files not usable (can't open preload.oma), the 2D Mii stays", "fallback log line: " + failed.logLine());
    MiiFileCallbacks broken = memoryFiles(pack);
    broken.read = [](void*, uint8_t*, size_t) -> long { return -1; };
    check(!failed.load(broken, "x", MiiBodyFiles::Body::Female) && failed.reason() == "can't read preload.oma", "read fails");
    MiiFileCallbacks liar = memoryFiles(pack);
    liar.read = [](void*, uint8_t*, size_t bytes) -> long { return static_cast<long>(bytes + 1); };
    check(!failed.load(liar, "x", MiiBodyFiles::Body::Female) && failed.reason() == "can't read preload.oma", "read claims too much");
    MiiFileCallbacks huge = memoryFiles(pack);
    huge.open = [](const char*, uint64_t& size) -> void* {
        size = (16u << 20) + 1;
        return new int;
    };
    huge.close = [](void* file) { delete static_cast<int*>(file); };
    check(!failed.load(huge, "x", MiiBodyFiles::Body::Female) && failed.reason() == "preload.oma size", "file too big");
    std::vector<uint8_t> empty;
    check(!failed.load(memoryFiles(empty), "x", MiiBodyFiles::Body::Female) && failed.reason() == "preload.oma size", "empty file");
    check(failed.body().skeleton.bones.empty() && !failed.loaded(), "nothing kept after a failure");

    // A load that fails after one that worked keeps nothing either.
    check(!female.load(none, "x", MiiBodyFiles::Body::Female) && female.body().buffers.empty() && female.headBone() == -1, "failed reload clears");
}

void testHostile(const std::string& dir)
{
    std::ifstream manifest(dir + "/hostile/manifest.txt");
    std::string line;
    int cases = 0;
    while (std::getline(manifest, line)) {
        size_t tab = line.find('\t');
        std::string name = line.substr(0, tab);
        std::string reason = line.substr(tab + 1);
        std::vector<uint8_t> pack = readFile(dir + "/hostile/" + name + ".oma");
        MiiBodyFiles files;
        bool loaded = files.load(memoryFiles(pack), "x", MiiBodyFiles::Body::Female);
        check(!loaded, "hostile " + name + " is refused");
        check(files.reason().find(reason) != std::string::npos, "hostile " + name + " gives '" + reason + "', got '" + files.reason() + "'");
        check(files.logLine() == "mii3d: files not usable (" + files.reason() + "), the 2D Mii stays", "hostile " + name + " log line");
        ++cases;
    }
    check(cases >= 40, "hostile set has its cases");
}

struct Loaded {
    BfresModel model;
    BfresSkeletalAnim anim;
    BoundAnim bound;
    bool hasAnim { false };
};

void testReference(const std::string& dir)
{
    std::ifstream expected(dir + "/expected.txt");
    std::map<std::string, std::unique_ptr<Loaded>> cache;
    std::map<std::string, std::vector<Mat34>> poses;
    std::string line;
    int poseLines = 0, vertexLines = 0, normalLines = 0;
    while (std::getline(expected, line)) {
        std::istringstream in(line);
        std::string kind, modelFile, modelName, animFile, animName;
        in >> kind >> modelFile >> modelName;
        if (kind == "normal") {
            size_t buffer, vertex;
            double want[3];
            in >> buffer >> vertex >> want[0] >> want[1] >> want[2];
            std::string key = modelFile + " " + modelName + " - - ";
            std::unique_ptr<Loaded>& slot = cache[key];
            if (!slot) {
                slot = std::make_unique<Loaded>();
                std::vector<uint8_t> data = readFile(dir + "/parts/" + modelFile);
                std::string reason;
                check(readBfresModel(data.data(), data.size(), modelName.c_str(), slot->model, reason), "reads " + modelName + ": " + reason);
            }
            const BfresModel& model = slot->model;
            bool ok = buffer < model.buffers.size() && vertex < model.buffers[buffer].count;
            for (int k = 0; ok && k < 3; ++k)
                ok = near(model.buffers[buffer].normals[3 * vertex + k], want[k]);
            check(ok, "normal: " + line);
            ++normalLines;
            continue;
        }
        double frame;
        in >> animFile >> animName >> frame;
        std::string key = modelFile + " " + modelName + " " + animFile + " " + animName;
        std::unique_ptr<Loaded>& slot = cache[key];
        if (!slot) {
            slot = std::make_unique<Loaded>();
            std::string reason;
            std::vector<uint8_t> data = readFile(dir + "/parts/" + modelFile);
            check(readBfresModel(data.data(), data.size(), modelName.c_str(), slot->model, reason), "reads " + modelName + ": " + reason);
            if (animFile != "-") {
                std::vector<uint8_t> animData = readFile(dir + "/parts/" + animFile);
                slot->hasAnim = readBfresSkeletalAnim(animData.data(), animData.size(), animName.c_str(), slot->anim, reason);
                check(slot->hasAnim, "reads " + animName + ": " + reason);
                slot->bound = bindAnim(slot->model.skeleton, slot->anim);
            }
        }
        std::ostringstream poseKey;
        poseKey << key << " " << frame;
        std::vector<Mat34>& world = poses[poseKey.str()];
        if (world.empty())
            poseSkeleton(slot->model.skeleton, slot->hasAnim ? &slot->bound : nullptr, static_cast<float>(frame), world);
        if (kind == "pose") {
            size_t bone;
            in >> bone;
            bool ok = bone < world.size();
            for (int k = 0; ok && k < 12; ++k) {
                double want;
                in >> want;
                ok = near(world[bone].m[k], want);
            }
            check(ok, "pose: " + line);
            ++poseLines;
        } else if (kind == "vertex") {
            size_t shapeIndex, k;
            double want[3];
            in >> shapeIndex >> k >> want[0] >> want[1] >> want[2];
            const BfresModel& model = slot->model;
            bool ok = shapeIndex < model.shapes.size() && k < model.shapes[shapeIndex].indices.size();
            if (ok) {
                const BfresShape& shape = model.shapes[shapeIndex];
                const BfresVertices& buffer = model.buffers[shape.vertexBuffer];
                uint32_t v = shape.indices[k];
                int bone = shape.skinCount ? model.skeleton.matrixToBone[buffer.matrixSlots[v]] : shape.bone;
                const Mat34& m = world[bone];
                const float* p = &buffer.positions[3 * v];
                for (int r = 0; ok && r < 3; ++r)
                    ok = near(m.m[4 * r] * p[0] + m.m[4 * r + 1] * p[1] + m.m[4 * r + 2] * p[2] + m.m[4 * r + 3], want[r]);
            }
            check(ok, "vertex: " + line);
            ++vertexLines;
        }
    }
    std::printf("reference: %d bone matrices, %d posed vertices, %d normals compared\n", poseLines, vertexLines, normalLines);
    check(poseLines > 800 && vertexLines > 5000 && normalLines > 100, "reference file has its lines");
}

void testCurves()
{
    BfresCurve curve;
    curve.cubic = false;
    curve.startFrame = 0;
    curve.endFrame = 10;
    curve.frames = { 0, 10 };
    curve.coefficients = { 0, 1, 1, 0 };
    check(near(evaluateCurve(curve, 5), 0.5), "linear middle");
    check(near(evaluateCurve(curve, 12), 1), "clamp after");
    check(near(evaluateCurve(curve, -3), 0), "clamp before");
    curve.postWrap = BfresWrap::Repeat;
    check(near(evaluateCurve(curve, 12), 0.2), "repeat");
    curve.postWrap = BfresWrap::Mirror;
    check(near(evaluateCurve(curve, 12), 0.8) && near(evaluateCurve(curve, 22), 0.2), "mirror");
    curve.postWrap = BfresWrap::RelativeRepeat;
    curve.delta = 1;
    check(near(evaluateCurve(curve, 12), 1.2) && near(evaluateCurve(curve, 25), 2.5), "relative repeat");
    curve.preWrap = BfresWrap::Repeat;
    check(near(evaluateCurve(curve, -3), 0.7), "repeat before");
    check(near(evaluateCurve(curve, NAN), 0), "not a number gives the start");

    BfresCurve cubic;
    cubic.startFrame = 0;
    cubic.endFrame = 4;
    cubic.frames = { 0, 4 };
    cubic.coefficients = { 1, 2, 3, 4, 10, 0, 0, 0 };
    check(near(evaluateCurve(cubic, 2), 1 + 2 * 0.5 + 3 * 0.25 + 4 * 0.125), "cubic middle");
    check(near(evaluateCurve(cubic, 4), 10), "cubic end");

    BfresSkeletalAnim loop;
    loop.frameCount = 160;
    loop.loop = true;
    check(near(animFrame(loop, 165), 5) && near(animFrame(loop, 160), 0) && near(animFrame(loop, -4), 0), "looping frames");
    BfresSkeletalAnim once;
    once.frameCount = 35;
    check(near(animFrame(once, 50), 35) && near(animFrame(once, 20.5), 20.5), "held frames");
}

void testSequence(const std::string& dir)
{
    MiiBodySequence sequence;
    sequence.wait(1000);
    check(sequence.clip() == MiiBodySequence::Clip::Wait && near(sequence.elapsedFrames(2000), 60), "Wait runs at 60 frames a second");
    check(near(sequence.elapsedFrames(500), 0), "no frames before the start");
    sequence.readBookMark(5000);
    check(sequence.clip() == MiiBodySequence::Clip::ReadBookMark && near(sequence.elapsedFrames(5500), 30), "ReadBookMark starts from 0");
    sequence.wait(7000);
    check(sequence.clip() == MiiBodySequence::Clip::Wait && near(sequence.elapsedFrames(7000), 0), "back to Wait");

    std::vector<uint8_t> pack = readFile(dir + "/pack.oma");
    MiiBodyFiles files;
    if (!files.load(memoryFiles(pack), "x", MiiBodyFiles::Body::Female)) {
        check(false, "sequence test's load: " + files.reason());
        return;
    }
    MiiBodyFiles::Pose pose;
    sequence.wait(1000);
    files.pose(sequence, 1000 + 3000, pose);
    check(pose.clip == MiiBodySequence::Clip::Wait && near(pose.frame, 20), "Wait starts over after 160 frames");
    check(pose.bodyBones.size() == 32 && pose.bookBones.size() == 5, "pose has every bone");
    bool same = true;
    for (int k = 0; k < 12; ++k)
        same = same && pose.head.m[k] == pose.bodyBones[files.headBone()].m[k];
    check(same, "head matrix is the head bone's");
    const BfresSkeleton& skeleton = files.body().skeleton;
    check(pose.bodyPalette.size() == skeleton.matrixToBone.size(), "palette has every slot");
    for (size_t i = 0; i < pose.bodyPalette.size(); ++i)
        check(!std::memcmp(&pose.bodyPalette[i], &pose.bodyBones[skeleton.matrixToBone[i]], sizeof(Mat34)), "palette slot follows its bone");

    sequence.readBookMark(10000);
    MiiBodyFiles::Pose early, held, later;
    files.pose(sequence, 10000 + 300, early);
    files.pose(sequence, 10000 + 35 * 1000 / 60.0, held);
    files.pose(sequence, 10000 + 9000, later);
    check(early.clip == MiiBodySequence::Clip::ReadBookMark && near(early.frame, 18), "ReadBookMark plays");
    check(near(held.frame, 35) && near(later.frame, 35), "ReadBookMark holds its last frame");
    check(!std::memcmp(held.bodyBones.data(), later.bodyBones.data(), sizeof(Mat34) * held.bodyBones.size()), "held pose doesn't move");

    MiiBodyFiles empty;
    empty.pose(sequence, 0, pose);
    check(pose.bodyBones.empty(), "nothing to pose before a load");
}

// Parses a file cut short at every 7th byte, with its size field cut to match, and then with
// bytes changed at random. Nothing may read outside the buffer, which the sanitizers catch.
void fuzzPart(const std::vector<uint8_t>& good, bool model, const char* name, std::mt19937& random)
{
    std::string reason;
    BfresModel m;
    BfresSkeletalAnim a;
    auto parse = [&](const std::vector<uint8_t>& data) {
        return model ? readBfresModel(data.data(), data.size(), name, m, reason) : readBfresSkeletalAnim(data.data(), data.size(), name, a, reason);
    };
    check(parse(good), std::string("fuzz base parses: ") + name);
    for (size_t length = 0; length < good.size(); length += 7) {
        std::vector<uint8_t> cut(good.begin(), good.begin() + static_cast<long>(length));
        if (length >= 0x10) {
            for (int k = 0; k < 4; ++k)
                cut[0x0c + k] = static_cast<uint8_t>(length >> (24 - 8 * k));
        }
        bool ok = parse(cut);
        check(ok || !reason.empty(), "a cut file that fails says why");
    }
    for (int round = 0; round < 1500; ++round) {
        std::vector<uint8_t> bent = good;
        int changes = 1 + static_cast<int>(random() % 4);
        for (int c = 0; c < changes; ++c) {
            size_t at = 0x10 + random() % (bent.size() - 0x10);
            bent[at] = static_cast<uint8_t>(random() % 3 == 0 ? 0xff : random());
        }
        parse(bent);
    }
}

void testFuzz(const std::string& dir)
{
    std::mt19937 random(693);
    fuzzPart(readFile(dir + "/parts/MiiBodyMid.bfres"), true, "FemaleBody", random);
    fuzzPart(readFile(dir + "/parts/ClosedBook.bfres"), true, "ClosedBook", random);
    fuzzPart(readFile(dir + "/parts/MiiAnim.bfres"), false, "Wait", random);
    fuzzPart(readFile(dir + "/parts/MiiAnim.bfres"), false, "QuatTurn", random);
    fuzzPart(readFile(dir + "/parts/ClosedBookAnim.bfres"), false, "ClosedBook_Wait", random);

    // The pack: cut short anywhere, and its table bent.
    std::vector<uint8_t> packed = readFile(dir + "/pack.oma");
    std::vector<uint8_t> blob;
    std::string reason;
    check(inflatePack(packed.data(), packed.size(), kMaxPackInflated, blob, reason), "pack inflates");
    check(!inflatePack(packed.data(), packed.size(), blob.size() - 1, blob, reason) && reason.rfind("pack inflates past", 0) == 0, "cap one byte short refuses");
    check(inflatePack(packed.data(), packed.size(), kMaxPackInflated, blob, reason), "pack inflates again");
    std::vector<uint8_t> exact;
    check(inflatePack(packed.data(), packed.size(), blob.size(), exact, reason) && exact == blob, "cap of exactly the size is fine");
    for (size_t length = 0; length < packed.size(); length += 97) {
        std::vector<uint8_t> out;
        check(!inflatePack(packed.data(), length, kMaxPackInflated, out, reason) && out.empty(), "cut pack refused");
    }
    std::vector<PackFile> table;
    check(readPackTable(blob.data(), blob.size(), table, reason) && table.size() == 5, "table has five files");
    for (size_t length = 0; length < blob.size(); length += 13)
        readPackTable(blob.data(), length, table, reason);
    for (int round = 0; round < 3000; ++round) {
        std::vector<uint8_t> bent = blob;
        size_t tail = std::min<size_t>(bent.size(), 400);
        for (int c = 0; c < 3; ++c)
            bent[bent.size() - 1 - random() % tail] = static_cast<uint8_t>(random());
        if (readPackTable(bent.data(), bent.size(), table, reason)) {
            for (const PackFile& file : table)
                check(file.offset <= bent.size() && file.size <= bent.size() - file.offset, "bent table stays inside");
        }
    }
    std::vector<uint8_t> sarc;
    std::vector<uint8_t> sarcPacked = readFile(dir + "/pack-sarc.oma");
    check(inflatePack(sarcPacked.data(), sarcPacked.size(), kMaxPackInflated, sarc, reason), "SARC pack inflates");
    for (int round = 0; round < 3000; ++round) {
        std::vector<uint8_t> bent = sarc;
        for (int c = 0; c < 3; ++c)
            bent[random() % 0x200] = static_cast<uint8_t>(random());
        if (readSarc(bent.data(), bent.size(), table, reason)) {
            for (const PackFile& file : table)
                check(file.offset <= bent.size() && file.size <= bent.size() - file.offset, "bent SARC stays inside");
        }
    }
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: mii3d-test <fixture dir>\n");
        return 2;
    }
    std::string dir = argv[1];
    testLoader(dir);
    testHostile(dir);
    testReference(dir);
    testCurves();
    testSequence(dir);
    testFuzz(dir);
    if (failures) {
        std::printf("mii3d-test: %d failed\n", failures);
        return 1;
    }
    std::printf("mii3d-test: all passed\n");
    return 0;
}
