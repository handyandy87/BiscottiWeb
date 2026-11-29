// MiiPack.h's inflate and table readers. Every read is checked against the buffer it's in.

#include "MiiPack.h"

#include <zlib.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace BiscottiWeb {

namespace {

constexpr size_t kMaxNameBytes = 256;
// How many places that look like a table get a full check before the pack counts as broken.
constexpr int kMaxTableTries = 16;

uint32_t be32(const uint8_t* p)
{
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) | (static_cast<uint32_t>(p[2]) << 8) | p[3];
}

uint16_t be16(const uint8_t* p)
{
    return static_cast<uint16_t>((p[0] << 8) | p[1]);
}

// A NUL ended name of at most kMaxNameBytes at at, ending before end. Empty when there isn't one.
std::string nameAt(const uint8_t* data, size_t at, size_t end)
{
    size_t stop = at;
    while (stop < end && stop - at < kMaxNameBytes && data[stop] != 0)
        ++stop;
    if (stop >= end || data[stop] != 0)
        return {};
    return std::string(reinterpret_cast<const char*>(data + at), stop - at);
}

// The table at at, all of it checked. False when any of it is off.
bool tableAt(const uint8_t* data, size_t size, size_t at, std::vector<PackFile>& files)
{
    size_t count = be32(data + at);
    size_t names = at + 4 + count * 16;
    files.clear();
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* e = data + at + 4 + i * 16;
        size_t nameLength = be32(e);
        size_t nameOffset = be32(e + 4);
        size_t offset = be32(e + 8);
        size_t length = be32(e + 12);
        if (nameLength < 2 || nameLength > kMaxNameBytes || nameOffset > size - names || nameLength > size - names - nameOffset)
            return false;
        size_t nameEnd = names + nameOffset + nameLength;
        std::string name = nameAt(data, names + nameOffset, nameEnd);
        if (name.size() + 1 != nameLength)
            return false;
        if (offset > at || length > at - offset)
            return false;
        files.push_back({ std::move(name), offset, length });
    }
    return true;
}

} // namespace

bool inflatePack(const uint8_t* data, size_t size, size_t cap, std::vector<uint8_t>& out, std::string& reason)
{
    out.clear();
    if (size == 0 || size > 0x7fffffffu) {
        reason = "pack is empty or too big";
        return false;
    }
    z_stream z;
    memset(&z, 0, sizeof(z));
    if (inflateInit(&z) != Z_OK) {
        reason = "zlib didn't start";
        return false;
    }
    out.resize(std::min<size_t>(cap, 1u << 20));
    z.next_in = const_cast<Bytef*>(data);
    z.avail_in = static_cast<uInt>(size);
    int rc = Z_OK;
    while (true) {
        size_t have = static_cast<size_t>(z.total_out);
        if (have == out.size()) {
            if (out.size() >= cap) {
                // One more byte out means the stream is bigger than cap.
                uint8_t probe;
                z.next_out = &probe;
                z.avail_out = 1;
                rc = inflate(&z, Z_NO_FLUSH);
                if (rc == Z_STREAM_END && z.avail_out == 1)
                    break;
                char text[64];
                snprintf(text, sizeof(text), "pack inflates past %u MiB", static_cast<unsigned>(cap >> 20));
                reason = text;
                rc = Z_BUF_ERROR;
                break;
            }
            out.resize(std::min(cap, out.size() * 2));
        }
        z.next_out = out.data() + have;
        z.avail_out = static_cast<uInt>(out.size() - have);
        rc = inflate(&z, Z_NO_FLUSH);
        if (rc == Z_STREAM_END)
            break;
        if (rc == Z_BUF_ERROR && z.avail_out != 0) {
            reason = z.avail_in == 0 ? "pack is cut short" : "pack isn't a zlib stream";
            break;
        }
        if (rc != Z_OK && rc != Z_BUF_ERROR) {
            reason = "pack isn't a zlib stream";
            break;
        }
    }
    size_t produced = static_cast<size_t>(z.total_out);
    inflateEnd(&z);
    if (rc != Z_STREAM_END) {
        out.clear();
        out.shrink_to_fit();
        return false;
    }
    out.resize(produced);
    return true;
}

bool readPackTable(const uint8_t* data, size_t size, std::vector<PackFile>& files, std::string& reason)
{
    files.clear();
    if (size >= 8 && memcmp(data, "SARC", 4) == 0)
        return readSarc(data, size, files, reason);
    // Tables sit on 4 byte boundaries. The search only goes as far back as the biggest table.
    size_t reach = 4 + kMaxPackFiles * (16 + kMaxNameBytes);
    size_t lowest = size > reach ? size - reach : 0;
    int tries = 0;
    size_t top = size >= 20 ? (size - 20) & ~static_cast<size_t>(3) : 0;
    for (size_t step = 0; size >= 20 && step * 4 <= top; ++step) {
        size_t at = top - step * 4;
        if (at < lowest)
            break;
        size_t count = be32(data + at);
        if (count == 0 || count > kMaxPackFiles || count > (size - at - 4) / 16)
            continue;
        size_t names = at + 4 + count * 16;
        const uint8_t* first = data + at + 4;
        const uint8_t* last = data + at + 4 + (count - 1) * 16;
        // The first name starts the names, and the last one ends the pack.
        if (be32(first + 4) != 0 || static_cast<uint64_t>(be32(last + 4)) + be32(last) != size - names)
            continue;
        if (tableAt(data, size, at, files))
            return true;
        if (++tries == kMaxTableTries)
            break;
    }
    files.clear();
    reason = "pack has no file table";
    return false;
}

bool readSarc(const uint8_t* data, size_t size, std::vector<PackFile>& files, std::string& reason)
{
    files.clear();
    reason = "SARC is broken";
    static const uint8_t kMagic[8] = { 'S', 'A', 'R', 'C', 0, 0x14, 0xfe, 0xff };
    if (size < 0x20 || memcmp(data, kMagic, sizeof(kMagic)) != 0)
        return false;
    size_t fileSize = be32(data + 8);
    size_t dataOffset = be32(data + 12);
    if (fileSize < 0x20 || fileSize > size || dataOffset > fileSize)
        return false;
    if (memcmp(data + 0x14, "SFAT", 4) != 0 || be16(data + 0x18) != 0xc)
        return false;
    size_t count = be16(data + 0x1a);
    if (count > kMaxPackFiles)
        return false;
    size_t nodes = 0x20;
    size_t sfnt = nodes + count * 16;
    if (sfnt + 8 > fileSize || memcmp(data + sfnt, "SFNT", 4) != 0)
        return false;
    size_t names = sfnt + 8;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* n = data + nodes + i * 16;
        uint32_t attrs = be32(n + 4);
        size_t begin = be32(n + 8);
        size_t end = be32(n + 12);
        if (end < begin || end > fileSize - dataOffset)
            return false;
        PackFile file;
        file.offset = dataOffset + begin;
        file.size = end - begin;
        if ((attrs >> 24) == 1) {
            size_t at = names + static_cast<size_t>(attrs & 0xffffff) * 4;
            if (at >= fileSize)
                return false;
            file.name = nameAt(data, at, fileSize);
            if (file.name.empty())
                return false;
        } else {
            char text[32];
            snprintf(text, sizeof(text), "hash %08x", static_cast<unsigned>(be32(n)));
            file.name = text;
        }
        files.push_back(std::move(file));
    }
    reason.clear();
    return true;
}

const PackFile* findPackFile(const std::vector<PackFile>& files, const char* name)
{
    for (const PackFile& file : files) {
        if (file.name == name)
            return &file;
    }
    return nullptr;
}

} // namespace BiscottiWeb
