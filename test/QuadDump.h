// Writes quads to DIR/FILE, one line each, for the Mac renderers in test/tools to draw, and
// any text image they use beside it as raw RGBA.

#pragma once

#include "PaneBlend.h"
#include "Scene.h"

#include <cstdint>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace BiscottiWeb {

inline bool writeQuads(const std::string& dir, const std::string& file, const std::vector<Quad>& quads)
{
    FILE* out = fopen((dir + "/" + file).c_str(), "w");
    if (!out) {
        perror(dir.c_str());
        return false;
    }
    std::set<uint32_t> written;
    for (const Quad& quad : quads) {
        const browser_ui::Material* material = quad.material;
        BlendKind kind = material ? blendKind(material->blend.used, material->blend.op == browser_ui::BlendOp::Add, material->blend.source,
                                        material->blend.destination)
                                  : BlendKind::Over;
        std::string source = "-";
        if (quad.texture >= 0 && quad.texture < browser_ui::TextureCount)
            source = browser_ui::kTextures[quad.texture].file;
        else if (quad.image) {
            const Image& image = *quad.image;
            source = "image" + std::to_string(image.serial) + "_" + std::to_string(image.width) + "x" + std::to_string(image.height)
                + (image.premultiplied ? "p" : "s") + ".rgba";
            if (written.insert(image.serial).second) {
                if (FILE* raw = fopen((dir + "/" + source).c_str(), "wb")) {
                    fwrite(image.rgba.data(), 1, image.rgba.size(), raw);
                    fclose(raw);
                }
            }
        }
        int compare = material ? static_cast<int>(material->alphaCompare) : static_cast<int>(browser_ui::Compare::Always);
        fprintf(out, "%s %d %d %.4f %d %d %d", source.c_str(), static_cast<int>(kind), compare, material ? material->alphaRef : 0.0f,
            static_cast<int>(quad.wrapU), static_cast<int>(quad.wrapV), quad.linear ? 1 : 0);
        for (int corner = 0; corner < 4; ++corner) {
            fprintf(out, " %.3f %.3f %.5f %.5f", quad.x[corner], quad.y[corner], quad.u[corner], quad.v[corner]);
            for (float channel : quad.color[corner])
                fprintf(out, " %.4f", channel);
        }
        for (float channel : quad.black)
            fprintf(out, " %.4f", channel);
        for (float channel : quad.white)
            fprintf(out, " %.4f", channel);
        // The material's name, then the projected and warp maps with the projected map's wrap and
        // the warp's scale.
        fprintf(out, " %s", material ? material->name : "-");
        for (int map : { quad.projected, quad.warp })
            fprintf(out, " %s", map >= 0 && map < browser_ui::TextureCount ? browser_ui::kTextures[map].file : "-");
        // Then the stage count, whether it adds, and the pattern's width in pixels, 0 for none.
        fprintf(out, " %d %d %.4f %.4f %d %d %.1f", static_cast<int>(quad.projectedWrapU), static_cast<int>(quad.projectedWrapV), quad.warpScaleU,
            quad.warpScaleV, quad.projectedStages, quad.projectedAdd ? 1 : 0, quad.projectedPattern ? quad.projectedTile : 0.0f);
        // Then the pattern's matrix, whether the projected map is a second map, its color and alpha
        // combines, and its u2, v2 at each corner.
        for (float value : quad.projectedMatrix)
            fprintf(out, " %.5f", value);
        fprintf(out, " %d %d %d", quad.secondCoords ? 1 : 0, static_cast<int>(quad.second.color), static_cast<int>(quad.second.alpha));
        for (int corner = 0; corner < 4; ++corner)
            fprintf(out, " %.5f %.5f", quad.u2[corner], quad.v2[corner]);
        fprintf(out, "\n");
    }
    fclose(out);
    return true;
}

inline bool dumpQuads(const std::string& dir, const std::vector<Quad>& quads)
{
    return writeQuads(dir, "quads.txt", quads);
}

} // namespace BiscottiWeb
