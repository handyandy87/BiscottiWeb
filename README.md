# Biscotti Web

Biscotti Web is a web browser for the Wii U. It looks and works like the console's own Internet
Browser, but runs on a web engine more than a decade newer.

![The BBC home page on the GamePad, with the address bar on top and the toolbar below](docs/screenshots/page.jpg)

## What it does

- Runs on [Biscotti](https://github.com/handyandy87/Biscotti), a port of modern WebKit to the Wii U.
  It's WebKitGTK 2.50.4 from December 2025, where the console's browser is on WebKit 536 from the
  early 2010s. That brings:
  - **Faster JavaScript:** a baseline JIT, an optimizing DFG JIT and a regular expression JIT turn a
    page's script into PowerPC code while it runs.
  - **Modern JavaScript:** modules, `async` and `await`, and newer additions like iterator helpers
    and the `Set` methods.
  - **Modern CSS:** grid, flexbox, variables, nesting, container queries, `:has()` and cascade
    layers.
  - **Graphics and fonts:** pages composited on the console's GPU, WebP images, and WOFF2 and
    variable fonts.
  - **Network:** HTTP/2, TLS 1.3, Brotli and WebSockets.
  - **Video and sound:** Media Source Extensions for streaming sites, Web Audio, and H.264 through
    the console's own video decoder.
  - **Web apps:** IndexedDB, local storage, web workers, `fetch` and Web Crypto.
- Opens up to six tabs, and keeps bookmarks and history.
- Plays video in the page or full screen, with captions.
- Saves passwords, blocks ads, and works with a proxy.
- Keeps each Wii U user's data separate.
- Works with the GamePad, a Wii Remote, or a Pro Controller.

WebAssembly, WebGL, service workers and DRM video aren't supported.

## What you need

- A Wii U running Aroma
- A network connection
- The console's Internet Browser, still installed. Biscotti Web gets its look from there.

## Install

1. Download `BiscottiWeb.wuhb` from this repo's Releases.
2. Copy it to `sd:/wiiu/apps/`.
3. Open Biscotti Web from the Wii U Menu. The first start takes longer than later ones.

With the optional BiscottiCompanion plugin, the search button suggests the game you just
closed. It saves the name on the SD card, [shared by all users](docs/files.md).

## Controls

| Button | What it does |
|---|---|
| A | Opens the link or field in the frame |
| B | Goes back. Hold it to close the tab |
| D-pad | Moves between links |
| Left / right stick | Scrolls / zooms |
| L / R | Goes back / forward |
| ZL / ZR | Switches tabs |
| X | Closes or opens the curtain on the TV |
| Y | Opens your bookmarks. Press + there for your history |

## If something goes wrong

- The log is at `sd:/wiiu/biscottiweb/log.txt`. Read through it before you post it.
- Reset Save Data in Settings clears your data. To start over, close the app and delete
  `sd:/wiiu/biscottiweb/`.
- Never share `logins.bin`, `settings.txt`, `tabs.txt` or the `data` folder. They can hold your
  sign-ins.

## More

- [Every feature and button](docs/using.md)
- [Files and resetting](docs/files.md)
- [Switches](docs/settings.md)
- [The log](docs/log.md)
- [Building](docs/building.md)

## Credits

| Project | By | What it's used for |
|---|---|---|
| [webkitty](https://github.com/jacadcaps/webkitty) | jacadcaps | The WebKit port the engine is built from |
| [WebKit](https://github.com/WebKit/WebKit) | The WebKit project | The web engine under webkitty |
| [moonlight-wiiu](https://github.com/GaryOderNichts/moonlight-wiiu) | GaryOderNichts | The H.264 video decoding code |
| [Moonlight Embedded](https://github.com/moonlight-stream/moonlight-embedded) | Iwan Timmer and the Moonlight project | What moonlight-wiiu is a port of |
| [FFmpeg](https://github.com/FFmpeg/FFmpeg) | The FFmpeg project | Reading media files and decoding sound |
| [ABPFilterParser](https://github.com/brave-experiments/ad-block) | Brian R. Bondy | The ad filter |
| [EasyList and EasyPrivacy](https://github.com/easylist/easylist) | The EasyList authors | The lists Block Ads downloads |
| [curl](https://github.com/curl/curl) | Daniel Stenberg and contributors | Network requests |
| [OpenSSL](https://github.com/openssl/openssl) | The OpenSSL Project | Secure connections |
| [wut](https://github.com/devkitPro/wut) | devkitPro and the wut authors | The Wii U toolkit the app is built with |
| [CafeGLSL](https://github.com/Exzap/CafeGLSL) | Exzap | Compiling the shaders when the app is built |
| [Aroma](https://github.com/wiiu-env/Aroma) | wiiu-env | The homebrew environment the app runs in |

`NOTICE` has the rest, with versions and licenses.

## Built with AI assistance

The code and docs here were done with AI help. That doesn't mean I did nothing and let it
vibecode the whole thing unchecked. I directed, reviewed and tested everything in here. This
wasn't thrown together without planning, thought or care.

If you'd rather not run software built that way, that's fair. I'd sooner you knew before you
install anything.

## License

GPL-3.0, in `LICENSE`. `NOTICE` lists the third-party parts, FFmpeg and GaryOderNichts'
moonlight-wiiu decoder code among them, with their licenses and source.
