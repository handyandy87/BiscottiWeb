// The console browser's look for Biscotti Web: its layout textures, button sounds, form and media control
// art, user style sheet, error page, bookmark globe and speaker picture, read once at start through
// present/NativeAssets from the browser title on the console, from the app's packed folder, or both.
// What neither has falls back to plain: flat quads, silence, the engine's own controls, the built-in
// error page, no globe. Plain C++, so the Mac tests run it over fake files.

#pragma once

#include "NativeAssets.h"
#include "SiteIcons.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace BiscottiWeb {

// BISCOTTI_WEB_NATIVE_ASSETS as a source: title, packed or auto. Unset, empty or anything else is
// auto, and known is false for anything else.
Present::AssetSource lookSource(const char* value, bool& known);
const char* lookSourceName(Present::AssetSource);

struct LookRequest {
    Present::AssetSource source { Present::AssetSource::Auto };
    // The textures Biscotti Web draws with, by their kit names,
    // layouts/<Layout>/timg/<Texture>.bflim. Empty leaves the missing ones for checkTextures.
    std::vector<std::string> textures;
    // The layouts to read the files and every texture of, by <Layout>.
    std::vector<std::string> layouts;
    // The sound events it plays.
    std::vector<std::string> sounds;
    // The bitmap fonts to read, by their names in the pack.
    std::vector<std::string> fonts;
    // The message packs to read, by name, like US_English.
    std::vector<std::string> messagePacks;
    std::function<void(const std::string&)> log;
    // Microseconds from any fixed point, for the loader. steady_clock without it.
    std::function<uint64_t()> clock;
};

class Look {
public:
    Look(Present::AssetFiles& title, Present::AssetFiles& packed);

    // Reads everything once. Never fails: what isn't there reads as missing, and gets a log line
    // saying what draws or plays in its place.
    void load(const LookRequest&);
    // Before load: the title cache's bytes as freshCache() gave them before, empty for none, which
    // turns the cache on for that load.
    void useCache(std::vector<uint8_t> bytes) { m_assets.useCache(std::move(bytes)); }
    // After load: a new cache to save, empty when there's nothing to save.
    const std::vector<uint8_t>& freshCache() const { return m_assets.freshCache(); }
    bool fromCache() const { return m_assets.fromCache(); }

    // A texture by its kit name, null when neither source had it. Quads that use it draw flat.
    const Present::Asset* texture(const std::string& file) const;
    // A sound's samples, null for silence.
    const Present::Asset* sound(const std::string& event) const;
    // Skin.dat's bytes from folder/Skin.dat when that reads, else the loader's. Empty when neither
    // has it, and the engine draws its own controls. from says where they came from.
    std::vector<uint8_t> skin(const std::string& folder, std::string& from) const;
    // UserCss.dat's data: URL, trimmed, from folder/UserCss.dat when that reads, else the loader's.
    // Empty when neither has one that's a data: URL. from says where it came from, or why none.
    std::string userCss(const std::string& folder, std::string& from) const;
    // error.html's text with its %s blanks, empty for the built-in page.
    std::string errorTemplate() const;
    // The bookmark globe, PNG or BFLIM, null when missing.
    const Present::Asset* favicon() const;
    // A bitmap font's BFFNT bytes by its name in the pack, like font/barimonoM.bffnt, null when missing.
    const Present::Asset* font(const std::string& name) const;
    // A message pack's MSBT bytes by its name, like US_English, null when missing.
    const Present::Asset* messagePack(const std::string& name) const;
    // AudioOnly.gtx, null when missing.
    const Present::Asset* audioOnly() const;
    // The files of each layout asked for, by <Layout>, then by name in its archive, like
    // blyt/AppLoading.bflyt. A layout neither source had isn't in it.
    std::map<std::string, std::map<std::string, const std::vector<uint8_t>*>> layoutFiles() const;
    // Counts and logs the textures in files that neither source had, as load does for the request's.
    void checkTextures(const std::vector<std::string>& files);

    const Present::NativeAssets& assets() const { return m_assets; }
    // The textures asked for that neither source had.
    size_t missingTextures() const { return m_missingTextures; }
    size_t missingSounds() const { return m_missingSounds; }

private:
    void line(const char* format, ...) __attribute__((format(printf, 2, 3)));

    Present::NativeAssets m_assets;
    std::function<void(const std::string&)> m_log;
    size_t m_missingTextures { 0 };
    size_t m_missingSounds { 0 };
};

// The layout folders the texture names are in, sorted, each once.
std::vector<std::string> textureLayouts(const std::vector<std::string>& textures);

// A BFLIM as 32-bit premultiplied ARGB, for the globe. RGBA8 and BC1, linear or 1D tiled; false for
// anything else, or an image that runs past the bytes.
bool bflimIcon(const uint8_t* bytes, size_t size, SiteIcon&);

} // namespace BiscottiWeb
