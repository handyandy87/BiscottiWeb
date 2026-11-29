// LayoutSlots.h's slots, and the two functions the name headers declare.

#include "LayoutSlots.h"

#include <deque>
#include <memory>

namespace BiscottiWeb {

namespace {

struct Slot {
    const browser_ui::LayoutNames* names;
    browser_ui::Layout layout {};
    std::unique_ptr<ReadLayout> read;
};

// Made on first use, as the headers' kLayouts are set up before main in no fixed order. A deque,
// so each slot's Layout stays where kLayout points.
std::deque<Slot>& slots()
{
    static std::deque<Slot> all;
    return all;
}

struct TextureSlots {
    browser_ui::Texture textures[browser_ui::TextureCount] {};
    std::deque<std::string> files;

    TextureSlots()
    {
        for (int id = 0; id < browser_ui::TextureCount; ++id) {
            std::string name = browser_ui::kTextureNames[id];
            size_t slash = name.find('/');
            // The skin's textures come from Skin.dat, not a layout.
            bool layout = slash != std::string::npos && name.compare(0, slash, "Skin");
            files.push_back(layout ? "layouts/" + name.substr(0, slash) + "/timg/" + name.substr(slash + 1) + ".bflim" : "");
            textures[id] = { browser_ui::kTextureNames[id], files.back().c_str(), "", "", "", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, false, false, "" };
        }
    }
};

TextureSlots& textureSlotTable()
{
    static TextureSlots table;
    return table;
}

} // namespace

std::vector<std::string> slotLayoutIds()
{
    std::vector<std::string> ids;
    for (const Slot& slot : slots())
        ids.push_back(slot.names->id);
    return ids;
}

bool fillLayoutSlots(const std::function<LayoutMembers(const std::string& id)>& files, std::string& why)
{
    std::vector<std::unique_ptr<ReadLayout>> read;
    for (const Slot& slot : slots()) {
        std::string failed;
        auto layout = readLayout(*slot.names, files(slot.names->id), failed);
        if (!layout) {
            why = std::string(slot.names->id) + ": " + failed;
            return false;
        }
        read.push_back(std::move(layout));
    }
    size_t index = 0;
    for (Slot& slot : slots()) {
        slot.read = std::move(read[index++]);
        slot.layout = slot.read->layout;
    }
    return true;
}

const char* textureSlotFile(int id)
{
    return id >= 0 && id < browser_ui::TextureCount ? textureSlotTable().textures[id].file : "";
}

bool fillTextureSlot(int id, const uint8_t* bytes, size_t size)
{
    return id >= 0 && id < browser_ui::TextureCount && textureFromBflim(bytes, size, textureSlotTable().textures[id]);
}

} // namespace BiscottiWeb

namespace browser_ui {

const Layout& layoutSlot(const LayoutNames& names)
{
    for (const BiscottiWeb::Slot& slot : BiscottiWeb::slots()) {
        if (slot.names == &names)
            return slot.layout;
    }
    BiscottiWeb::Slot& slot = BiscottiWeb::slots().emplace_back();
    slot.names = &names;
    slot.layout.name = names.name;
    return slot.layout;
}

Texture* textureSlots()
{
    return BiscottiWeb::textureSlotTable().textures;
}

} // namespace browser_ui
