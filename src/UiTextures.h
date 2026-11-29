// The textures Biscotti Web's layouts draw with, by browser_ui id: every material's maps and the
// ones the pattern animations swap in. Plain C++, so the Mac check asks the loader for the same
// list.

#pragma once

#include "BrowserUi.h"

#include <cstddef>
#include <string>
#include <vector>

namespace BiscottiWeb {

// Each id once, in id order, with extra's added.
inline std::vector<int> layoutTextures(const browser_ui::Layout* const* layouts, size_t count, const std::vector<int>& extra)
{
    std::vector<bool> wanted(browser_ui::TextureCount);
    auto want = [&](int id) {
        if (id >= 0 && id < browser_ui::TextureCount)
            wanted[id] = true;
    };
    for (size_t index = 0; index < count; ++index) {
        const auto& layout = *layouts[index];
        for (int material = 0; material < layout.materialCount; ++material) {
            for (int map = 0; map < layout.materials[material].mapCount; ++map)
                want(layout.materials[material].maps[map].texture);
        }
        for (int animation = 0; animation < layout.animationCount; ++animation) {
            const auto& info = layout.animations[animation];
            for (int pattern = 0; pattern < info.patternCount; ++pattern)
                want(layout.patterns[info.firstPattern + pattern]);
        }
    }
    for (int id : extra)
        want(id);
    std::vector<int> ids;
    for (int id = 0; id < browser_ui::TextureCount; ++id) {
        if (wanted[id])
            ids.push_back(id);
    }
    return ids;
}

// The ids' kit names, layouts/<Layout>/timg/<Texture>.bflim, as the loader takes them.
inline std::vector<std::string> textureFiles(const std::vector<int>& ids)
{
    std::vector<std::string> files;
    for (int id : ids)
        files.push_back(browser_ui::kTextures[id].file);
    return files;
}

} // namespace BiscottiWeb
