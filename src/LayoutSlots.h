// The layouts and textures the name headers in ui/ stand for. Each header's kLayout and the
// shared kTextures are slots here, empty but for their names until the start fills them from the
// browser title's own files.

#pragma once

#include "LayoutReader.h"

#include <functional>
#include <string>
#include <vector>

namespace BiscottiWeb {

// The ids of every layout whose name header is in the app, in the order their slots were made.
std::vector<std::string> slotLayoutIds();

// Reads every slot's layout from files, which hands out a layout's archive members by its id. On
// the first that doesn't read, false with why naming it, and no slot is filled.
bool fillLayoutSlots(const std::function<LayoutMembers(const std::string& id)>& files, std::string& why);

// The kit name a layout texture's slot has, layouts/<Layout>/timg/<Texture>.bflim, empty for one
// that isn't a layout's.
const char* textureSlotFile(int id);

// Fills a texture's slot from its BFLIM. False when bytes isn't one, and the slot stays 0 by 0.
bool fillTextureSlot(int id, const uint8_t* bytes, size_t size);

} // namespace BiscottiWeb
