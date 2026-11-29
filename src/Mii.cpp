// Mii.h through nn::act, the console's account service, and MiiImage.h.

#include "Mii.h"

#include "MiiFigure.h"
#include "MiiImage.h"

#include <algorithm>
#include <nn/act.h>

namespace BiscottiWeb {

namespace {

// The type GetMiiImageEx gives the Mii's face looking ahead for, its standard picture: 128x128,
// 32 bits, bottom row first, clear gray around the head, 65,554 bytes.
constexpr int kImageType = 0;
// Room for that twice over. The service turns down a buffer smaller than the file.
constexpr size_t kMaxImageBytes = 128 * 1024;

} // namespace

bool readMii(Image& image, MiiRead& read, Image* full)
{
    read = { };
    if (nn::act::Initialize().IsFailure()) {
        read.failed = "the account service didn't start";
        return false;
    }
    read.slot = nn::act::GetSlotNo();
    std::vector<uint8_t> bytes(kMaxImageBytes);
    size_t size = 0;
    bool got = false;
    if (read.slot <= 0 || read.slot > 12)
        read.failed = "no account";
    else {
        nn::Result result = nn::act::GetMiiImageEx(&size, bytes.data(), bytes.size(), kImageType, static_cast<nn::act::SlotNo>(read.slot));
        read.result = static_cast<NNResult>(result).value;
        read.bytes = size;
        if (result.IsFailure())
            read.failed = "no picture from the account service";
        else
            got = true;
        FFLStoreData store;
        if (got && nn::act::GetMiiEx(&store, static_cast<nn::act::SlotNo>(read.slot)).IsSuccess()) {
            const auto* bytes = reinterpret_cast<const uint8_t*>(&store.data.core);
            auto bits = miiBodyBits(bytes[0x18], bytes[0x19]);
            read.female = bits.female;
            read.favoriteColor = bits.favoriteColor;
        }
    }
    nn::act::Finalize();
    if (!got)
        return false;
    MiiPixels pixels;
    if (!decodeTga(bytes.data(), std::min(size, bytes.size()), pixels)) {
        read.failed = "a picture that isn't a TGA this reads";
        return false;
    }
    if (full) {
        MiiPixels whole = pixels;
        bleedEdges(whole);
        full->width = whole.width;
        full->height = whole.height;
        full->rgba = std::move(whole.rgba);
        full->serial = newImageSerial();
    }
    pixels = shrinkPixels(pixels, miiKeptSide(), miiKeptSide() * pixels.height / pixels.width);
    bleedEdges(pixels);
    image.width = pixels.width;
    image.height = pixels.height;
    image.rgba = std::move(pixels.rgba);
    image.serial = newImageSerial();
    return true;
}

} // namespace BiscottiWeb
