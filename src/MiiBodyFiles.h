// Loads the toolbar Mii's body, book and animations out of the browser's own preload.oma, through
// file callbacks so the console reads its title folder and the Mac tests feed made-up files. Plain
// C++, so the Mac tests run it.
//
// What it takes from the pack:
//   g3ds/models/MiiBodyMid.bfres      FemaleBody or MaleBody
//   g3ds/models/MiiAnim.bfres         Wait, ReadBookMark and WaitBookMark
//   g3ds/models/ClosedBook.bfres      ClosedBook
//   g3ds/models/ClosedBookAnim.bfres  ClosedBook_Wait
//   g3ds/models/Book.bfres            Book, the open one, if it's there
//   g3ds/models/BookAnim.bfres        Book_Readbookmark and Book_WaitBookMark
// The book's animations put it where the hands are in the body's model space, so both draw with the
// same model matrix.

#pragma once

#include "Bfres.h"
#include "MiiSkeleton.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace BiscottiWeb {

// The biggest preload.oma read in. The browser's is about 2 MiB.
constexpr size_t kMaxPackFileBytes = 16u << 20;

struct MiiFileCallbacks {
    // Opens path for reading and gives its size, or null when it can't.
    std::function<void*(const char* path, uint64_t& size)> open;
    // Reads up to bytes into buffer. The count read, 0 at the end, below 0 on an error.
    std::function<long(void* file, uint8_t* buffer, size_t bytes)> read;
    std::function<void(void* file)> close;
};

class MiiBodyFiles {
public:
    enum class Body { Female, Male };

    MiiBodyFiles() = default;
    // The bound animations point into this object.
    MiiBodyFiles(const MiiBodyFiles&) = delete;
    MiiBodyFiles& operator=(const MiiBodyFiles&) = delete;

    // Reads contentDir/preload.oma and everything above out of it. False when any of it can't be
    // read or doesn't check out; reason() then says why and nothing is kept.
    bool load(const MiiFileCallbacks&, const std::string& contentDir, Body);

    bool loaded() const { return m_loaded; }
    const std::string& reason() const { return m_reason; }
    // One line for the log, either way:
    //   mii3d: body files loaded, 32 bones, 670 vertices, book 60 vertices, Wait 160 frames, ReadBookMark 35, open book 282 vertices
    //   mii3d: body files loaded, ..., open book not usable (<reason>), the closed one stays
    //   mii3d: files not usable (<reason>), the 2D Mii stays
    std::string logLine() const;

    const BfresModel& body() const { return m_body; }
    const BfresModel& book() const { return m_book; }
    // Empty when the open book didn't load, which leaves the closed one in the hands throughout.
    const BfresModel& openBook() const { return m_openBook; }
    bool hasOpenBook() const { return m_hasOpenBook; }
    const BfresSkeletalAnim& waitAnim() const { return m_wait; }
    const BfresSkeletalAnim& readBookMarkAnim() const { return m_readBookMark; }
    const BfresSkeletalAnim& bookWaitAnim() const { return m_bookWait; }
    // The head bone's index in body().skeleton, where the face picture goes.
    int headBone() const { return m_headBone; }

    // The body's and the books' bone matrices for where sequence is at now, and the head bone's.
    // Wait holds the closed book in ClosedBook_Wait's pose. ReadBookMark swaps it for the open one,
    // which Book_Readbookmark opens and lifts to the face, then the body loops WaitBookMark and the
    // book Book_WaitBookMark until the clip changes. Without the open book the closed one stays.
    struct Pose {
        std::vector<Mat34> bodyBones;
        std::vector<Mat34> bodyPalette;
        std::vector<Mat34> bookBones;
        std::vector<Mat34> openBookBones;
        // The open book shows and the closed one doesn't.
        bool openBook { false };
        // ReadBookMark is over and WaitBookMark loops.
        bool waitingOpen { false };
        Mat34 head;
        MiiBodySequence::Clip clip { MiiBodySequence::Clip::Wait };
        float frame { 0 };
    };
    void pose(const MiiBodySequence&, double now, Pose&) const;

private:
    bool fail(const std::string& reason);

    bool m_loaded { false };
    std::string m_reason;
    BfresModel m_body;
    BfresModel m_book;
    BfresSkeletalAnim m_wait;
    BfresSkeletalAnim m_readBookMark;
    BfresSkeletalAnim m_bookWait;
    BfresModel m_openBook;
    BfresSkeletalAnim m_waitBookMark;
    BfresSkeletalAnim m_openRead;
    BfresSkeletalAnim m_openWait;
    bool m_hasOpenBook { false };
    std::string m_openReason;
    BoundAnim m_waitBookMarkBound;
    BoundAnim m_openReadBound;
    BoundAnim m_openWaitBound;
    BoundAnim m_waitBound;
    BoundAnim m_readBookMarkBound;
    BoundAnim m_bookWaitBound;
    int m_headBone { -1 };
};

} // namespace BiscottiWeb
