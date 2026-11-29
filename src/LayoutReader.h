// Reads one of the browser's layouts from the title's own files: the BFLYT and BFLAN members of
// its archive, as NativeAssets hands them out. The result is a browser_ui::Layout laid out the way
// gen_header.py writes one, its panes, materials, groups and animations in the order the names
// give, so the enums in the layout's name header index it. Plain C++, so the Mac tests run it.
//
// Everything is big-endian, as the console's files are. y comes out flipped, y down, and every
// pane gets its rest rect on the canvas, as the spec's conventions say.

#pragma once

#include "BrowserUi.h"

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace BiscottiWeb {

// An archive's members by their names in it, like blyt/AppLoading.bflyt or
// anim/AppLoading_In.bflan.
using LayoutMembers = std::map<std::string, const std::vector<uint8_t>*>;

// One layout as read, and everything its Layout points at. It can't be copied or moved, since
// layout points into it.
struct ReadLayout {
    ReadLayout() = default;
    ReadLayout(const ReadLayout&) = delete;
    ReadLayout& operator=(const ReadLayout&) = delete;

    browser_ui::Layout layout {};
    std::deque<std::string> strings;
    std::vector<browser_ui::Pane> panes;
    std::vector<browser_ui::Material> materials;
    std::vector<browser_ui::Window> windows;
    std::vector<browser_ui::Text> texts;
    std::vector<browser_ui::Group> groups;
    std::vector<int16_t> groupMembers;
    std::vector<browser_ui::Animation> animations;
    std::vector<int16_t> animationGroups;
    std::vector<browser_ui::Track> tracks;
    std::vector<browser_ui::Key> keys;
    std::vector<int16_t> patterns;
};

// The texture id for a texture's spec id, <Layout>/<Texture>, -1 for none.
int textureIdNamed(const std::string& id);

// A layout texture's size and GX2 fields from its BFLIM, into texture. False when bytes isn't a
// BFLIM the UI reads.
bool textureFromBflim(const uint8_t* bytes, size_t size, browser_ui::Texture& texture);

// Reads names' layout from its archive's members. Null with why when a file is broken, or its
// panes, materials, groups or animations aren't the ones names lists, in that order.
std::unique_ptr<ReadLayout> readLayout(const browser_ui::LayoutNames& names, const LayoutMembers& members, std::string& why);

} // namespace BiscottiWeb
