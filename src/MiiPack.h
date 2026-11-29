// The browser's .oma packs: one zlib stream that inflates to the files laid end to end, then a
// table of them. Plain C++, so the Mac tests run it.
//
// The table is the last thing in the inflated bytes, all big endian:
//   u32 count
//   count x { u32 name length with its NUL, u32 name offset, u32 data offset, u32 size }
//   the names, NUL ended, running to the very end
// Name offsets count from the first name, data offsets from the start. A pack that inflates to a
// SARC instead is read through its SFAT and SFNT.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace BiscottiWeb {

// What a pack may inflate to. The browser's preload.oma is about 11 MiB.
constexpr size_t kMaxPackInflated = 64u << 20;
constexpr size_t kMaxPackFiles = 4096;

struct PackFile {
    std::string name;
    size_t offset { 0 };
    size_t size { 0 };
};

// Inflates a whole zlib stream into out, refusing anything that would pass cap. False with a
// reason for a broken, cut short or oversized stream.
bool inflatePack(const uint8_t* data, size_t size, size_t cap, std::vector<uint8_t>& out, std::string& reason);

// The files in an inflated pack, each one checked to sit inside it. False with a reason when
// there's no table or anything in it points outside.
bool readPackTable(const uint8_t* data, size_t size, std::vector<PackFile>& files, std::string& reason);

// The SARC at the start of data, read through its SFAT and SFNT. A node without a name gets
// "hash XXXXXXXX".
bool readSarc(const uint8_t* data, size_t size, std::vector<PackFile>& files, std::string& reason);

const PackFile* findPackFile(const std::vector<PackFile>&, const char* name);

} // namespace BiscottiWeb
