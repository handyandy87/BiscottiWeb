// MiiBodyFiles.h's loader.

#include "MiiBodyFiles.h"

#include "MiiPack.h"

#include <cstdio>

namespace BiscottiWeb {

namespace {

// The whole file at path, at most cap bytes.
bool readWhole(const MiiFileCallbacks& files, const std::string& path, size_t cap, std::vector<uint8_t>& out, std::string& reason)
{
    out.clear();
    if (!files.open || !files.read || !files.close) {
        reason = "no file access";
        return false;
    }
    uint64_t size = 0;
    void* file = files.open(path.c_str(), size);
    if (!file) {
        reason = "can't open preload.oma";
        return false;
    }
    bool ok = false;
    if (!size || size > cap) {
        reason = "preload.oma size";
    } else {
        out.resize(static_cast<size_t>(size));
        size_t have = 0;
        while (have < out.size()) {
            long got = files.read(file, out.data() + have, out.size() - have);
            if (got <= 0 || static_cast<size_t>(got) > out.size() - have)
                break;
            have += static_cast<size_t>(got);
        }
        ok = have == out.size();
        if (!ok)
            reason = "can't read preload.oma";
    }
    files.close(file);
    if (!ok)
        out.clear();
    return ok;
}

} // namespace

bool MiiBodyFiles::fail(const std::string& reason)
{
    m_loaded = false;
    m_reason = reason;
    m_body = BfresModel();
    m_book = BfresModel();
    m_wait = m_readBookMark = m_bookWait = BfresSkeletalAnim();
    m_waitBound = m_readBookMarkBound = m_bookWaitBound = BoundAnim();
    m_headBone = -1;
    return false;
}

bool MiiBodyFiles::load(const MiiFileCallbacks& files, const std::string& contentDir, Body body)
{
    std::string reason;
    std::vector<uint8_t> packed;
    if (!readWhole(files, contentDir + "/preload.oma", kMaxPackFileBytes, packed, reason))
        return fail(reason);
    std::vector<uint8_t> pack;
    bool inflated = inflatePack(packed.data(), packed.size(), kMaxPackInflated, pack, reason);
    packed = std::vector<uint8_t>();
    if (!inflated)
        return fail(reason);
    std::vector<PackFile> table;
    if (!readPackTable(pack.data(), pack.size(), table, reason))
        return fail(reason);

    struct Part {
        const char* file;
        const PackFile* found;
    };
    Part parts[] = {
        { "g3ds/models/MiiBodyMid.bfres", nullptr },
        { "g3ds/models/MiiAnim.bfres", nullptr },
        { "g3ds/models/ClosedBook.bfres", nullptr },
        { "g3ds/models/ClosedBookAnim.bfres", nullptr },
    };
    for (Part& part : parts) {
        part.found = findPackFile(table, part.file);
        if (!part.found)
            return fail(std::string("no ") + part.file);
    }
    const uint8_t* base = pack.data();
    const char* bodyName = body == Body::Female ? "FemaleBody" : "MaleBody";
    if (!readBfresModel(base + parts[0].found->offset, parts[0].found->size, bodyName, m_body, reason)
        || !readBfresSkeletalAnim(base + parts[1].found->offset, parts[1].found->size, "Wait", m_wait, reason)
        || !readBfresSkeletalAnim(base + parts[1].found->offset, parts[1].found->size, "ReadBookMark", m_readBookMark, reason)
        || !readBfresModel(base + parts[2].found->offset, parts[2].found->size, "ClosedBook", m_book, reason)
        || !readBfresSkeletalAnim(base + parts[3].found->offset, parts[3].found->size, "ClosedBook_Wait", m_bookWait, reason))
        return fail(reason);

    m_headBone = -1;
    for (size_t i = 0; i < m_body.skeleton.bones.size(); ++i) {
        if (m_body.skeleton.bones[i].name == "head")
            m_headBone = static_cast<int>(i);
    }
    if (m_headBone < 0)
        return fail("body has no head bone");
    m_waitBound = bindAnim(m_body.skeleton, m_wait);
    m_readBookMarkBound = bindAnim(m_body.skeleton, m_readBookMark);
    m_bookWaitBound = bindAnim(m_book.skeleton, m_bookWait);

    // The open book, which only takes the closed one's place: without it the closed one stays.
    m_hasOpenBook = false;
    m_openReason.clear();
    const PackFile* bookFile = findPackFile(table, "g3ds/models/Book.bfres");
    const PackFile* bookAnimFile = findPackFile(table, "g3ds/models/BookAnim.bfres");
    if (!bookFile || !bookAnimFile)
        m_openReason = "no Book.bfres or BookAnim.bfres";
    else {
        m_hasOpenBook = readBfresModel(base + bookFile->offset, bookFile->size, "Book", m_openBook, m_openReason)
            && readBfresSkeletalAnim(base + bookAnimFile->offset, bookAnimFile->size, "Book_Readbookmark", m_openRead, m_openReason)
            && readBfresSkeletalAnim(base + bookAnimFile->offset, bookAnimFile->size, "Book_WaitBookMark", m_openWait, m_openReason)
            && readBfresSkeletalAnim(base + parts[1].found->offset, parts[1].found->size, "WaitBookMark", m_waitBookMark, m_openReason);
    }
    if (m_hasOpenBook) {
        m_waitBookMarkBound = bindAnim(m_body.skeleton, m_waitBookMark);
        m_openReadBound = bindAnim(m_openBook.skeleton, m_openRead);
        m_openWaitBound = bindAnim(m_openBook.skeleton, m_openWait);
    } else {
        m_openBook = BfresModel();
        m_waitBookMark = m_openRead = m_openWait = BfresSkeletalAnim();
    }
    m_loaded = true;
    m_reason.clear();
    return true;
}

std::string MiiBodyFiles::logLine() const
{
    char line[384];
    if (m_loaded) {
        char open[160];
        if (m_hasOpenBook)
            snprintf(open, sizeof(open), "open book %u vertices", static_cast<unsigned>(m_openBook.vertexCount));
        else
            snprintf(open, sizeof(open), "open book not usable (%s), the closed one stays", m_openReason.c_str());
        snprintf(line, sizeof(line), "mii3d: body files loaded, %u bones, %u vertices, book %u vertices, Wait %d frames, ReadBookMark %d, %s",
            static_cast<unsigned>(m_body.skeleton.bones.size()), static_cast<unsigned>(m_body.vertexCount),
            static_cast<unsigned>(m_book.vertexCount), m_wait.frameCount, m_readBookMark.frameCount, open);
    } else {
        snprintf(line, sizeof(line), "mii3d: files not usable (%s), the 2D Mii stays", m_reason.empty() ? "not loaded" : m_reason.c_str());
    }
    return line;
}

void MiiBodyFiles::pose(const MiiBodySequence& sequence, double now, Pose& out) const
{
    out.clip = sequence.clip();
    if (!m_loaded) {
        out = Pose();
        return;
    }
    double elapsed = sequence.elapsedFrames(now);
    bool reading = out.clip == MiiBodySequence::Clip::ReadBookMark;
    out.openBook = reading && m_hasOpenBook;
    out.waitingOpen = out.openBook && m_readBookMark.frameCount > 0 && elapsed >= m_readBookMark.frameCount;
    if (out.waitingOpen) {
        double since = elapsed - m_readBookMark.frameCount;
        out.frame = animFrame(m_waitBookMark, since);
        poseSkeleton(m_body.skeleton, &m_waitBookMarkBound, out.frame, out.bodyBones);
        poseSkeleton(m_openBook.skeleton, &m_openWaitBound, animFrame(m_openWait, since), out.openBookBones);
    } else {
        const BfresSkeletalAnim& anim = reading ? m_readBookMark : m_wait;
        out.frame = animFrame(anim, elapsed);
        poseSkeleton(m_body.skeleton, reading ? &m_readBookMarkBound : &m_waitBound, out.frame, out.bodyBones);
        if (out.openBook)
            poseSkeleton(m_openBook.skeleton, &m_openReadBound, animFrame(m_openRead, elapsed), out.openBookBones);
        else
            out.openBookBones.clear();
    }
    matrixPalette(m_body.skeleton, out.bodyBones, out.bodyPalette);
    out.head = out.bodyBones[m_headBone];
    poseSkeleton(m_book.skeleton, &m_bookWaitBound, animFrame(m_bookWait, elapsed), out.bookBones);
}

} // namespace BiscottiWeb
