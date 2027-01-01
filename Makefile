# Biscotti Web on the Biscotti engine in BISCOTTI. The build rules are the web app template's, in
# $(WIIU)/mk/webapp.mk, with app.cmake and content.cmake here:
#   make              the engine with the baseline JIT and the DFG in, then BiscottiWeb.wuhb
#   make app          the wuhb alone, against the engine as it stands
#   make JSC_DFG=0 JSC_JIT=1  the baseline JIT only, in build-jit/
#   make JSC_DFG=0    neither JIT, in build-nojit/
#   make unit-test  Mac checks of settings, saved logins, proxies, ad lists and downloads,
#                   input, scrolling, history, bookmarks, tabs, dialogs and player state,
#                   screenshots, fonts, text, layout, animation, native assets and sound,
#                   the About and start pages, and the 3D Mii. curl-config supplies the OpenSSL
#                   headers and libraries for the saved-login checks.
#   make user-file-aside-test  check how unread user files are saved.
#   make shaders  compile the 3D Mii's GLSL into src/shaders/mii3d.h with CafeGLSL
#   make syntax  check each source with devkitPPC and the CMake build's defines
#   make mii3d-test  check the Mii's pack, BFRES, skeleton, mesh and posing against Python
#                   fixtures, and draw the open book using the vendor models
#   make look-real-check TITLES=dir  check the artwork, sounds and files in a browser title
#                   and a packed copy. PACKED=dir selects a build's content folder.
#   make adblock-filter-test  check the engine's parser and measure its time and heap
#                   on generated lists. LISTS=dir adds EasyList and EasyPrivacy.
#   make settings-render  draw Settings into build/settings-render/settings.png.
#                   PRESS=thumb holds a button down.
#   make text-pane-check  draw multiline panes and verify baselines against the spec
#   make state-anims-check  play shell animations and write build/state-anims/table.txt
#   make viewer-render  draw the Image Preview toolbar into build/viewer-render/
#   make media-render  draw and check the full-screen player's bar in build/media-render/
#   make settings-nav-check  check D-pad navigation through Settings with MacPorts' cairo
#   make top-bar-hit-test  check touches below the top bar's 32 pixels with MacPorts' cairo
#   make draw-cost-test  count drawn text and reused quads with MacPorts' cairo
#   make player-cost-test  count allocations in an idle full-screen player frame
#   make tv-curtain-test  check the TV curtain through repeated opens and closes
#   make layout-reader-test  read every packaged layout and check it against the spec
#   make layout-titles-check TITLES="<dirs>"  check layouts from browser titles
#   make layout-names-check  compare src/ui/ name headers against gen_header.py --names
#   make features-page-test  the feature probe in headless WebKit
#   make js-tier-page-test  the JS tier page's kernels and runner in macOS JavaScriptCore
#   make history-render  the History list in build/history-render/history.png
#   make sweep-render  the Mii's tips, loupe and touch ripple in build/sweep-render/
#   make captions-render  the inline and full-screen captions in build/captions-render/
#   make dialog-render  the sign-in, Page Information and save-login dialogs on the Mac
#   make dialog-motion-test  the dialog panel's rotation and height against its animation tracks
#   make page-fade-test  the Desk fade on the Mac and a strip of Back's two fades
#   make book-touch-check  the bookmark book's touch areas against its drawing
#   make book-motion-test  the bookmark book's Add, Delete and Sort motions
#   make book-render  the bookmark book in build/book-render/book.png
#   make mii-render  a stand-in Mii and its book in build/mii-render/mii.png
#   make layout-render  one packaged layout in build/layout-render/layout.png
#   make manual-render  the manual toolbar, contents and TV guide on the Mac
#   make page-check   see webapp.mk
# The Mac tests need no engine build or devkitPPC.

TARGET	:=	BiscottiWeb
COMMON	:=	last-game
# The name on the Wii U Menu.
TITLE	:=	Biscotti Web
AUTHOR	:=	handyandy87
FFMPEG_SET	:=	tier2

# The submodule in biscotti/ pins this engine release.
BISCOTTI_URL	:=	https://github.com/handyandy87/Biscotti.git
BISCOTTI_TAG	:=	v0.2.4

# The release runs syntax.sh after the engine builds its headers.
SYNTAX_NEEDS_ENGINE := 1

# Extra files for the build, tests and documentation.
EXPORT_FILES	:=	start.html manual.html about.html imageshare.html make-about.py check-content.py testpages syntax.sh branding docs test tools

# WIIU is the folder that holds mk/, and BISCOTTI the engine's.
TOPDIR	?=	$(CURDIR)
WIIU	:=	$(TOPDIR)
BISCOTTI	:=	$(TOPDIR)/biscotti

TESTS	:=	syntax features-page-test js-tier-page-test unit-test user-file-aside-test adblock-filter-test \
	dialog-render settings-render history-render sweep-render captions-render text-pane-check \
	dialog-motion-test state-anims-check page-fade-test book-touch-check book-motion-test \
	tv-curtain-test layout-reader-test layout-titles-check layout-names-check book-render \
	mii-render layout-render viewer-render manual-render media-render settings-nav-check \
	top-bar-hit-test draw-cost-test player-cost-test look-real-check mii3d-test shaders

.PHONY: $(TESTS)

# The local targets can run without exporting DEVKITPRO.
ifneq ($(filter-out $(TESTS),$(or $(MAKECMDGOALS),all)),)
include $(WIIU)/mk/webapp.mk
endif

ENGINE := $(BISCOTTI)
MEDIA := $(BISCOTTI)/media
PRESENT := $(BISCOTTI)/present
REFERENCE := $(WIIU)/../reference
VENDOR := $(REFERENCE)/browser-ui/vendor
LAYOUT_SPEC := $(wildcard $(REFERENCE)/browser-ui/spec/index.json)
DIGIT_FONTS := $(wildcard $(VENDOR)/fonts/initial_086000.bffnt $(VENDOR)/fonts/initial_09a000.bffnt)
# The native assets loader, plain C++ over zlib.
LOADER := $(PRESENT)/NativeAssets.cpp $(PRESENT)/AssetPack.cpp $(PRESENT)/SoundArchive.cpp

# The console's half, checked without linking it. Nothing runs.
syntax:
	WIIU="$(WIIU)" BISCOTTI="$(BISCOTTI)" sh syntax.sh

# The features page in a headless WebKit. Needs PLAYWRIGHT_DIR (playwright-core with its WebKit
# build);
# not part of unit-test.
features-page-test:
	@: "$${PLAYWRIGHT_DIR:?set PLAYWRIGHT_DIR to the folder holding node_modules/playwright-core}"
	node test/features-page-test.mjs

# The js-tier page's kernels and runner through macOS's own jsc, interpreter only and with its JITs.
# Mac only, not part of unit-test.
JSC_HELPER := /System/Library/Frameworks/JavaScriptCore.framework/Versions/A/Helpers/jsc
js-tier-page-test:
	$(JSC_HELPER) --useJIT=false testpages/js-tier/kernels.js testpages/js-tier/run.js test/js-tier-test.js
	$(JSC_HELPER) testpages/js-tier/kernels.js testpages/js-tier/run.js test/js-tier-test.js

user-file-aside-test:
	mkdir -p build
	$(CXX) -std=c++20 -Wall -Wextra -O1 -Isrc -I$(PRESENT) -I$(BISCOTTI)/deps/compat -include test/fakes/card-rename.h \
		src/UserFileAside.cpp src/Bookmarks.cpp src/History.cpp src/Settings.cpp src/Stock.cpp test/user-file-aside-test.cpp -o build/user-file-aside-test
	build/user-file-aside-test

unit-test: mii3d-test layout-reader-test layout-names-check user-file-aside-test
	mkdir -p build
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) src/Stock.cpp test/stock-test.cpp -o build/stock-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) src/MiiImage.cpp test/mii-image-test.cpp -o build/mii-image-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -I$(BISCOTTI)/deps/compat src/UserFileAside.cpp src/Settings.cpp test/settings-test.cpp -o build/settings-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/adblock-test.cpp -Isrc -I$(PRESENT) -o build/adblock-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -pthread -Isrc -I$(PRESENT) -I$(MEDIA) $$(curl-config --cflags) test/adlist-download-test.cpp src/AdListDownload.cpp \
		$(MEDIA)/CurlFetcher.cpp $$(curl-config --libs) -o build/adlist-download-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -I$(BISCOTTI)/deps/compat -include test/fakes/card-stat.h $$(curl-config --cflags) src/LoginStore.cpp test/login-store-test.cpp \
		$$(curl-config --libs) -lcrypto -o build/login-store-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -I$(BISCOTTI)/deps/compat $$(curl-config --cflags) src/LoginStore.cpp src/UserFileAside.cpp src/Settings.cpp \
		test/proxy-password-test.cpp $$(curl-config --libs) -lcrypto -o build/proxy-password-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/scroll-math-test.cpp -o build/scroll-math-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/player-policy-test.cpp -o build/player-policy-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -Isrc -I$(PRESENT) -I$(BISCOTTI)/port/Source/WebKitLegacy/wiiu -I$(BISCOTTI)/media $(BISCOTTI)/media/Hls.cpp test/player-menu-test.cpp -o build/player-menu-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -Isrc -I$(PRESENT) -I$(BISCOTTI)/port/Source/WebKitLegacy/wiiu test/player-transport-test.cpp -o build/player-transport-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/tab-rules-test.cpp -o build/tab-rules-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/window-close-test.cpp -o build/window-close-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/popup-rules-test.cpp -o build/popup-rules-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/file-types-test.cpp -o build/file-types-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -I$(BISCOTTI)/port/Source/WebKitLegacy/wiiu test/page-video-mode-test.cpp -o build/page-video-mode-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/media-review-test.cpp -o build/media-review-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/script-limit-test.cpp -o build/script-limit-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/env-defaults-test.cpp -o build/env-defaults-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/env-integer-test.cpp -o build/env-integer-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/page-profile-test.cpp -o build/page-profile-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/run-marker-test.cpp -o build/run-marker-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/idle-frames-test.cpp -o build/idle-frames-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -Isrc -I$(PRESENT) test/idle-clock-test.cpp -o build/idle-clock-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/start-history-test.cpp -o build/start-history-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/test-pages-test.cpp -o build/test-pages-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(BISCOTTI)/port/Source/WebKitLegacy/wiiu test/load-watch-test.cpp -o build/load-watch-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/field-focus-test.cpp -o build/field-focus-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/page-drag-test.cpp -o build/page-drag-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/keyboard-tap-test.cpp -o build/keyboard-tap-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) src/SiteIcons.cpp test/site-icons-test.cpp -o build/site-icons-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/auth-dialog-test.cpp -o build/auth-dialog-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/dialog-form-test.cpp -o build/dialog-form-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/dialog-kinds-test.cpp -o build/dialog-kinds-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(WIIU)/common/last-game test/last-game-test.cpp -o build/last-game-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/suspended-balloon-test.cpp -o build/suspended-balloon-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -pthread -I$(PRESENT) test/search-suggest-test.cpp -o build/search-suggest-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/ripple-test.cpp -o build/ripple-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/load-screen-test.cpp -o build/load-screen-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/start-stages-test.cpp -o build/start-stages-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/hold-menu-test.cpp -o build/hold-menu-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/dropdown-test.cpp -o build/dropdown-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/image-viewer-test.cpp -o build/image-viewer-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/focus-frame-test.cpp -o build/focus-frame-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/page-shadow-test.cpp -o build/page-shadow-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/manual-model-test.cpp -o build/manual-model-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/state-motion-test.cpp -o build/state-motion-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/mii-motion-test.cpp -o build/mii-motion-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/pointer-frame-test.cpp -o build/pointer-frame-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 src/Stock.cpp test/curtain-show-test.cpp -o build/curtain-show-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/curtain-trace-test.cpp -o build/curtain-trace-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/field-caret-test.cpp -o build/field-caret-test
ifneq ($(LAYOUT_SPEC),)
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/ui UniversalPanes > /dev/null
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Ibuild/ui test/pane-blend-test.cpp -o build/pane-blend-test
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/ui BtnCheck_01 > /dev/null
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Ibuild/ui test/layout-names-test.cpp -o build/layout-names-test
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/ui BtnBasic_00 BtnCornerLB Title_00 Config InlineInputOverlay BtnHelp ToolbarMv LoadingIcon AppLoading BtnTabAdd Curtain Effect SelectFrameDrc > /dev/null
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Ibuild/ui test/text-shadow-test.cpp -o build/text-shadow-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Ibuild/ui test/projected-maps-test.cpp -o build/projected-maps-test
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/ui BookmarkPanel_01 DText2Btn DTextUpload StartPage WdwText2Line > /dev/null
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Ibuild/ui test/text-block-test.cpp -o build/text-block-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -Isrc -Ibuild/ui test/start-digits-test.cpp -o build/start-digits-test
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/ui MiiTipsDrc Loupe LoupeFrame LoupeRailDrc LoupeRailTv TouchEffectSDrc TouchEffectSTv > /dev/null
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Ibuild/ui test/mii-tips-test.cpp -o build/mii-tips-test
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/ui BookCover BtnDialog_00 DTextBtn > /dev/null
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Ibuild/ui test/pane-transform-test.cpp -o build/pane-transform-test
	build/layout-names-test
	build/mii-tips-test
	build/pane-blend-test
	build/pane-transform-test
	build/projected-maps-test
	build/start-digits-test
	build/text-block-test
	build/text-shadow-test
else
	@echo "unit-test: browser layout spec missing, layout checks skipped"
endif
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/inline-edit-test.cpp -o build/inline-edit-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/double-tap-test.cpp -o build/double-tap-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/book-turn-test.cpp -o build/book-turn-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/start-page-zoom-test.cpp -o build/start-page-zoom-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/start-page-fit-test.cpp -o build/start-page-fit-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/start-page-sounds-test.cpp -o build/start-page-sounds-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -Isrc -I$(PRESENT) test/start-clock-test.cpp -o build/start-clock-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/text-selection-test.cpp -o build/text-selection-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/saved-tabs-test.cpp -o build/saved-tabs-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/bookmark-address-test.cpp -o build/bookmark-address-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/question-queue-test.cpp -o build/question-queue-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/proxy-input-test.cpp -o build/proxy-input-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(MEDIA) test/proxy-choice-test.cpp -o build/proxy-choice-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/memory-ask-test.cpp -o build/memory-ask-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/youtube-path-test.cpp -o build/youtube-path-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -I$(BISCOTTI)/deps/compat src/UserFileAside.cpp src/History.cpp test/history-test.cpp -o build/history-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/parental-gate-test.cpp -o build/parental-gate-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/button-hold-test.cpp -o build/button-hold-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 test/input-edges-test.cpp -o build/input-edges-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/pad-nav-test.cpp -o build/pad-nav-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/copy-paste-test.cpp -o build/copy-paste-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/find-test.cpp -o build/find-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/rumble-test.cpp -o build/rumble-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/screenshot-test.cpp -o build/screenshot-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc test/tilt-scroll-test.cpp -o build/tilt-scroll-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -Isrc test/bffnt-test.cpp -o build/bffnt-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc test/messages-test.cpp -o build/messages-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc test/amiibo-test.cpp -o build/amiibo-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -include test/fakes/card-rename.h src/UserData.cpp test/user-data-test.cpp -o build/user-data-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc test/home-nix-test.cpp -o build/home-nix-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc test/power-down-test.cpp -o build/power-down-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc test/net-notice-test.cpp -o build/net-notice-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -I$(BISCOTTI)/deps/compat src/UserFileAside.cpp src/Bookmarks.cpp src/Stock.cpp test/default-bookmarks-test.cpp -o build/default-bookmarks-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -pthread -I$(BISCOTTI)/present -I$(BISCOTTI)/port/Source/WebKitLegacy/wiiu -I$(MEDIA)/test/fakes/include -I$(MEDIA)/test/fakes -I$(MEDIA) \
		$(PRESENT)/UiSoundBank.cpp src/Look.cpp $(LOADER) test/media-cues-test.cpp $(MEDIA)/test/fakes/AudioOutput.cpp $(MEDIA)/test/fakes/ax.cpp \
		$(MEDIA)/audio/Voices.cpp $(MEDIA)/audio/Output.cpp $(MEDIA)/audio/HoldTrace.cpp $(MEDIA)/audio/Layout.cpp $(MEDIA)/audio/Loudness.cpp -lz -o build/media-cues-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) test/image-share-test.cpp -o build/image-share-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(PRESENT) \
		src/Look.cpp test/look-test.cpp $(LOADER) -lz -o build/look-test
	$(CXX) -std=c++20 -Wall -Wextra -O1 -pthread -I$(MEDIA)/test/fakes/include -I$(MEDIA)/test/fakes -I$(MEDIA) -I$(PRESENT) \
		$(PRESENT)/UiSoundBank.cpp src/Look.cpp $(LOADER) test/ui-sounds-test.cpp $(MEDIA)/test/fakes/AudioOutput.cpp $(MEDIA)/test/fakes/ax.cpp \
		$(MEDIA)/audio/Voices.cpp $(MEDIA)/audio/Output.cpp $(MEDIA)/audio/HoldTrace.cpp $(MEDIA)/audio/Layout.cpp $(MEDIA)/audio/Loudness.cpp -lz -o build/ui-sounds-test
	build/stock-test
	build/media-cues-test
	build/mii-image-test
	build/settings-test
	build/adblock-test
	rm -rf build/adlist-download
	build/adlist-download-test build/adlist-download
	build/login-store-test
	build/proxy-password-test
	build/scroll-math-test
	build/player-policy-test
	build/player-menu-test
	build/player-transport-test
	build/tab-rules-test
	build/window-close-test
	build/popup-rules-test
	build/file-types-test
	build/page-video-mode-test
	build/media-review-test "$(BISCOTTI)"
	build/script-limit-test
	build/env-defaults-test
	build/env-integer-test
	build/page-profile-test
	build/run-marker-test
	build/idle-frames-test
	build/idle-clock-test
	build/start-history-test
	build/test-pages-test
	build/load-watch-test
	build/saved-tabs-test
	build/bookmark-address-test
	build/question-queue-test
	build/proxy-input-test
	build/proxy-choice-test
	build/memory-ask-test
	build/youtube-path-test
	build/history-test
	build/tilt-scroll-test
	build/bffnt-test $(VENDOR)/fonts
	build/messages-test $(VENDOR)/messages
	build/amiibo-test
	build/user-data-test
	build/home-nix-test
	build/power-down-test
	build/net-notice-test
	build/parental-gate-test
	build/button-hold-test
	build/input-edges-test
	build/pad-nav-test
	build/copy-paste-test
	build/find-test
	build/rumble-test
	build/screenshot-test
	build/default-bookmarks-test
	build/image-share-test
	python3 test/own-text-test.py
	python3 test/stock-labels-test.py
	python3 test/about-test.py . "$(WIIU)/mk/webapp/CMakeLists.txt"
	python3 test/icon-test.py .
	build/field-focus-test
	build/page-drag-test
	build/keyboard-tap-test
	build/site-icons-test
	build/auth-dialog-test
	build/dialog-form-test
	build/dialog-kinds-test
	build/last-game-test
	build/suspended-balloon-test
	build/search-suggest-test
	build/ripple-test
	build/load-screen-test
	build/start-stages-test
	build/hold-menu-test
	build/dropdown-test
	build/image-viewer-test
	build/focus-frame-test
	build/page-shadow-test
	build/manual-model-test manual.html
	build/state-motion-test
	build/mii-motion-test
	build/pointer-frame-test
	build/curtain-show-test
	mkdir -p build/curtain-trace && build/curtain-trace-test build/curtain-trace
	python3 test/curtain-trace-test.py build/curtain-trace
	build/field-caret-test
	build/inline-edit-test
	build/double-tap-test
	build/book-turn-test
	build/start-page-zoom-test
	build/start-page-fit-test
	build/start-page-sounds-test
	build/start-clock-test
	python3 test/start-page-clock-test.py .
	python3 test/start-fold-test.py .
	build/text-selection-test

	build/look-test
	build/ui-sounds-test build/ui-sounds-files

# The engine's ad filter parser over lists the test writes, and its parse time and heap for 60,000
# rules. LISTS=dir adds the real easylist.txt and easyprivacy.txt in dir, as Biscotti Web keeps
# them, with a few known rules and a 24 MiB heap bound. Needs $(BISCOTTI)/src from make fetch, so it
# isn't in unit-test.
ABP := $(BISCOTTI)/src/Source/WebKitLegacy/morphos/ABPFilterParser
adblock-filter-test:
	mkdir -p build
	$(CXX) -std=c++20 -O2 -Isrc -I$(PRESENT) -I$(ABP) test/adblock-filter-test.cpp $(ABP)/ABPFilterParser.cpp $(ABP)/BloomFilter.cpp \
		$(ABP)/cosmeticFilter.cpp $(ABP)/filter.cpp $(ABP)/hashFn.cpp -w -o build/adblock-filter-test
	build/adblock-filter-test

# The sign-in, Page Information and save-login dialogs drawn on the Mac into
# build/dialog-render/*.png by Shell's own
# form code, cut out of src/Shell.cpp between its markers. Text comes from the Mac's sans-serif.
# Needs MacPorts' cairo.
dialog-render:
	mkdir -p build/dialog-render
	awk '/^constexpr double kPi/ { on = 1 } /^bool sameItems/ { on = 0 } /^struct Area \{/ { on = 1 } /^\/\/ DropdownList: the rows/ { on = 0 } on' src/Shell.cpp > build/dialog-render/ShellDrawing.inc
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Wno-unused-function -Ibuild/dialog-render -Isrc -I/opt/local/include/cairo test/dialog-form-render.cpp -L/opt/local/lib -lcairo -o build/dialog-render/dialog-form-render
	build/dialog-render/dialog-form-render build/dialog-render

# Layout checks use the browser UI spec to generate fixture headers.
ifneq ($(LAYOUT_SPEC),)
# The Settings page posed by SettingsScreen and Scene on the Mac and drawn into
# build/settings-render/settings.png
# by a software stand-in for the screen's layer. PICK=google or yahoo checks an engine, SCROLL
# scrolls the column
# and PAGE=proxy draws the proxy page, PAGE=passwords the logins page and PAGE=passwords-off it with
# its check cleared. PRESS=thumb|cookies|help|back|confirm|save|delete holds a button down, and
# UNSELECT=2 lets it go and draws 2 frames into Unselect. VERSION sets the Version Information line.
# PROJECTED=0|1|all picks the quads that read their projected map, like BISCOTTI_WEB_PROJECTED_MAPS.
# Text comes from the Mac's sans-serif. Needs MacPorts' cairo.
SETTINGS_LAYOUTS := MainDrc Bg Config ConfigProxy ConfigPassword Title_00 BtnBasic_00 BtnCheck_01 BtnHelp BtnCornerLB BtnCornerRB \
	BtnScrollBar_01 WdwCheck WdwTextProxy UniversalPanes
PICK ?= unset
SCROLL ?= 0
PAGE ?= main
VERSION ?= 0.1
PROJECTED ?= 1
PRESS ?=
UNSELECT ?=

settings-render:
	mkdir -p build/settings-render/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/settings-render/ui $(SETTINGS_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(SETTINGS_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(SETTINGS_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/settings-render/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Itest -Ibuild/settings-render/ui -I/opt/local/include/cairo \
		src/SettingsScreen.cpp src/Scene.cpp src/Panes.cpp test/settings-render.cpp -L/opt/local/lib -lcairo -o build/settings-render/settings-render
	build/settings-render/settings-render build/settings-render $(PICK) $(SCROLL) $(PAGE) '$(VERSION)' $(PRESS) $(UNSELECT)
	PROJECTED=$(PROJECTED) python3 test/tools/settings-render.py build/settings-render $(REFERENCE)/browser-ui build/settings-render/settings.png

# The history list posed by HistoryScreen and Scene on the Mac and drawn into
# build/history-render/history.png the way
# settings-render draws. SCROLL scrolls it, CURSOR puts the D-pad on a row, AMOUNT is full, few or
# empty, and HPRESS holds
# back, clear, thumb or row (HROW is its index) down. SIZE=1280x720 draws a TV-sized frame. Needs
# MacPorts' cairo.
HISTORY_LAYOUTS := MainDrc Bg ConfigProxy Title_00 BtnBasic_00 BtnCornerLB BtnCornerRB BtnScrollBar_01 UniversalPanes
SCROLL ?= 0
CURSOR ?= -1
AMOUNT ?= full
HPRESS ?= none
HROW ?= -1
history-render:
	mkdir -p build/history-render/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/history-render/ui $(HISTORY_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(HISTORY_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(HISTORY_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/history-render/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Itest -Ibuild/history-render/ui -I/opt/local/include/cairo \
		src/HistoryScreen.cpp src/Scene.cpp src/Panes.cpp test/history-render.cpp -L/opt/local/lib -lcairo -o build/history-render/history-render
	build/history-render/history-render build/history-render $(SCROLL) $(CURSOR) $(AMOUNT) $(HPRESS) $(HROW)
	PROJECTED=1 python3 test/tools/settings-render.py build/history-render $(REFERENCE)/browser-ui build/history-render/history.png

# The Mii's tips balloon, the loupe's marks on both screens and the small ripple drawn on the Mac
# into
# build/sweep-render, one PNG each. Needs MacPorts' cairo.
SWEEP_LAYOUTS := UniversalPanes MiiTipsDrc Loupe LoupeFrame LoupeRailDrc LoupeRailTv TouchEffectMDrc TouchEffectMTv TouchEffectSDrc TouchEffectSTv
sweep-render:
	mkdir -p build/sweep-render/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/sweep-render/ui $(SWEEP_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(SWEEP_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(SWEEP_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/sweep-render/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Itest -Ibuild/sweep-render/ui -I/opt/local/include/cairo \
		src/MiiTipsPane.cpp src/LoupePane.cpp src/TouchRipple.cpp src/Scene.cpp src/Panes.cpp test/sweep-render.cpp -L/opt/local/lib -lcairo -o build/sweep-render/sweep-render
	for part in tips loupe-pad ripple; do mkdir -p build/sweep-render/$$part; build/sweep-render/sweep-render build/sweep-render/$$part $$part; \
		python3 test/tools/settings-render.py build/sweep-render/$$part $(REFERENCE)/browser-ui build/sweep-render/$$part.png; done
	mkdir -p build/sweep-render/loupe-tv; build/sweep-render/sweep-render build/sweep-render/loupe-tv loupe-tv
	SIZE=1280x720 python3 test/tools/settings-render.py build/sweep-render/loupe-tv $(REFERENCE)/browser-ui build/sweep-render/loupe-tv.png

# The captions test page's cues drawn by CaptionOverlay on the Mac into build/captions-render,
# inline at
# two sizes and scrolled, and in the full-screen player on both screens, each checked against its
# video
# box, and a sheet of them. Text comes from the Mac's fonts. Needs MacPorts' cairo and fontconfig.
captions-render:
	mkdir -p build/captions-render/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/captions-render/ui LoadingIcon > /dev/null
	$(CXX) -std=c++20 -Wall -Wextra -O1 -Isrc -Ibuild/captions-render/ui -I$(BISCOTTI)/present -I$(BISCOTTI)/port/Source/WebKitLegacy/wiiu \
		-I/opt/local/include -I/opt/local/include/cairo -I/opt/local/include/freetype2 src/CaptionOverlay.cpp test/captions-render.cpp -L/opt/local/lib -lcairo -lfontconfig \
		-o build/captions-render/captions-render
	build/captions-render/captions-render build/captions-render testpages/media/captions.vtt

# Scene's text panes drawn with Cairo on the Mac, the bottom of each line's ink checked against
# where the spec
# puts its baseline, and a pane's characters against its character spacing. Needs MacPorts' cairo.
TEXT_PANE_LAYOUTS := BookPageL BookmarkPanel_01 BtnDialog_00 DText2Btn DTextUpload StartPage UniversalPanes WdwText2Line

text-pane-check:
ifeq ($(words $(DIGIT_FONTS)),2)
	mkdir -p build/text-pane-check/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/text-pane-check/ui $(TEXT_PANE_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(TEXT_PANE_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(TEXT_PANE_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/text-pane-check/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Ibuild/text-pane-check/ui -I/opt/local/include/cairo \
		src/Scene.cpp src/Panes.cpp test/text-pane-check.cpp -L/opt/local/lib -lcairo -o build/text-pane-check/text-pane-check
	build/text-pane-check/text-pane-check
else
	@echo "text-pane-check: vendor digit fonts missing, skipped"
endif

# DialogMotion's turn: DialogBase's rot_x tracks and the panel's drawn height against them. Needs
# MacPorts' cairo.
dialog-motion-test:
	mkdir -p build/dialog-motion/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/dialog-motion/ui DialogBase MaskBlack UniversalPanes > /dev/null
	{ echo '#pragma once'; echo '#include "DialogBase.h"'; echo '#include "MaskBlack.h"'; echo '#include "UniversalPanes.h"'; echo 'namespace BiscottiWeb {'; \
		echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = { &browser_ui::DialogBase::kLayout, &browser_ui::MaskBlack::kLayout, &browser_ui::UniversalPanes::kLayout };'; echo '}'; } > build/dialog-motion/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Ibuild/dialog-motion/ui -I/opt/local/include/cairo \
		src/DialogMotion.cpp src/Scene.cpp src/Panes.cpp test/dialog-motion-test.cpp -L/opt/local/lib -lcairo -o build/dialog-motion/dialog-motion-test
	build/dialog-motion/dialog-motion-test

# The state animations the shell plays, each played from its first frame to its last on a Scene,
# their counts and
# loop flags checked against the stock layouts'. Needs MacPorts' cairo.
STATE_LAYOUTS := TopBar Toolbar Tab BtnTab BtnTabAdd ProgBarTv InformationBoard BookPageL BookPageR UniversalPanes ToolbarBm ToolbarIv LoadingIcon Desk BtnDialog_00 BtnScrollBar_00 BtnScrollBar_01 BtnBasic_00 BtnCheck_01 BtnHelp BtnCornerLB BtnCornerRB WdwCheck WdwTextProxy BtnBm StartPage_2 BtnDeleteBm WdwText1Line WdwText2Line BtnDropdownList ToolbarRs

state-anims-check:
	mkdir -p build/state-anims/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/state-anims/ui $(STATE_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(STATE_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(STATE_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/state-anims/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Ibuild/state-anims/ui -I/opt/local/include/cairo \
		src/Scene.cpp src/Panes.cpp test/state-anims-check.cpp -L/opt/local/lib -lcairo -o build/state-anims/state-anims-check
	build/state-anims/state-anims-check build/state-anims

# deskPose against the Desk layout's fade tracks, and a strip of Back's two fades in
# build/page-fade. Mac only, not
# part of unit-test. Needs MacPorts' cairo.
page-fade-test:
	mkdir -p build/page-fade/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/page-fade/ui Desk UniversalPanes > /dev/null
	{ echo '#pragma once'; echo '#include "Desk.h"'; echo '#include "UniversalPanes.h"'; echo 'namespace BiscottiWeb {'; \
		echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = { &browser_ui::Desk::kLayout, &browser_ui::UniversalPanes::kLayout };'; echo '}'; } > build/page-fade/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Ibuild/page-fade/ui -I/opt/local/include/cairo \
		src/Scene.cpp src/Panes.cpp test/page-fade-test.cpp -L/opt/local/lib -lcairo -o build/page-fade/page-fade-test
	build/page-fade/page-fade-test build/page-fade

# The bookmark book's touch areas against what it draws: BookmarkScreen posed on the Mac, hit()
# asked about every pixel of
# the page arrows with full and empty pages, a bookmark carried and a leaf turning. Needs MacPorts'
# cairo.
book-touch-check:
	mkdir -p build/book-touch/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/book-touch/ui $(BOOK_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(BOOK_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(BOOK_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/book-touch/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -Wno-unused-parameter -Wno-unused-function -Wno-reorder-ctor -Isrc -Itest/book-fakes -Ibuild/book-touch/ui -I$(PRESENT) -I$(BISCOTTI)/port/Source/WebKitLegacy/wiiu -I$(BISCOTTI)/deps/compat -I/opt/local/include/cairo \
		src/BookmarkScreen.cpp src/Stock.cpp src/Scene.cpp src/Panes.cpp test/book-fakes/Stubs.cpp test/book-touch-check.cpp -L/opt/local/lib -lcairo -o build/book-touch/book-touch-check
	build/book-touch/book-touch-check

# The bookmark book's Add, Delete, SortEnd and Sort on the real BookmarkScreen: their lengths, idle
# before and after, touch
# areas unchanged while they play, none with the motion off. Needs MacPorts' cairo.
book-motion-test:
	mkdir -p build/book-motion/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/book-motion/ui $(BOOK_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(BOOK_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(BOOK_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/book-motion/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -Wno-unused-parameter -Wno-unused-function -Wno-reorder-ctor -Isrc -Itest/book-fakes -I$(BISCOTTI)/media/test/fakes/include -Ibuild/book-motion/ui -I$(PRESENT) -I$(BISCOTTI)/port/Source/WebKitLegacy/wiiu -I$(BISCOTTI)/deps/compat -I/opt/local/include/cairo \
		src/BookmarkScreen.cpp src/Stock.cpp src/Scene.cpp src/Panes.cpp test/book-fakes/Stubs.cpp test/book-motion-test.cpp -L/opt/local/lib -lcairo -o build/book-motion/book-motion-test
	build/book-motion/book-motion-test

# The TV's curtain played through a run of X: open at start, closed, open, closed again, open again,
# and
# with the curtain closed from the start. Needs MacPorts' cairo.
CURTAIN_LAYOUTS := Curtain CurtainReminder SpotLight Effect UniversalPanes

tv-curtain-test:
	mkdir -p build/tv-curtain/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/tv-curtain/ui $(CURTAIN_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(CURTAIN_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(CURTAIN_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/tv-curtain/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Ibuild/tv-curtain/ui -I/opt/local/include/cairo \
		src/Scene.cpp src/Panes.cpp src/TvCurtain.cpp test/tv-curtain-test.cpp -L/opt/local/lib -lcairo -o build/tv-curtain/tv-curtain-test
	build/tv-curtain/tv-curtain-test

# Every packaged layout read from its own files the way the app reads them at start, and checked
# against the spec field by field, with every texture's size and GX2 fields. It runs on the vendored
# US files. layout-titles-check runs it on browser titles, TITLES="<folder> ...", each one holding a
# browser title's folder, like 1001210a, with content/ under it.
layout-reader-test:
	mkdir -p build/layout-reader/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/layout-reader/ui $(BOOK_LAYOUTS) > /dev/null
	{ echo '#pragma once'; echo '#include <utility>'; for l in $(BOOK_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'inline const std::pair<const browser_ui::LayoutNames*, const browser_ui::Layout*> kAllLayouts[] = {'; \
		for l in $(BOOK_LAYOUTS); do echo "    { &browser_ui::$$l::kNames, &browser_ui::$$l::kLayout },"; done; \
		echo '};'; } > build/layout-reader/ui/AllLayouts.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(PRESENT) -Isrc \
		-Ibuild/layout-reader/ui src/LayoutReader.cpp src/Look.cpp test/layout-reader-test.cpp $(LOADER) -lz -o build/layout-reader/layout-reader-test
	@if [ -d "$(VENDOR)/layouts" ]; then \
		build/layout-reader/layout-reader-test "$(VENDOR)/layouts"; \
	else echo "layout-reader-test: vendor layouts missing, skipped"; fi

layout-titles-check: layout-reader-test
	@if [ -z "$(TITLES)" ]; then echo "layout-titles-check: no TITLES, skipped"; else build/layout-reader/layout-reader-test --titles $(TITLES); fi

# The name headers in src/ui/ as gen_header.py --names writes them for the packaged layouts.
layout-names-check:
	rm -rf build/layout-names && mkdir -p build/layout-names
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py --names build/layout-names $(BOOK_LAYOUTS) > /dev/null
	diff -r src/ui build/layout-names

# Draws the bookmark book at a frame of its animation into build/book-render/book.png, with every
# layout the app packages. WAY is first, open, chose or back and FRAME the animation's frame, like
# settings-render this takes the Mac's sans-serif and MacPorts' cairo.
BOOK_LAYOUTS := $(shell sed -n '/^set(UI_LAYOUTS/,/)/p' app.cmake | sed 's/set(UI_LAYOUTS//; s/)//' | tr -s ' \n' ' ')
WAY ?= first
FRAME ?= 40

book-render:
	mkdir -p build/book-render/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/book-render/ui $(BOOK_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(BOOK_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(BOOK_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/book-render/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Ibuild/book-render/ui -I/opt/local/include/cairo \
		src/Scene.cpp src/Panes.cpp test/book-render.cpp -L/opt/local/lib -lcairo -o build/book-render/book-render
	build/book-render/book-render build/book-render $(WAY) $(FRAME)
	python3 test/tools/settings-render.py build/book-render $(REFERENCE)/browser-ui build/book-render/book.png

# Draws the toolbar or the bookmark book's bottom left with a stand-in Mii face and its book into
# build/mii-render/mii.png. PLACE is toolbar or book, COLOR the favorite color, 0 to 11.
PLACE ?= toolbar
COLOR ?= 0

mii-render:
	mkdir -p build/mii-render/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/mii-render/ui $(BOOK_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(BOOK_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(BOOK_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/mii-render/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Ibuild/mii-render/ui -I/opt/local/include/cairo \
		src/MiiDraw.cpp src/MiiBook.cpp src/MiiFigure.cpp src/Bfres.cpp src/MiiPack.cpp src/MiiSkeleton.cpp src/MiiBodyFiles.cpp src/Scene.cpp src/Panes.cpp test/mii-render.cpp -L/opt/local/lib -lcairo -lz -o build/mii-render/mii-render
	build/mii-render/mii-render build/mii-render $(PLACE) $(COLOR)
	python3 test/tools/settings-render.py build/mii-render $(REFERENCE)/browser-ui build/mii-render/mii.png

# Draws one packaged layout at rest into build/layout-render/layout.png, LAYOUT=ContextMenu say.
# ANIM=Select FRAME=2 poses it.
LAYOUT ?= ContextMenu
ANIM ?=

layout-render:
	mkdir -p build/layout-render/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/layout-render/ui $(BOOK_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(BOOK_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(BOOK_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/layout-render/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Ibuild/layout-render/ui -I/opt/local/include/cairo \
		src/Scene.cpp src/Panes.cpp test/layout-render.cpp -L/opt/local/lib -lcairo -o build/layout-render/layout-render
	build/layout-render/layout-render build/layout-render $(LAYOUT) $(ANIM) $(if $(ANIM),$(FRAME))
	python3 test/tools/settings-render.py build/layout-render $(REFERENCE)/browser-ui build/layout-render/layout.png

# Image Preview's toolbar posed by ViewerToolbar and Scene on the Mac, with Copy Image Location and
# Display grayed out or
# not, along the bottom and along the top, and drawn into build/viewer-render/<pose>.png the way
# settings-render draws. Needs MacPorts' cairo.
VIEWER_LAYOUTS := ToolbarIv UniversalPanes

viewer-render:
	mkdir -p build/viewer-render/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/viewer-render/ui $(VIEWER_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(VIEWER_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(VIEWER_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/viewer-render/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Itest -Ibuild/viewer-render/ui -I/opt/local/include/cairo \
		src/ViewerToolbar.cpp src/Scene.cpp src/Panes.cpp test/viewer-render.cpp -L/opt/local/lib -lcairo -o build/viewer-render/viewer-render
	build/viewer-render/viewer-render build/viewer-render
	for pose in before bottom top top-copy bottom-display; do \
		python3 test/tools/settings-render.py build/viewer-render $(REFERENCE)/browser-ui build/viewer-render/$$pose.png $$pose.txt; done

# The manual's toolbar, its contents and the TV's guide posed by ManualScreen and Scene on the Mac,
# with their touch
# boxes checked, and drawn into build/manual-render/<pose>.png the way settings-render draws. Needs
# MacPorts' cairo.
MANUAL_LAYOUTS := ToolbarMnl Toc TocItem TocCloseButton Curtain_2 Bg UniversalPanes
MANUAL_POSES := toolbar toolbar-back toolbar-close-held toc toc-long-top toc-long-end

manual-render:
	mkdir -p build/manual-render/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/manual-render/ui $(MANUAL_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(MANUAL_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(MANUAL_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/manual-render/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Itest -Ibuild/manual-render/ui -I/opt/local/include/cairo \
		src/ManualScreen.cpp src/Scene.cpp src/Panes.cpp test/manual-render.cpp -L/opt/local/lib -lcairo -o build/manual-render/manual-render
	build/manual-render/manual-render build/manual-render manual.html
	for pose in $(MANUAL_POSES); do \
		python3 test/tools/settings-render.py build/manual-render $(REFERENCE)/browser-ui build/manual-render/$$pose.png $$pose.txt; done
	SIZE=1280x720 python3 test/tools/settings-render.py build/manual-render $(REFERENCE)/browser-ui build/manual-render/tv-guide.png tv-guide.txt

# The full-screen player's GamePad bar posed by FullscreenPlayer and Scene on the Mac and drawn into
# build/media-render/<pose>.png the way settings-render draws, then checked for the bar's color.
# Needs MacPorts' cairo.
MEDIA_LAYOUTS := ToolbarMv LoadingIcon UniversalPanes
MEDIA_POSES := playing paused play-pressed knob-held spinner loading settings settings-dim settings-top captions hover

media-render:
	mkdir -p build/media-render/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/media-render/ui $(MEDIA_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(MEDIA_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(MEDIA_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/media-render/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -Isrc -Itest -Itest/fakes -I$(PRESENT) -I$(BISCOTTI)/port/Source/WebKitLegacy/wiiu -Ibuild/media-render/ui -I/opt/local/include -I/opt/local/include/cairo -I/opt/local/include/freetype2 \
		src/FullscreenPlayer.cpp src/CaptionOverlay.cpp src/Scene.cpp src/Panes.cpp test/media-render.cpp -L/opt/local/lib -lcairo -lfontconfig -o build/media-render/media-render
	build/media-render/media-render build/media-render
	for pose in $(MEDIA_POSES); do \
		python3 test/tools/settings-render.py build/media-render $(REFERENCE)/browser-ui build/media-render/$$pose.png $$pose.txt; done
	for pose in spinner loading captions; do \
		SIZE=1280x720 python3 test/tools/settings-render.py build/media-render $(REFERENCE)/browser-ui build/media-render/$$pose-tv.png $$pose-tv.txt; done
	python3 test/tools/media-render-check.py build/media-render

# The D-pad's walk down Settings' buttons on the real layout, each scroll checked against where the
# button lands. Needs
# MacPorts' cairo. Not part of unit-test.
settings-nav-check:
	mkdir -p build/settings-nav/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/settings-nav/ui $(SETTINGS_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(SETTINGS_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(SETTINGS_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/settings-nav/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Itest -Ibuild/settings-nav/ui -I/opt/local/include/cairo \
		src/SettingsScreen.cpp src/Scene.cpp src/Panes.cpp test/settings-nav-check.cpp -L/opt/local/lib -lcairo -o build/settings-nav/settings-nav-check
	build/settings-nav/settings-nav-check

# The top bar's corner buttons on the real layout, where a touch below the bar's own 32 pixels lands
# before and after
# kTopBarTouchHeight. Needs MacPorts' cairo. Not part of unit-test.
top-bar-hit-test:
	mkdir -p build/top-bar-hit/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/top-bar-hit/ui $(BOOK_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(BOOK_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(BOOK_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/top-bar-hit/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Itest -Ibuild/top-bar-hit/ui -I$(BISCOTTI)/port/Source/WebKitLegacy/wiiu -I$(BISCOTTI)/deps/compat -I/opt/local/include/cairo \
		src/Scene.cpp src/Panes.cpp test/top-bar-hit-test.cpp -L/opt/local/lib -lcairo -o build/top-bar-hit/top-bar-hit-test
	build/top-bar-hit/top-bar-hit-test

# History text drawing and reuse of the shell's quads. Needs MacPorts' cairo.
draw-cost-test:
	mkdir -p build/draw-cost/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/draw-cost/ui $(BOOK_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(BOOK_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(BOOK_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/draw-cost/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -Isrc -Itest -Ibuild/draw-cost/ui -I/opt/local/include/cairo \
		src/HistoryScreen.cpp src/Scene.cpp src/Panes.cpp test/draw-cost-test.cpp -L/opt/local/lib -lcairo -o build/draw-cost/draw-cost-test
	build/draw-cost/draw-cost-test

player-cost-test:
	mkdir -p build/player-cost/ui
	python3 $(REFERENCE)/browser-ui/tools/gen_header.py build/player-cost/ui $(MEDIA_LAYOUTS) > /dev/null
	{ echo '#pragma once'; for l in $(MEDIA_LAYOUTS); do echo "#include \"$$l.h\""; done; \
		echo 'namespace BiscottiWeb {'; echo 'inline const browser_ui::Layout* const kPackagedLayouts[] = {'; \
		for l in $(MEDIA_LAYOUTS); do echo "    &browser_ui::$$l::kLayout,"; done; echo '};'; echo '}'; } > build/player-cost/ui/LayoutList.h
	$(CXX) -std=c++20 -Wall -Wextra -O1 -Isrc -Itest -Itest/fakes -I$(PRESENT) -I$(BISCOTTI)/port/Source/WebKitLegacy/wiiu -Ibuild/player-cost/ui -I/opt/local/include -I/opt/local/include/cairo -I/opt/local/include/freetype2 \
		src/FullscreenPlayer.cpp src/CaptionOverlay.cpp src/Scene.cpp src/Panes.cpp test/player-cost-test.cpp -L/opt/local/lib -lcairo -lfontconfig -o build/player-cost/player-cost-test
	build/player-cost/player-cost-test
# TITLES holds 1001210a/content, matching the console's 00050030 folder.
LOOK_CHECK := build/look-real-check
PACKED ?= $(LOOK_CHECK)/packed

look-real-check:
	@test -n "$(TITLES)" || { echo "usage: make look-real-check TITLES=<folder holding 1001210a/content> [PACKED=<content folder>]"; exit 2; }
	mkdir -p $(LOOK_CHECK)
	python3 test/tools/look-real.py headers $(LOOK_CHECK)/ui
	@if [ "$(PACKED)" = "$(LOOK_CHECK)/packed" ]; then python3 test/tools/look-real.py packed $(LOOK_CHECK)/packed; fi
	$(CXX) -std=c++20 -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I$(PRESENT) -I$(LOOK_CHECK)/ui \
		src/Look.cpp test/look-real-check.cpp $(LOADER) -lz -o $(LOOK_CHECK)/look-real-check
	$(LOOK_CHECK)/look-real-check "$(TITLES)" "$(PACKED)" $(LOOK_CHECK)/globe.rgba
	python3 test/tools/look-real.py globe $(LOOK_CHECK)/globe.rgba "$(PACKED)/browser/DummyFavicon.png"

else
settings-render history-render sweep-render captions-render text-pane-check dialog-motion-test \
	state-anims-check page-fade-test book-touch-check book-motion-test tv-curtain-test \
	layout-reader-test layout-titles-check layout-names-check book-render mii-render \
	layout-render viewer-render manual-render media-render settings-nav-check top-bar-hit-test \
	draw-cost-test player-cost-test look-real-check:
	@echo "$@: browser layout spec missing, skipped"
endif

MII3D_SOURCES := src/Bfres.cpp src/MiiPack.cpp src/MiiSkeleton.cpp src/MiiBodyFiles.cpp

mii3d-test:
	mkdir -p build/mii3d
	python3 test/tools/mii3d-fixtures.py build/mii3d
	python3 test/tools/mii3d-reference.py build/mii3d > build/mii3d/expected.txt
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -g -fsanitize=address,undefined -fno-sanitize-recover=undefined $(MII3D_SOURCES) test/mii3d-test.cpp -lz -o build/mii3d-test
	build/mii3d-test build/mii3d
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -g -fsanitize=address,undefined -fno-sanitize-recover=undefined $(MII3D_SOURCES) src/MiiFigure.cpp test/mii-figure-test.cpp -lz -o build/mii-figure-test
	build/mii-figure-test build/mii3d
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -g -fsanitize=address,undefined -fno-sanitize-recover=undefined $(MII3D_SOURCES) src/MiiFigure.cpp src/MiiBook.cpp test/mii-book-test.cpp -lz -o build/mii-book-test
	build/mii-book-test
ifneq ($(wildcard $(VENDOR)/models/.),)
	python3 test/tools/mii3d-real-pack.py $(VENDOR)/models build/mii3d-real
	$(CXX) -std=c++20 -Wall -Wextra -O1 -I$(PRESENT) -g -fsanitize=address,undefined -fno-sanitize-recover=undefined $(MII3D_SOURCES) src/MiiFigure.cpp test/mii-open-book-test.cpp -lz -o build/mii-open-book-test
	build/mii-open-book-test build/mii3d-real
else
	@echo "mii3d-test: vendor models missing, open-book checks skipped"
endif

# The 3D Mii's shaders, kept compiled as a header like the screen's, so a build never needs the
# compiler. The engine's make fetches CafeGLSL into its src/.
GLSLC := env DYLD_FALLBACK_LIBRARY_PATH=/opt/homebrew/lib:/opt/local/lib $(BISCOTTI)/src/cafeglsl-1.0.0-rc1-macos-arm64/bin/glslcompiler --uniform-mode register

shaders: src/shaders/mii3d.h

src/shaders/mii3d.h: src/shaders/mii3d.vert src/shaders/mii3d.frag $(BISCOTTI)/present/shaders/gsh2h.py
	$(MAKE) -C $(ENGINE) src/cafeglsl-1.0.0-rc1-macos-arm64/bin/glslcompiler
	mkdir -p build/shaders
	$(GLSLC) -vs src/shaders/mii3d.vert -ps src/shaders/mii3d.frag -o build/shaders/mii3d.gsh
	python3 $(BISCOTTI)/present/shaders/gsh2h.py build/shaders/mii3d.gsh mii3d_gsh "mii3d.vert and mii3d.frag" > $@
