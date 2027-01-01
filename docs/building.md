# Building

## The app

You'll need devkitPPC, wut, and `ppc-zlib` from devkitPro with `DEVKITPRO` set, along with CMake,
Ninja, and Python 3. From the folder with the app's Makefile, run:

```
git submodule update --init
make
```

This fetches and builds the Biscotti engine with its baseline and DFG JITs, then builds
`BiscottiWeb.wuhb` next to the Makefile. The first build takes a long time. Copy the `.wuhb` to
`sd:/wiiu/apps/`.

| Command | What it builds |
|---|---|
| `make engine` | Only the engine |
| `make app` | Only the app, against the engine you already built |
| `make JSC_DFG=0 JSC_JIT=1` | A build with the baseline JIT and no DFG |
| `make JSC_DFG=0` | A build with no JIT |

The build doesn't pack the Internet Browser's art and sounds, and it checks that none get in. To
pack a copy for your own comparisons, set `-DBISCOTTI_WEB_PACK_NINTENDO_ASSETS=ON` when you
configure. This needs files that aren't in the public repo. Never hand out that build.

Because the app links with little of the 64 MiB code area left, the build stops if it grows past the
budget in `app.cmake`.

## The tests

These run on a Mac, and some need the engine's dependencies. The Makefile's header lists every
target along with what it takes, and any check whose files are missing reports itself as skipped.

| Command | What it does |
|---|---|
| `make unit-test` | Runs the main checks (needs curl and OpenSSL) |
| `make syntax` | Checks every source file with devkitPPC. Run `make engine` first, and set `DEPS_PREFIX` if the engine's dependencies aren't in its `build/deps-wiiu` |
| `make adblock-filter-test` | Tests the ad filter's parser, speed, and memory use (needs the engine's fetched sources) |
| `make look-real-check TITLES=<folder>` | Checks what's read from an Internet Browser title, where the folder holds `1001210a/content` |
| `make features-page-test` | Runs the feature probe in WebKit. Needs Node, with `PLAYWRIGHT_DIR` set to the folder containing `playwright-core` |
| `make book-render`, `make settings-render` and the other `-render` targets | Renders pictures of screens into `build/` |
| `make shaders` | Rebuilds `src/shaders/mii3d.h` with CafeGLSL |

Set `MII3D_CONTENT` to a copy of the Internet Browser's `content` folder to check its Mii files too.
Some of the drawing tests also need `reference/`, which isn't in the public repo, or MacPorts'
cairo.

## Test pages

The app packs these pages for checking the engine on the console. The About page's Media test pages
link opens the first one. Some write results to `log.txt`, while others you check right on screen.

| Page | What it checks |
|---|---|
| `testpages/media/index.html` | Links to the rest: video, audio, captions, HLS, full screen, and Web Audio |
| `testpages/media/videoplayer.html` | `window.wiiu.videoplayer` |
| `testpages/media/typedarray-boundary.html` | Typed arrays passing in and out of the engine |
| `testpages/media/wasm.html` | WebAssembly. Needs an engine built with `JSC_WASM=1`, plus `WEBKIT_WASM=1` and `WEBKIT_TYPED_ARRAY_LE=1` in `env.txt` |
| `testpages/features/index.html` | Which web features are there, partly there, missing, or broken |
| `testpages/js-tier/index.html` | How fast nine small scripts run |
| `testpages/input/` | Input fields, drags, and scrolling |

`testpages/gestures/`, `testpages/menus/`, and `testpages/auth/` aren't packed into the app. Serve
them from a computer instead, using `serve.py` for the last one.

### window.wiiu.videoplayer

This is the Internet Browser's own API, available on every page. `viewMode` is 1 when the video is
on the TV alone and 0 when it's on both screens, while `end()` closes the player. If the player is
closed and a video is playing, setting `viewMode` or calling `end()` opens it. When nothing is
playing, `viewMode` reads 0 and `end()` returns false. The video gets a `wiiu_videoplayer_end` event
when the player closes.

A page can also put `data-wiiu-playlist` with the same value on its videos to give the player
previous and next buttons, or set the handlers on `navigator.mediaSession`.

## The source

`main.cpp` runs the console's main thread and draws a frame on both screens. `Browser.cpp` runs the
engine's thread, handling pages, input, the keyboard, and dialogs. Most headers without a matching
`.cpp` are plain C++ with a test of the same name in `test/`.

| Files in `src/` | What they do |
|---|---|
| `Shell`, `Scene`, `Layer`, `Panes` | The bars, dialogs, and lists, arranged from the browser's layouts and drawn on the GPU |
| `Look`, `LayoutReader`, `ui/` | The Internet Browser's art, sounds, text, layouts, and the names inside them |
| `Bookmarks`, `BookmarkScreen`, `SiteIcons` | The bookmark book |
| `History`, `HistoryScreen` | The history list |
| `Settings`, `SettingsScreen`, `Parental` | Settings and Parental Controls |
| `LoginStore`, `AuthDialog.h` | Saved passwords and sign-ins requested by sites |
| `UserData` | Per-user data folders |
| `AdListDownload`, `AdBlock.h` | Ad lists |
| `FullscreenPlayer`, `VideoControls`, `CaptionOverlay`, `PlayerMenu.h` | Video playback and controls |
| `HoldMenu`, `ImageViewerScreen`, `SelectionBar`, `Dropdown` | Menus over the page |
| `ScrollMath.h`, `DoubleTap.h`, `LongPress.h`, `TiltScroll.h` | Touch and scrolling |
| `FocusFrame`, `LinkShade`, `SelectFrame`, `TouchRipple`, `PageShadow`, `LoupePane` | Marks drawn over the page |
| `Mii*` | The Mii, its book, and its tips |
| `Messages.h`, `OwnText.h`, `owntext/` | The browser's text and Biscotti Web's own, in each language |
| `Stock` | The switches that turn features on or off |

`app.cmake` holds the source flags, layouts, and code area budgets, and `content.cmake` lists what's
packed. The version lives in `src/AppInfo.h`, which is used along with `NOTICE` to fill in
`about.html` at build time.

The icon is `branding/icon.png`, with a larger version in `branding/source/`. Because there are no
boot images, the app goes straight to its loading screen.
