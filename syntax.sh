# Check each app source with devkitPPC and the headers built by make engine.
# DEVKITPRO defaults to /opt/devkitpro and DEPS_PREFIX to the engine's build/deps-wiiu.
set -e
cd "$(dirname "$0")"
DEVKITPRO=${DEVKITPRO:-/opt/devkitpro}
CXX="$DEVKITPRO/devkitPPC/bin/powerpc-eabi-g++"
ENGINE=${BISCOTTI:-../../webkit}
PORT=$ENGINE/port/Source/WebKitLegacy/wiiu
DEPS=${DEPS_PREFIX:-$ENGINE/build/deps-wiiu}
[ -x "$CXX" ] || { echo "no $CXX"; exit 1; }
WORK=$(mktemp -d "${TMPDIR:-/tmp}/biscottiweb-syntax.XXXXXX")
trap 'rm -rf "$WORK"' EXIT
UI=$WORK/ui
mkdir -p "$UI"
LAYOUTS=$(awk '/^set\(UI_LAYOUTS/{on=1} on{print} on&&/\)/{exit}' app.cmake | sed 's/set(UI_LAYOUTS//; s/)//')
{
    echo "#pragma once"
    for layout in $LAYOUTS; do echo "#include \"$layout.h\""; done
    echo "namespace BiscottiWeb {"
    echo "inline const browser_ui::Layout* const kPackagedLayouts[] = {"
    for layout in $LAYOUTS; do echo "    &browser_ui::${layout}::kLayout,"; done
    echo "};"
    echo "}"
} >"$UI/LayoutList.h"
VERSION=$(sed -n 's/^WEBAPP_VERSION("v\([0-9.]*\)");$/\1/p' src/AppInfo.h)
[ -n "$VERSION" ] || { echo 'no version in src/AppInfo.h'; exit 1; }
set -- -std=gnu++20 -mcpu=750 -meabi -mhard-float -ffunction-sections -fdata-sections \
    -O0 -Wall -Wextra -Werror -D__WIIU__ -D__WUT__ \
    '-DAPP_NAME="BiscottiWeb"' '-DAPP_TITLE="Biscotti Web"' '-DAPP_FOLDER="biscottiweb"' \
    "-DBISCOTTI_WEB_VERSION=\"$VERSION\"" '-DBISCOTTI_WEB_COMMIT="syntax"' \
    -isystem "$DEVKITPRO/wut/include" -isystem "$DEVKITPRO/wut/usr/include" \
    -isystem "$DEVKITPRO/portlibs/ppc/include" -isystem "$DEVKITPRO/portlibs/wiiu/include" \
    -isystem "$DEPS/include" -isystem "$DEPS/include/cairo" -isystem "$DEPS/include/freetype2" \
    -Isrc -Isrc/ui -I"${WIIU:-..}/common/last-game" -I"$UI" -I"$PORT" -I"$ENGINE/present" -I"$ENGINE/webtest" -I"$ENGINE/media" \
    -I"$ENGINE/deps/compat"
failed=0
for file in src/*.cpp; do
    if "$CXX" "$@" -fsyntax-only "$file" 2>"$WORK/err"; then
        echo "ok   $file"
    else
        echo "FAIL $file"
        grep -E "error" "$WORK/err" | head -20
        failed=1
    fi
done
exit $failed
