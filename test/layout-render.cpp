// Poses one packaged layout at rest and writes its quads to OUT/quads.txt for
// test/tools/settings-render.py to draw, with its root at the canvas center.
//   layout-render OUT LAYOUT [ANIMATION [FRAME]]
// With an animation named, the layout is posed at that frame (the last when none is given).
// PATTERN=1 reads pattern maps, as the select frame and the player's spinner ask for.

#include "QuadDump.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace BiscottiWeb;

int main(int argc, char** argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: layout-render OUT LAYOUT\n");
        return 2;
    }
    const browser_ui::Layout* layout = findLayout(argv[2]);
    if (!layout) {
        fprintf(stderr, "no layout %s\n", argv[2]);
        return 1;
    }
    Scene scene(*layout);
    const char* pattern = getenv("PATTERN");
    scene.setPatternMaps(pattern && !strcmp(pattern, "1"));
    if (argc > 3) {
        int found = -1;
        for (int a = 0; a < layout->animationCount; ++a) {
            if (!std::strcmp(layout->animations[a].name, argv[3]))
                found = a;
        }
        if (found < 0) {
            fprintf(stderr, "no animation %s\n", argv[3]);
            return 1;
        }
        scene.animate(found, argc > 4 ? static_cast<float>(atof(argv[4])) : -1);
    }
    std::vector<Quad> quads;
    scene.emit(quads, layout->width / 2, layout->height / 2);
    if (!dumpQuads(argv[1], quads))
        return 1;
    printf("layout-render: %zu quads in %s/quads.txt\n", quads.size(), argv[1]);
    return 0;
}
