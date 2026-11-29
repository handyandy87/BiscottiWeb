# Biscotti Web

A web browser for the Wii U that stands in for the console's own Internet Browser: the GamePad has
the address field and the toolbar, and the TV shows the page. The name is a nod to Cafe OS.

It runs on the engine in `webkit/`: WebKit by way of webkitty, JavaScriptCore with the asm LLInt and
the baseline and DFG JITs, Cairo painting on the CPU, and the GX2 screen and system keyboard from
its `present/`. This area holds the app. It sits outside the `wiiu/` project rules for now, since it
builds against the engine next to it, and has no export path yet.

## What works

- The page on the TV, and on the GamePad under the console browser's own top bar and toolbar. The
  top bar's corners hold Close and Settings on the start page, and the start page button and stop
  or reload on any other page.
- The start page the console browser shows, with the date and time. Its Manual button opens a short
  manual of Biscotti Web's buttons and touches.
  The app icon the console browser shows over Close, for the game that opened it, stays hidden,
  because Biscotti Web starts from the menu only.
- The Mii by the toolbar has something to say in a balloon once a start: one of the console
  browser's tips on each of the first 20 starts, then a greeting for the morning, lunch or the
  evening. Tap the balloon to take it down. A favorite you tap opens over the start page's own
  entry, so Back from it comes back to the start page, Forward goes to the page again, and Back on
  the start page does nothing. That holds for About and Wii U Image Share too. The start page is
  told from them by its title.
- Along the top of the TV, the page's title with a load bar while it loads, and a notice while the
  GamePad has the keyboard, a dialog or a list up.
- The address field: tap it and type on the keyboard. An address with no scheme gets
  http://, and anything that isn't an address gets searched for.
- Back and forward, stop and reload, and zoom, from the toolbar or the buttons below.
- Up to six tabs. The tab button shows how many are open and brings up the strip of them above the
  toolbar, where you pick one, close the one showing or open a new one. A page that opens a window
  gets a new tab.
- Tapping the page clicks it and dragging scrolls it, with a flick carrying on. A text field brings
  up the keyboard: just the keys along the bottom of the GamePad, with the page and its own
  suggestions still showing above them. A password field, or a keyboard the system won't show that
  way, gets the full-screen one. A double tap zooms in on the block of text under it, and another
  zooms back out.
- Touch and hold a word to select it, and slide to take in more. Copy and Search come up along the
  bottom when you lift: Copy keeps the text until Biscotti Web closes, and Search looks it up in a
  new tab. B or a touch anywhere else lets go.
- Tapping B goes back and holding it for half a second closes the tab showing, as the console
  browser does. The last tab stays. HOME leaves the app; B goes back one level.
- The D-pad puts the console browser's frame around the link or field it moves to, on both screens.
- Touch and hold a link, image or video for the long-press menu: one centered box with Open in a New
  Tab, Image Preview and Play Video in Web Page, the rows that don't fit what you held dimmed. Image
  Preview shows the image on its own, with Close, Copy Image Location, zoom and Display along the
  bottom.
- The page's own dialogs and `<select>` lists, sign-ins for sites that ask, a question before
  opening a site whose certificate doesn't check out, and an error page for one that won't load,
  with the stock text for no Internet connection when the console has lost it.
- The console browser's look: its layouts' art, its button sounds, its form controls and the style
  sheet it puts under every page, its error page and video controls. Biscotti Web reads them from
  the Internet Browser installed on the console each time it starts, so it needs Aroma. Copies of
  `Skin.dat` and `UserCss.dat` in `sd:/wiiu/biscottiweb/browser/` take their place.
- Anything it can't read draws plain: gray boxes where the art goes, no sounds, the engine's own
  form controls, a plain error page. It still starts and browses.
- The bookmark book, from Y or the toolbar's bookmark button: 16 pages of 5, turned with the tabs at
  the sides or L and R. Tap one to open it, tap its corner to edit or delete it, or touch and hold
  it to move it to another slot or, over a tab, another page. The button along the bottom adds the
  page showing. Turning a page plays `SE_SF_FAV_PAGE`, the cue I think the console browser uses for
  it, from the tabs, L and R, the edge taps and a swipe.
- Settings, from the top bar's corner on the start page: the search engine, deleting cookies,
  resetting everything Biscotti Web keeps, a proxy (pages, videos and Biscotti Web's own fetches all
  go through it), and a user agent until Biscotti Web closes. The console's Parental Controls hold
  back the same ones they do in the console browser, with the PIN where it offers one. With the
  browser itself restricted, Biscotti Web asks to lift it before any page loads, takes three tries
  at the PIN, and closes on Cancel, a third wrong PIN or a console with no PIN. Developer Tools
  shows but does nothing.
- Saved user names and passwords, as the console browser keeps them. After a login form goes,
  Biscotti Web asks "Save this user name and password?" with Save, Not Now and Never for This Site,
  or "Update password?" when the site and user are saved with another one. The next time a field of
  that site's login form gets focus, the saved login goes in. A site is the login form's own scheme,
  host and port, so a login saved on `https://example.com` doesn't go into `http://example.com`,
  another port, or a frame from another site, and only forms over HTTPS with a certificate that
  checked out get logins saved or filled. A form in a frame from another site than the page's gets
  none, since only the page's certificate is known. Logins saved before this kept only the host name
  and now fill on that host over HTTPS on the usual port. Settings has User Names and Passwords,
  where Save User Names and Passwords turns the offer off (Confirm keeps it) and Delete All User
  Names and Passwords deletes them and the Never sites. They're kept for each Wii U user, in
  `logins.bin` in that user's folder under `sd:/wiiu/biscottiweb/`, sealed with a key made from the
  console's serial number, so the file can't be read on a computer or on another console, though
  anyone with this console and its card can still sign in with them. The proxy's password is kept
  there too, not in `settings.txt`. Up to 256 logins and 256 Never sites, the oldest going first.
  Reset Save Data deletes `logins.bin`. A `logins.bin` that won't open on this console, say a card
  moved from another Wii U, is never written over or deleted, not by Delete All or Reset Save Data
  either: before anything else is saved there, it's renamed to `logins-unopened-<date and
  time>.bin`, and the browser says so. Those files stay until you delete them, and Reset Save Data
  and Delete All say when there are any. Put one back as `logins.bin` on the console it came from to
  get those logins back.
- Ad blocking, in Settings under Enable Developer Tools, off until you turn it on. Block Ads
  downloads EasyList from easylist.to the first time (the line under it shows how far along it is),
  and blocks the requests it lists once it's read. Update List checks for a new one, and Biscotti
  Web checks by itself once a start when the list is older than the 4 days it says it's good for.
  Also Block Trackers adds EasyPrivacy. A failed download keeps the list you had. The lists are by
  The EasyList authors (https://easylist.to/), under GPL-3.0 or CC BY-SA 3.0, and live in
  `sd:/wiiu/biscottiweb/adblock/`; `adblock.txt` is what the filter reads. Only the rules that block
  requests are kept, about 2.8 MB for both lists, and the first start with a new list takes a while
  to read it. Your own `adblock.txt` works too, and stays until you press Update List.
- An About page, from the About bookmark: the name, the version and the commit it was built from,
  what Biscotti Web adds, who made it, and the open-source notices. The notices are NOTICE's text,
  and `test/about-test.py` fails when a library the app links has no entry in it. The Version
  Information line in Settings shows the same version.
- A PDF gets the console browser's message that it can't be shown, and the page stays as it was.
- A `<video>` with controls gets the console browser's own over it, on both screens and at the
  page's zoom: the big play button until it first plays, then the bar along the bottom with play and
  pause, the time, the timeline and the full screen button. Tap the video to bring the bar up or put
  it away, and drag the timeline to seek. One with sound and no picture shows the speaker. A video
  that fails to play asks whether to reload the page.
- A video plays in the page, with the inline controls, the spinner and captions. The full-screen
  player opens when you tap the full screen button on its controls, and when a page puts a video
  without `playsinline` into fullscreen while it plays or starts one in a page that has it there.
  `BISCOTTI_WEB_VIDEO_INLINE=0` goes back to the console browser's rule, where a video without
  `playsinline` goes full screen as it starts playing. A video with no area in the page opens the
  player as it starts: the video of a link to a video file (the file is the page), and a `<video>`
  that is `display: none`, under 64 by 36 pixels, off screen, `visibility: hidden` or not in the
  page. Sound never needs an area. `BISCOTTI_WEB_VIDEO_AREA=0` turns that off. In the player the
  picture fills the TV and the GamePad, with the console browser's bar along the bottom of the
  GamePad: Close, play and pause, the timeline, settings, screen size and Display. Display puts the
  video on the TV alone and the page on the GamePad, with the bar along the top. A tap on the
  picture hides the bar and the next tap brings it back (the left stick press does the same), and
  the bar hides itself after 15 s of playing. A plays and pauses, and plays again from the start
  once it has finished, B closes, X is the Display button (it takes over from the curtain while the
  player is up), L and R skip back 10 s and on 15 s, holding R past half a second asks for double
  speed until it's let go (less on a video too big to play that fast, none on live), and the D-pad
  or the left stick scrubs. The TV says when it's paused, finished or failed. Every page has
  `window.wiiu.videoplayer`: `viewMode` reads and sets whether the video is on the TV alone, `end()`
  closes the player. With the player closed and a video playing, a `viewMode` set or `end()` opens
  the player on that video first (the one in the page's fullscreen, else the first playing one);
  with no video playing nothing opens, `viewMode` reads 0 and `end()` is false. Every call is
  logged. The video element gets `wiiu_videoplayer_end` when it closes. The test page is
  `testpages/media/videoplayer.html`. A page's own full screen (the Fullscreen API) of a `<video>`
  itself opens the player, playing or paused (a paused one shows its picture and Play works there),
  and of a box around a playing video does too; a box around a paused video, or any other element,
  fills the page's view, and B takes it back out. With `BISCOTTI_WEB_PAGE_FULLSCREEN=1` a paused
  video stays in the page and a box around a video with no caption tracks does too.
- A typed array page, `testpages/media/typedarray-boundary.html`, that runs DOMMatrix, AudioBuffer,
  an offline Web Audio render through each node that takes a typed array, the filter responses,
  `decodeAudioData` and a stored value, and logs a `[typedarray]` line for each. It should pass
  with `WEBKIT_TYPED_ARRAY_LE` on and off.
- A WebAssembly page, `testpages/media/wasm.html`, that runs the hand-assembled cases and the loop
  and memory bench from the engine's `bench/wasm.js` and logs `[wasm]` lines. Wasm needs an engine
  built with `JSC_WASM=1` and `WEBKIT_WASM=1` with `WEBKIT_TYPED_ARRAY_LE=1`.
- A feature probe page, `testpages/features/index.html`, linked from the media test index. It tests
  the built-ins and web APIs a page may use, shows each as have, partial, missing or broken, and
  puts a summary and JSON in the log.
- A JS timing page, `testpages/js-tier/index.html`, linked from the media test index. It runs nine
  small kernels (loops, calls, properties, arrays, floats, strings, closures, typed arrays,
  regexps), checks each one's answer and logs a `[js-tier]` line per kernel with its ops per second,
  next to the engine's `js tiers:` line in log.txt. The Test Client's `js-tier` test reads them
  back.
- A video with captions, more than one quality or more than one speed gets a settings button: the
  gear left of CC on the inline bar, and in the HD slot of the full-screen bar, where + opens it
  too. It opens a list of what the video has (Subtitles/CC, Quality, Speed), each with what it's on
  now, and picking one opens its choices: Off or a track; Auto (with what it plays now) or a
  quality, top first; an audio track, by label and language, for a video with two or more; a speed
  from 0.5x to 2x, as far as the video plays; or loop off and on. A or a tap picks, B or a tap
  outside closes the list and leaves the video as it was. CC on a video with two tracks or more
  opens the track list, and with one it turns them off and on. Speed shows for a video that plays at
  other rates, which live doesn't. The last captions, audio and quality you picked on a site are
  kept in `player.txt`, captions turned off with CC or Y included and the next video there starts
  with them. Above the bar's left end the full-screen player has back 10 s and on 10 s for a video
  that seeks, and previous and next when the page has them: a `previoustrack` or `nexttrack` handler
  on `navigator.mediaSession`, or videos marked with the same `data-wiiu-playlist`, which go in the
  order the page made them. A page with a `seekbackward`, `seekforward` or `seekto` handler gets the
  10 s buttons and a tap on the timeline through it, and a page that sets `playbackRate` to 0 holds
  the video still while Speed reads Paused. A video in the page's own full screen shows the exit
  picture on its full screen button, and that, Close or B in the player take the page back out with
  the video where it was.

- The tabs left open come back at the next start, up to six, the one that was showing on top. Only
  the addresses and titles are kept, in `tabs.txt`; the ones that weren't showing load when you
  first switch to them. Pages you went back from aren't kept, and neither is the start page behind a
  restored tab, so Back on one starts out grayed. If the last run didn't end by closing (a crash or
  a power-off), the next start opens the tab that was showing on the start page instead of the page,
  and leaves the other tabs unloaded, so a page that brought the browser down doesn't do it again.
- Holding still on an empty spot of a page asks for a word to find, the same as ZL and ZR together
  with `BISCOTTI_WEB_TILT_SCROLL=0`.
- Delete Cookies asks a second question after it: whether to delete the saved pages and site data
  too. Bookmarks and settings stay.

- The pages you visit are kept in a history list. The console browser has no such screen, so this
  one is built from its pieces: the settings pages' title, scroll bar and corners, with a button for
  each page showing its title and address, and a heading above each day's pages, Today, Yesterday
  and then the date. With the bookmark book open, + opens it. A page, the D-pad and A, or a touch,
  opens it in the current tab. Y on the page the D-pad is on, or a finger held on it for 700 ms,
  asks to remove just that one, and Clear in the right corner or + asks to delete them all. B or
  Back goes back to the book. A page goes in when it finishes loading, once for each address with
  its latest time, and 1,000 are kept, the oldest going first. Pages that aren't on the web, such as
  the start page, aren't kept. The address is kept without a user name and password, without
  anything after a ? or # on a sign-in page (one whose host starts with login, signin, accounts,
  auth, sso or id, or whose path has login, signin, oauth, password or register in it), and without
  the parameters that carry a credential, such as `token`, `code` and `password`, on any page. The
  list is `history.txt` in the user's folder, one for each Wii U user. Reset Save Data deletes it
  too.

Not yet: the rest of the original's screens.

| Button | What it does |
|---|---|
| A | Follows the link or opens the field that has focus |
| B | Back, or cancels a dialog or list |
| D-pad | Moves between links and fields |
| Left stick | Scrolls, and a press hides or shows the toolbar |
| Right stick | Zooms, and a press goes to the fit or zooms in on the block in the middle |
| L / R | Back / forward |
| ZL / ZR | The tab to the left / right. Both together start and end tilt scrolling |
| - / + | Zoom out / in, and + in the bookmark book opens the history list |
| X | Closes the TV's curtain, and letting go opens it again; held a third of a second first, the drum rolls under two spotlights until it comes up, and then the drapes open with a hit and a burst of stars |
| Y | Bookmarks |

## The screensaver

After 30 minutes with no input, both screens go black with the date and the time on them, white,
moving to a new place about every 30 seconds with a short fade. Any button, touch, stick, GamePad
motion or Wii Remote press or move wakes it, and the press or touch that woke it goes no further. A
page's own timers and scripts never count, and a page can't hold it off. A video that plays, inline
or in the full screen player, holds it off. One that is paused, stopped, ended, failed or stuck with
no progress for 30 s doesn't, and audio alone doesn't. The screens dim and power down on the
system's own timers, and the screensaver draws no dimming of its own.

The time comes from the console's clock zone, which carries daylight saving, as 11:12 a.m. with the
weekday and the date after it, in the order the console's region writes it, the way the start page's
clock reads. The console has no 12 or 24 hour setting to read and the weekday is English, so both
stay as the start page has them.

| Switch | What it does |
| --- | --- |
| `IDLE=1` | Turns the screensaver on. It's off by default, like the stock browser. |
| `IDLE_SCREENSAVER_SECONDS` | Seconds with no input before it comes up, 5 to 86400, default 1800. |
| `IDLE_SCREENSAVER_MOVE_SECONDS` | Seconds between moves, 2 to 3600, default 30. |
| `IDLE_PHONE_COMMANDS_WAKE=1` | Counts a command from the phone as input. |
| `IDLE_APD=keep` | Holds auto power-down off while the screensaver shows and audio plays. |

The log says `idle: IDLE=0 ...` (or 1) with every switch at the start, `idle: screensaver shows the
date and time`, `idle: screensaver on at ...`, `idle: clock shows 11:12 a.m., Sat 08/25/2012` each
time the text changes while it's up, `idle: moved to ...`, `idle: held off by video <player>` and
`idle: woke by <input>`. `make unit-test` runs the idle-clock check.

## Wii Remote and Pro Controller

Point a Wii Remote at the TV and a hand shows where it points, with its shadow on the GamePad. On a
page, A clicks what's under the hand the way a tap does, and holding A while you move the remote
scrolls. Holding 1 and 2 together for half a second turns tilt scrolling on: tip the remote to
scroll, and hold 1 and 2 again for off. The remote buzzes softly when the hand goes over a link. B
goes back.

The menus, lists, settings, dialogs and the video player take the remote's buttons as the GamePad's:
the D-pad moves, A picks and B closes. The hand doesn't press anything there, except in the
full-screen player: point at the TV and the bar shows there too, a button lights and the remote
buzzes softly as the hand goes over it, and A or 2 clicks it. On a page the D-pad
hides the hand and moves the focus frame the same as the GamePad's. Point again for the hand. The
Pro Controller and the Classic Controller work like the GamePad's buttons, except that their X
always opens the address field, since the curtain is the GamePad's.

To line the pointer up with your TV, hold - and + together on a Wii Remote for 3 seconds. A cross
shows near each corner of the picture in turn: point at its middle and press A. B cancels. A green
frame means it took, a red one that two points were too close. It's saved as
`wiimote-calibration.txt` in the app's folder on the SD and used from then on.

In `env.txt`, `WIIMOTE=0` leaves the remotes alone, `WIIMOTE_CALIBRATION=0` ignores the saved
calibration and turns the combo off, and `WIIMOTE_RUMBLE=0` stops the buzz. The remote's speaker
stays off.

## The log

`sd:/wiiu/biscottiweb/log.txt` has a stamp and a level letter in front of every line, like `[12.345]
I load: ...`. The number is seconds and milliseconds since the app started, and the letter is I for
a note, W for a warning and E for an error. The first lines say what the console's uptime and local
time were at zero, so a line can be matched to the system log, and whether the card took a write and
how much room it has left. Writes to the card that fail are counted with the error number, and a
save that fails is tried once more. The run before this one is kept as `log.prev.txt`. If the app
aborts or crashes, the call stack goes at the end of `log.txt`, and the screen says the app crashed
and where the log is (`CRASH_CONTEXT=0` leaves a crash to the system). If the main loop stops for 3
s or the engine's for 10 s, a `watchdog` record with every thread's state goes in `log.txt`
(`HEARTBEAT_MAIN_STALL_MS` and `HEARTBEAT_ENGINE_STALL_MS` change those, `HEARTBEAT=0` turns it
off). The `env.txt` lines are logged one by one, then `env: N lines, M unknown, K equal to the
default`. A name nothing reads shows up as a warning with the nearest name that is read, so a typo
is easy to see. A line over 1023 bytes is skipped.

## If something is wrong

Biscotti Web needs Aroma, the app copied to `sd:/wiiu/apps/`, and a network connection to load
pages. The first start writes about 25 MB of fonts into `sd:/wiiu/biscottiweb/data/`, so it takes
longer than the ones after it.

- **Reset.** There are three, from smallest to biggest. Close the app first for the two done by
  hand.
  - Caches and fonts: delete `sd:/wiiu/biscottiweb/data/`. It holds the cache, cookies, what sites
    keep and the fonts, and the app makes it again on the next start. Bookmarks, settings, history,
    open tabs and saved passwords stay.
  - Your own data: Reset Save Data in Settings deletes this user's bookmarks, settings, history and
    open tabs, every cookie and what sites keep, and the saved passwords. Saved passwords this
    console couldn't read stay, in `logins-unopened-*.bin` in the user's folder. Each Wii U user's
    bookmarks, settings, history and tabs are in their own folder, `sd:/wiiu/biscottiweb/user1/` to
    `user12/`, one for each user slot on the console.
  - Everything: delete `sd:/wiiu/biscottiweb/`. That also takes `env.txt`, the logs, the
    screenshots, the downloaded ad list and every user's folder. The app in `sd:/wiiu/apps/` stays.
- **What to send.** `sd:/wiiu/biscottiweb/log.txt` from the run that went wrong, `log.prev.txt` next
  to it if you started the app again since (it keeps only the run before the current one), and
  `env.txt` if you made one. Say what you did before it went wrong and which build you have. Read
  through `log.txt` before you post it.
- **Never share.**
  - `settings.txt`: it holds a proxy's user name as plain text. The password is in `logins.bin`. One
    written by an older Biscotti Web has the password too, until a start has moved it into
    `logins.bin`. The shared one in `sd:/wiiu/biscottiweb/` that a user took over keeps it until a
    start of that user's finds it in their `logins.bin`, usually the start after the move.
  - `tabs.txt`: it holds the full address of every tab, queries included, except a sign-in page's,
    which keeps no query or fragment. A site address's user name and password are never written.
  - `data/`: it holds cookies, which can sign someone in as you.
  - The whole folder, zipped. Send the two logs and `env.txt` instead.

## Building and installing

Set `DEVKITPRO` and build from the app directory (`wiiu/BiscottiWeb` in this repository).

    make

The first build fetches the Biscotti engine. The default build includes both JavaScript JIT tiers
and leaves `BiscottiWeb.wuhb` next to the Makefile. Run `make app` to build the app against the engine
you already built. Use `make JSC_DFG=0 JSC_JIT=1` for the baseline JIT or `make JSC_DFG=0` for the
interpreter alone. Copy `BiscottiWeb.wuhb` to `sd:/wiiu/apps/`. It appears on the Wii U Menu as
Biscotti Web.

The build uses the layout headers in `src/ui/`. The app reads the artwork, sounds and other
browser files from the console's Internet Browser title. For local comparisons, set
`-DBISCOTTI_WEB_PACK_NINTENDO_ASSETS=ON` when configuring the app to pack copies from
`reference/`. Leave it off for distribution. With the option off, the build checks the package
for Nintendo assets.

`make unit-test` runs the Mac checks. `make look-real-check TITLES=<folder>` compares the
artwork and sounds the app reads from a browser title with the packaged copies. Pass the folder
that contains `1001210a/content`.

`make syntax` checks the console sources with devkitPPC. Set `DEPS_PREFIX` if the engine's
dependencies are outside `webkit/build/deps-wiiu`. `make shaders` regenerates
`src/shaders/mii3d.h`. Set `MII3D_CONTENT` to a copy of the console browser's `content` folder
to include its Mii files in `mii-figure-test`.

Biscotti Web keeps its log, cookies and caches in `sd:/wiiu/biscottiweb/`. The log, `log.txt`, has
each page it opens and how the load went. Addresses in it stop at any `?` or `#`, those in what a
page prints too, and a page's title goes in only as its length unless it's an address, so what you
searched for or a token stays out of it.

Each `name=value` line of `sd:/wiiu/biscottiweb/env.txt` becomes an environment variable before the
engine starts, for the engine's switches. `BISCOTTI_WEB_NATIVE_ASSETS=title|packed|auto` picks where
the look comes from: the console's browser title, the wuhb's packed copy, or `auto`, the default,
the title and then the packed copy for anything the title didn't give. The log says which title
opened, or why none did, and for each kind of asset where it came from, how many, how big and how
long it took, then what draws plain. `BISCOTTI_WEB_PACKED_FOLDER=<name>` reads the packed copy from
`sd:/wiiu/biscottiweb/<name>/` instead, a folder laid out like the wuhb's content. The title's art
and sounds Biscotti Web uses are kept in `sd:/wiiu/biscottiweb/look-cache.bin` after the first start
that reads them, about 8 MiB, and later starts read that one file instead of the title's packs while
the title's files keep their sizes. The log says `assets: cache: N assets from the last read of the
title` when it held, and `assets: cache: not used, ...` with the reason when it didn't. Deleting the
file makes the next start read the title again. `BISCOTTI_WEB_LOOK_CACHE=0` reads the title every
start and leaves the file alone. `BISCOTTI_WEB_STOCK_INPUT=0` goes back to both sticks scrolling, B
as Escape, ZL and ZR as page up and down, and no zooming out past the page's width.
`GAMEPAD_STICKS=0` turns off the stick scroll and zoom. `BISCOTTI_WEB_BOOKMARKS=0` leaves the book
out, so Y and the bookmark button do nothing. `BISCOTTI_WEB_SETTINGS=0` leaves settings out and
doesn't read `settings.txt`. `WEBKIT_MEDIA_CONTROLS=0` leaves the video controls out.
`WEBKIT_FULLSCREEN=0` leaves out the full-screen player and the pages' Fullscreen API.
`WEBKIT_VIDEOPLAYER=0` leaves `window.wiiu.videoplayer` off the pages. `WEBKIT_SCREEN_GESTURE=0`
lets a video's play() with no touch or button press behind it take the screen from another video
that plays. `WEBKIT_SCREEN_GUARD=0` turns off the guard that holds the screen where it is when two
videos pass it back and forth more than 4 times in a second. `BISCOTTI_WEB_AUTOPLAY=1` lets WebKit's
own autoplay rule decide what starts by itself. Without it, or with 0, nothing plays until a touch
or a button press the page is handling. `BISCOTTI_WEB_MEDIA_ELEMENTS=0` leaves out the player behind
a page's `<video>` and `<audio>`. `BISCOTTI_WEB_VIDEO_INLINE=0` opens the full-screen player as a
video without `playsinline` starts playing (the console browser's rule); it is 1 by default, which
keeps the video in the page until its fullscreen button or a page's fullscreen of it asks for the
player. Biscotti Web logs `media: videos play in the page, ...` at start.
`BISCOTTI_WEB_VIDEO_AREA=0` stops a video with no area in the page from opening the player: the
video of a link to a video file and a hidden, tiny, off-screen or detached `<video>` play where they
are. The area is a laid-out box of at least 64 by 36 pixels that is visible and inside the view,
measured when the video starts; a `<video>` that only has sound never opens the player. A video that
was handed to the player and comes back keeps the area it had when it was handed over, if the engine
has no render box for it then. Each decision logs `media: element N area W x H at X,Y (shown S, in
viewport V, from player P, rendered R), opens the player` or `plays in the page`, on every play
start. `WEBKIT_FULLSCREEN=0` still leaves out the player, and the fullscreen button does nothing
then. `BISCOTTI_WEB_CONTROLS_WITH_PAGE=0` puts the inline video controls on the app's own layer, not
on the page they were laid out on. `BISCOTTI_WEB_MII=0` doesn't read the console's Mii for the
shell. `BISCOTTI_WEB_MII3D_FIT=scale,face,anchor[,drop]` frames the 3D Mii: pixels per model unit,
the face picture's side in model units, the model height that sits on the toolbar's Mii point, and
how far the face picture drops below the head bone. `7.7,5.5,10,0.8` by default. The Mii holds the
closed book at its chest while it waits, and the bookmarks button swaps it for the open one, which
comes up in front of its face and stays there while the book is open.
`BISCOTTI_WEB_SCRIPT_LIMIT=<seconds>` sets how long one script runs before the browser asks whether
to stop it, 60 by default. Continue waits as long again, and 0 never asks.
`BISCOTTI_WEB_RELEASE_MIB=<MiB>`: a load that starts with more than this in use (300 by default, 0
to 2048) drops the back/forward cache's pages and the memory cache's spare resources once it
finishes, so a heavy page doesn't stay held after you leave it. Back to that page loads it again. 0
keeps them. A load that fails, or a tab that closes, forgets its figure, and a release that doesn't
bring the heap down by 100 MiB doesn't repeat until it has grown that much. The cached pages also go
right after a YouTube watch page starts loading from the address bar, a bookmark, history or a
restored tab, and the first time a video plays on a page since it loaded, each logged as `memory:
<why>, so the cached pages went: ... MiB in use before, ... after`. `BISCOTTI_WEB_RELEASE_MIB=0`
keeps them there too. The question about a page too big for memory goes to the tab whose script the
engine stopped, logged as `out of memory, the page's script was stopped`. When no script was
stopped, memory is only still over the hard line after a release: the log says `memory still over
the hard line after a release, no script was stopped` and the question says the page is using more
memory than the console has room for. On a YouTube watch page (youtube.com, www, m and youtu.be
links, `/watch?v=` and `/shorts/`) the question offers Video Only in place of Reload, which opens
`https://www.youtube.com/embed/<id>` in the same tab with the rest of the address left off. Back
returns to the watch page. Biscotti Web turns on the engine's memory releases
(`WEBKIT_MEMORY_PRESSURE=1`): past 360 MiB in use it drops caches and collects, past 510 MiB it also
drops compiled code and every decoded image, each again every 30 s while still over. The log says
`env: WEBKIT_MEMORY_PRESSURE=1 by default` at start and `memory: soft pressure at ... MiB, freed ...
MiB, ... ms` for each release. `WEBKIT_MEMORY_PRESSURE=0` in env.txt turns them off. A page still
over the hard line after a release gets the console browser's "Try reloading the page?" question
once per load. To see what holds the memory, put `WEBKIT_MEMORY_BREAKDOWN=1` and
`WEBKIT_MEMORY_LOG_S=5` in env.txt (unset, `memory: by kind` comes only at start and around
releases, and `memory: in use` every 10 s). The engine's lines go to the system log, not `log.txt`:
`memory: budget` and `memory: guard at` once at start, `memory: in use` and `memory: by kind` every
5 s, `memory: exhausted` when a hard release left it over the hard line, and `memory: guard stopping
the script` and `memory: guard stop` when the guard stopped a script. The GamePad is read on a
thread of its own every 8 ms in VPAD's tight mode, which keeps every touch sample, and touch points
go through a filter that takes out the stylus's shake. `GAMEPAD_TIGHT=0` reads it once a frame
instead (`VPAD_TIGHT` is the old name and still works), `GAMEPAD_SETTLE=0` keeps the first touch
sample after the stylus lands even when it's far off the next two, `GAMEPAD_FILTER=0` leaves touch
points unfiltered, `GAMEPAD_MEDIAN=0` takes out spikes with a gate (`GAMEPAD_GATE_PX`, 40) instead
of the 3-sample median, `GAMEPAD_FILTER_MINCUTOFF` (1.5 Hz) lower holds a still stylus steadier,
`GAMEPAD_FILTER_BETA` (0.04) higher keeps a fast one from trailing, `GAMEPAD_SAMPLE_MS` (5.56) is
the time between two touch samples of one read, and `GAMEPAD_VELOCITY_MS` (30) is how far back a
lift's speed is worked out over. A page let go of mid-drag glides at that lift speed, a line through
the stylus's points of the last 30 ms, and not at all when it was held still for the last 40 ms.
`GAMEPAD_BISCOTTI_WEB_FLING=0` glides at the last loop's move instead. The `touch:` line for each
lift has both. A drag whose first move past the slop goes over 1.25 times as far along an axis as
across it, with under 13 px across, stays on that axis until the finger goes 26 px off it, and
`GAMEPAD_AXIS_LOCK=0` lets it go any way. `GAMEPAD_TAP_SLOP` is another name for
`BISCOTTI_WEB_TAP_SLOP` (1 to 60, anything else keeps the default), which wins when both are set. A
drag or a glide scrolls whatever scrolls under the finger, a box on the page or the page, and
`GAMEPAD_WHEEL_AT_TOUCH=0` scrolls the page itself as before. The loop runs every 16 ms while a
finger is down or a glide runs, `GAMEPAD_BUSY_LOOP_MS` sets another floor up to 33 and 0 keeps 33
throughout. `GAMEPAD_SCROLL_INDICATORS=0` leaves the indicators off like
`BISCOTTI_WEB_SCROLL_INDICATORS=0`, and `GAMEPAD_DRAG_SCROLL` does nothing here.
`BISCOTTI_WEB_TAP_SLOP=<px>` sets how far a touch moves before it drags, 13 by default (the stock
browser taps through 12 px and scrolls from 14). A drag moves the page's content with the finger. A
`drag.invert` line set to 1 in `settings.txt` moves it against the finger, and
`BISCOTTI_WEB_DRAG_INVERT=1` or `0` here goes over what `settings.txt` says. The left stick takes
the view the way it's pushed, as in every browser: up scrolls toward the top of the page, down
toward the bottom. The log has one `scroll: stick started` or `scroll: drag started` line each time
a push or a drag begins, with which way the view goes. A drag or a glide that pushes into an end of
the page, or at a page with no room to scroll yet, isn't sent to the engine.
`BISCOTTI_WEB_DRAG_EDGE_GUARD=0` sends every move. The log has one `scroll: drag asked the engine`
line for a drag with what it asked, how far the view went and how many moves went the wrong way.
`BISCOTTI_WEB_START_PAGE_ZOOM=1` keeps zoom on the start page. Without it the start page doesn't
zoom, as on the stock browser. `BISCOTTI_WEB_START_PAGE_FIT=0` gives the start page the 980 px
layout zoom every other page has. Without it the start page lays out at zoom 1, so it fills the
GamePad and the TV the way the stock one does. The Wii U Image Share bookmark's service is gone, so
it opens a page saying the servers are offline. An `imageshare.url` line in `settings.txt`, with an
http or https address of up to 2048 characters and no spaces, makes the bookmark open that address
instead, and `BISCOTTI_WEB_IMAGE_SHARE_URL` in `env.txt` goes over it. Anything else is left out,
with the reason in the log, and the offline page shows. The settings screens have no place for it,
so it's set in the file. On the GamePad the page takes the whole screen under the top bar and the
toolbar, the way the console browser draws it. `BISCOTTI_WEB_PAGE_BETWEEN_BARS=1` sits it between
the bars instead, so neither covers it, shrunk to fit with black strips at the sides, and it takes
the bottom too while the toolbar is slid away. `BISCOTTI_WEB_SCROLL_INDICATORS=0` leaves out the
scroll bars along the page's right and bottom edges.

Pages are laid out 980 px wide like the console browser's, so on the GamePad a page pixel is 854 /
980 of a screen pixel at the fit, and on the TV 1280 / 980. `BISCOTTI_WEB_LAYOUT_WIDTH` sets another
width, and `BISCOTTI_WEB_LAYOUT_WIDTH=0` lays pages out at the TV picture's own width (1280 on 720p
and 1080p sets) with no zoom. Under the bars, a page starts at the top bar's bottom and scrolls up
under it, and the start page stays at the top. `BISCOTTI_WEB_PAGE_BELOW_BAR=0` starts every page at
the top of the screen. At the end of its scroll a page on the GamePad goes on up by the toolbar's
height, so its last rows show above the toolbar, and a D-pad focus under the toolbar scrolls up
above it. The TV shows the page as it is. Button faces take their color from the gray ramp the
console projects over the screen, warped by each face's own map, the way the stock combine does.
`BISCOTTI_WEB_PROJECTED_MAPS=0` draws the face art alone, and `all` grays the disabled buttons the
same way. The video player's bar and Image Preview's have the same faces with an add: the ramp goes
on the face art, so the bar is light with a bright edge, as the browser's is.
`BISCOTTI_WEB_BAR_FACES=0` draws the bars' face art alone, which is dark gray. The log says which at
start: `layer: the bars' faces add the projected map to the face art`. A material with a second
plain map puts it on the first the way its combine says: the tab strip's plus button and the
bookmark list's gap marker add it, the page effects take it away, and the select frame's corners
shimmer as the pattern over them turns. `BISCOTTI_WEB_SECOND_MAPS=0` draws the first map alone and
the select frame without its shimmer. The log says which at start: `layer: second maps go on map 0
as their material's combine says`. The video player's spinner draws at the size the browser's does,
about 54 px across on the GamePad and 80 on the TV, with the pattern map the browser multiplies its
tail by. `BISCOTTI_WEB_SPINNER_STOCK=0` draws it at the layout's own size, about 135 px, with no
pattern. The log says which at start: `media: the player's spinner draws at the browser's size with
its pattern map`. `BISCOTTI_WEB_WAITING_SOUND=1` plays the browser's waiting sound, over and over,
once a load has gone on for two seconds, until it ends. It's off by default. A frame with nothing
new on either screen isn't drawn, and the screens keep the last one; the `screen:` lines every 5 s
end with `, N let go with nothing new` for those. While the toolbar's Mii sways, a video plays or
the keyboard is up every frame still draws. `BISCOTTI_WEB_IDLE_FRAMES=0` draws every frame.
`BISCOTTI_WEB_VIDEO_SYNC=1` logs a line a second while a video is up, with the frames where the
picture or the controls were off the page by more than a pixel. It's off by default.

With a `profile.txt` in `sd:/wiiu/biscottiweb/`, even an empty one, every page load starts a
sampling profiler on the engine thread, whether the address was typed, a bookmark or a link, and
`profile-N.bin` for the Nth profile goes next to it when `seconds` are up or the next one starts. A
load within 5 s of a profile's start goes into the same one, so a redirect doesn't split it. Its
lines are `name=value`: `interval`, microseconds between samples (1000); `seconds`, how long a page
is followed, 60 at most (40); `megabytes`, room for the samples (32). The log says `page-mix: page N
start, tab T loading` and `page-mix: page N end after S s at <address>, ...`.
`webkit/webtest/profile.py` reads the files against the app's ELF.

These are on unless set to 0:

| Switch | What it does |
|---|---|
| `BISCOTTI_WEB_REPEAT` | A held D-pad or left stick direction repeats after 15 frames, then every 5 |
| `BISCOTTI_WEB_HISTORY` | Each tab keeps 16 pages back and forward, not the engine's 100 |
| `BISCOTTI_WEB_HISTORY_SCREEN` | The history list: pages are kept as they finish loading, in `history.txt` in the user's folder, and + in the bookmark book opens the list. `0` leaves it out: nothing is kept or read, and `history.txt` stays as it was. On by default. Logs `history: history.txt read, N pages`, `history: open, N pages`, `history: opened <address>`, `history: removed one page, N left`, `history: cleared, N pages deleted` and `history: closed` |
| `BISCOTTI_WEB_OPTION_CAP` | A list shows its first 500 items and says so, and one with nothing to pick says that |
| `BISCOTTI_WEB_FAVORITES` | The start page lists the five bookmarks opened most from the book or the start page |
| `BISCOTTI_WEB_BOOK_FIRST` | The book opens the long way when it's been 7 days since the last time |
| `BISCOTTI_WEB_ASK_ENGINE` | A search with no engine picked asks for one first |
| `BISCOTTI_WEB_SYSTEM_PROXY` | The proxy page says when the console's own proxy is on |
| `BISCOTTI_WEB_CONSOLE_PROXY` | With the proxy page's proxy off, pages, videos and sound, search suggestions, site icons and ad lists go through the proxy in the console's own network settings, bypassing this machine and the local network. The proxy page's proxy wins when it's on. `0` sends them direct. The log's `proxy:` lines say which applies |
| `BISCOTTI_WEB_UA_LOCALE` | The user agents carry the console's language and region |
| `BISCOTTI_WEB_STOCK_UA` | Off unless set to 1. Biscotti Web starts on the console browser's own agent, `Mozilla/5.0 (Nintendo WiiU) AppleWebKit/536.30 (KHTML, like Gecko) NX/3.0.4.2.13 NintendoBrowser/4.3.2.11274.US` with the console's region on the end, and the list shows Wii U selected. Off, it starts on Default (WebKit), the engine's own agent, which overrides nothing. Picking Wii U in the list sends the console browser's agent either way. Pages that sniff for the console browser take it. The log says `user agent:` at start |
| `BISCOTTI_WEB_LANGUAGES` | Every request's Accept-Language and a page's `navigator.language` carry the console's language and region, `en-US` on a US console in English. Off, the engine sends its default, `en-US`. A European console gets its language alone |
| `BISCOTTI_WEB_PROGRESS_STEPS` | The load bars move in steps of 1%, not 5% |
| `BISCOTTI_WEB_DIALOG_MOTION` | Dialogs grow in and shrink or swell out over a dim that fades |
| `BISCOTTI_WEB_STATE_MOTION` | Bar and toolbar buttons play Decide or Unselect as a touch ends, and KeyDecide or KeyInvalid for a GamePad button. The book bar and the image viewer's buttons do the same, and the viewer's bar slides out before it closes. Dialog buttons, Settings' buttons and scroll thumb, the book's slots and edit buttons, the hold menu's rows, the select list's rows and thumb and the Copy, Search, Previous and Next buttons show Select while a finger is on them and play Unselect or Decide after it. The tab strip, the tab button's mark and the TV's load bar and notice board play In and Out, the tab spinner and the board's sheen repeat, and the page bounces at a zoom limit or when B has nothing to go back to. Off, they snap. Logged as `state motion:` lines |
| `BISCOTTI_WEB_PROMPT` | A page's prompt() asks in a dialog with a field |
| `BISCOTTI_WEB_CURTAIN` | The GamePad's X closes a curtain over the TV and opens it again; off, X is the address field. A Pro or Classic Controller's X is the address field either way |
| `BISCOTTI_WEB_CURTAIN_SHOW` | Holding X on the closed curtain for a third of a second plays the show: two spotlights swing in and sweep over the drapes and the drum rolls, on a loop, for as long as X stays down. Letting go is the hit: the roll stops, the drapes open, gold stars are thrown over the page and the spotlights turn to the middle and go back to sweeping until they fade. A shorter press opens the curtain plain, and closing it again ends the show. Off, a held X opens the curtain the plain way. Logged as `curtain:` and `curtain show:` lines, with X's down and up, each sound's voice and each phase |
| `BISCOTTI_WEB_TV_CURTAIN` | Off by default: the page is on the TV from the start and X closes the curtain and opens it again. On (`=1`), as on the stock browser, the TV starts with the curtain closed, the drapes at rest and the "Open/close curtains" hint in the corner, and stays that way until X opens it. The curtain isn't kept between runs either way. Logged as `curtain: open at start` or `curtain: closed at start` |
| `BISCOTTI_WEB_CURTAIN_TRACE=1` | Lines about the curtain show while it plays, for `tools/curtain-trace.py`. The show only starts from a closed curtain: close the curtain with X first (tap it, the drapes shut), then hold X again for a third of a second and keep holding. Each line starts `ctrace` and carries `t`, the ms into the show: `gap <ms>` for every main loop frame over 20 ms, `v <t>:<offset> ...` with the roll voice's frame offset each frame (10 to a line), `wrap` where the offset goes back, `ax <n> in <ms>` for AX's frame callbacks a second, and `capped <n>` when the 20 lines a second ran out. Copy the syslog's lines to a file and run `python3 wiiu/BiscottiWeb/tools/curtain-trace.py syslog.txt`: each stall is `stall` (a gap with the offset standing still), `draw` (a gap with the offset moving) or `AX` (the offset stopped with the frames on time). Add `AUDIO_SOUND_TRACE=1` for the hold alarm's lines. Off unless set, and then nothing is logged or read |
| `BISCOTTI_WEB_BOOK_SPREAD` | The book opens at the spread it was left on |
| `BISCOTTI_WEB_BOOK_MARKS` | Moving a bookmark marks the slot or gap it would go to |
| `BISCOTTI_WEB_BOOK_SWIPE` | Dragging along a page of the book toward the spine turns it, 70 px or more across (`BISCOTTI_WEB_BOOK_SWIPE_PX=<px>` sets it, 1 to 1000); the left page goes right, the right page left. Taps on the book's outer edges turn either way. Logged as `bookmarks: swipe` lines |
| `BISCOTTI_WEB_STICK_TOOLBAR` | Pressing the left stick slides the toolbar away and back |
| `BISCOTTI_WEB_PREDICT` | A page field's keyboard has the word prediction row above the keys |
| `BISCOTTI_WEB_LIVE_TYPING` | What's typed reaches a page's field as it's typed, so the page's own suggestions show under it on the TV, and OK sends only Enter. If the page moves focus, starts a load or leaves no field with focus, the keyboard closes and nothing more is typed |
| `BISCOTTI_WEB_KEYBOARD_ONLY` | A page field's keyboard is only the keys, with the page showing above them on the GamePad. It needs `BISCOTTI_WEB_LIVE_TYPING`, since the field is where the text shows |
| `BISCOTTI_WEB_KEYBOARD_SCROLL` | When a page field opens its keyboard with the keys alone and the field's bottom would sit under the keyboard's top strip (from row 190 of the GamePad's 480 px, where the cursor pad and the Copy and Paste buttons are; the keys start at 230), the page lifts over about 0.25 s so the field's bottom is 12 px above the strip, and settles back when the keyboard goes. It's the page's drawing that moves, so a page already at the bottom lifts too, and a field that's taller than the room keeps its top under the top bar. A field already above the keys leaves the page where it is. The TV's page doesn't move. Off, the page stays put. It needs `BISCOTTI_WEB_KEYBOARD_ONLY`. The lift stops at the 250 px the keys hide. The log says `keyboard: lift` with the field's place, the strip's top and the lift |
| `BISCOTTI_WEB_SUGGEST_ROOM` | With `BISCOTTI_WEB_KEYBOARD_SCROLL`, a single-line field that isn't a password lifts so its bottom is 132 px above the keyboard's strip instead of 12, as far as the top bar allows, so a list of suggestions the page shows under the field as it's typed in shows above the keys and can be tapped. A tap on the page off the field while the keyboard is up gets its mousedown and click first, and the keyboard goes after the click with no answer, so a picked suggestion stays in the field. A tap in the field keeps the keyboard. The log line `keyboard: lift` ends with the room, and a tap off the field says `keyboard: tap on the page off the field`. With 0 the field lifts only the 12 px |
| `BISCOTTI_WEB_ADDRESS_KEYS` | The address is typed with the keys alone, the address field above them showing what's typed with the stock caret, which blinks from the last change. Off by default, `1` turns it on. The log says whether the address uses the keys alone or the full keyboard. |
| `BISCOTTI_WEB_LONE_TAB_X` | The only tab has an X too, and closing it goes back to the start page. On the start page the X still shows, and a tap on it only puts the strip away. The log says `X on the only tab, already at the start page` |
| `BISCOTTI_WEB_WINDOW_CLOSE` | A page's `window.close()` closes its tab on the next loop, the same as the tab's X: the tab on its right shows (the left one for the last), and the only tab goes back to the start page when `BISCOTTI_WEB_LONE_TAB_X` allows it. A tab a page opened itself closes the same way. The page's own rules apply, so a tab you navigated yourself and that has history ignores `window.close()`. The log says `page closed its window`. With 0 the tab stays as it is |
| `BISCOTTI_WEB_POPUP_RULES` | A page's `window.open()` and links with a target open a tab only for a tap, a click or a key on the tab showing. A timer or a load gets no window, and a tab in the background gets none and switches nothing. With six tabs open, a tap that asks for a seventh says "Too many tabs" and the page stays where it is. The log says `window request`. With 0 the page opens up to six tabs on its own and, past that, goes to the address itself |
| `BISCOTTI_WEB_LEAVE_SITE` | A page with unsaved work asks "Leave this site?" before a new address loads, before Back, and before the tab's X closes it. Leave goes on, Cancel stays. A page's own `window.close()` doesn't ask. The log says `leave-site`. With 0 the page goes without asking |
| `BISCOTTI_WEB_ICON_RELOAD_WAIT` | The start page reloads once the last site icon is in, but waits until nothing is touching the GamePad for 2 s and no keyboard, list or hold menu is up. The log says `icons: reload waits` and `icons: reloading the start page`. With 0 it reloads the moment the last icon arrives |
| `BISCOTTI_WEB_TOUCH_MARK` | The TV shows the browser's blue touch mark where the finger is while a drag scrolls the page |
| `BISCOTTI_WEB_DRAG_PAGE` | A drag that starts on a part of the page that takes the finger as the mouse, an element with `touch-action: none` or a `data-gamepad-raw` attribute or inside one (a Leaflet map like OpenStreetMap's), goes to the page as a mouse drag: mousedown where the finger went down once it moves past the tap slop, a mousemove each frame it moves with the button held, and mouseup where it lifts. The page's own handlers move what they move, and the page doesn't scroll or glide for that drag. A drag anywhere else scrolls as before, and a tap is still a click. The log says `touch: drag goes to the page as the mouse` and `touch: page drag let go ... after N moves`, and the touch line ends `-> drag to the page`. With 0 every drag scrolls |
| `BISCOTTI_WEB_SITE_ICONS` | The start page and the book show each bookmark's site icon, fetched once and kept in `icons/`. A fetch past 256 KiB of body or 10 s in all counts as no icon |
| `BISCOTTI_WEB_SOUNDS` | Buttons, tabs, the book and the keyboard make the browser's own sounds |
| `BISCOTTI_WEB_SOUND_TAIL` | Each of the browser's sounds has 64 frames of zeros after it and fades out over its last 4 ms, so the rate conversion never reads stale memory and the sound doesn't stop on a step. A sound goes on an idle voice first, and only cuts one off when both are playing. Each logs as `sounds: <name>, voice <n>`, with `, cut off one still playing` when it took a busy voice |
| `BISCOTTI_WEB_PLAYER_SOUNDS` | The full-screen player's buttons make the stock player's sounds on the GamePad, on the same two voices as the other sounds, so the video's audio never stops for one: starting the video is `SE_SF_TOUCH_ON`, Close is that and then `SE_SF_CANCEL_TOUCHOFF`, the TV button is that and then `SE_SF_SEARCH_TOUCHOFF` at 1.4x (muted in the archive, so silent), B is that and then `SE_SF_PREV`. Pause, seeking, the knob, settings, the size button and the inline controls make none. Each logs as `sounds: <name>` |
| `BISCOTTI_WEB_UI_SOUNDS_EXTRA` | The stock sounds for a touch on a button. The toolbar's buttons play `SE_SF_TOUCH_ON` as the finger lands, where the other buttons play `SE_CMN_TOUCH_ON`; a Settings row, a dialog button and a bookmark or button in the book play the tap too, and a Settings row plays its release sound; a finger that slides off a button before it lifts plays `SE_CMN_TOUCH_CANCEL` (`SE_SF_TOUCHCANCEL` on the toolbar); the Search button makes no release sound; the Settings scroll bar's thumb plays `SE_BAR_SCROLLBAR_SELECT` when touched, a drag or a D-pad scroll clicks `SE_BAR_SCROLL` once each 48 pixels of the page or dialog text, and reaching either end plays `SE_BAR_SCROLL_END` (`SE_BAR_SCROLL_MSG` for a dialog's text). `0` turns all of it off. Each new event goes in the log as `sounds: SE_BAR_SCROLL, extra`, once a second at most. Four more, from their names alone: `SE_SURF_SELECTNG` when a new tab is refused for lack of room, `SE_SF_FAV_PICKUP` when a bookmark is picked up in the book, and `SE_SF_VW_TVNOMI` and `SE_SF_VW_TVNOMI2` when the video player goes to the TV alone and back. The image viewer's zoom buttons play `SE_BAR_BTN_ZOOM_IN_TOUCH_OFF` and `SE_BAR_BTN_ZOOM_OUT_TOUCH_OFF`, the bar's own, and the page's limit sounds at either end (log `viewer: zoom 1.5x, the bar's zoom sound`). Which control plays each in the stock browser is a guess until a run of the stock applet pins it down |
| `BISCOTTI_WEB_AUDIO_CONTROLS` | An `<audio controls>` shows the inline bar over its box: play, the times and the timeline, always up, with no full-screen button. An `<audio>` without `controls` stays hidden, as in the stock browser. Off, no `<audio>` gets a bar |
| `BISCOTTI_WEB_CAPTIONS` | A `<video>`'s showing subtitles or captions track draws its cues over the picture, inline over the video's box and in the full-screen player on both screens: white on 80% black boxes, 5% of the picture's height and never under 16 CSS pixels inline (24 px on the TV, 20 on the GamePad in full screen), wrapped at 80% of the width, three lines a cue at most, kept inside a 5% safe area, and lifted clear of the inline controls and the GamePad's bar while they show. `<b>`, `<i>`, `<u>` and the color classes of `<c>` style the text, and ruby shows its base text alone. Each character takes the first of the console's fonts that has it for the console's language. A video with a `default` track shows it from the start, and one without shows none until the page or CC picks one. In full screen a CC button over the bar's right end and Y turn the cues off and back on to the last track that showed; a video with tracks also gets CC left of the inline bar's full-screen button, which the stock bar doesn't have. The choice isn't kept. Off, nothing is drawn and the player has no CC; the tracks and their cues still work for the page |
| `BISCOTTI_WEB_PAGE_FULLSCREEN` | Off by default: a page's fullscreen of a `<video>`, playing or paused, or of a box around a playing one opens the full-screen player, with the bar on the GamePad. Set to 1 and a fullscreen request on a paused `<video>` stays in the page. Set to 1 and a page that puts an element holding its video into fullscreen, the way a web player with its own controls and captions does, stays in the page: the element fills the view the way WebCore lays it out, with the page's own captions and buttons over the picture. A video that is the fullscreen element itself, has subtitle or caption tracks, or goes full screen from the bar's button opens the player as before |
| `BISCOTTI_WEB_INLINE_SPINNER` | A `<video>` in the page shows the stock spinner at its middle while it waits for data: before its first frame, a seek, a stall. It comes in after 4 s of waiting, or 1 s after a play, turns while the wait lasts, and plays Out to its end when the wait ends. It scales with the video like the pause mark and takes no touches. Off, the page shows none. The full-screen player's spinner plays Out either way |
| `BISCOTTI_WEB_PLAYER_MENU` | A `<video>` with captions, two qualities or more, or speeds past 1 gets the settings button and its lists, on the inline bar and in the full-screen toolbar's HQ slot, and CC with two tracks or more opens the track list. The picks log as `media: <row> set to <choice> on element N`, and a site's captions and quality picks are kept in `player.txt`. Off, the HQ slot steps to the next variant up by bandwidth and logs `HQ: variant 1 to 2 of 3, 1280x720 at 3000000 bps`, shows the Invalid press on a single file or the top variant, and the HD badge follows the picture's height |
| `BISCOTTI_WEB_TOP_BAR_HIT` | The top bar's Close, Settings, Start Page and Stop/Reload buttons take a touch down to row 46 instead of the bar's own 32, a fingertip's reach. It takes 14 pixels from page taps under them, across the buttons' width only. Logs `top bar:`. Off, only the bar's 32 pixels take it |
| `BISCOTTI_WEB_PAD_NAV` | Settings, History, the bookmark book, the picture viewer and the manual work from the Wii Remote, Pro Controller and GamePad buttons. The GamePad's left stick scrolls Settings and History. The D-pad moves a cursor over Settings' buttons and the book's bookmarks, and A uses it. History's cursor starts at the first page showing after a drag or the stick scrolled the list. In the picture viewer the left stick and D-pad pan, -/+ and the right stick zoom. B in a player's list goes back to its settings list. B twice in a row in the manual, the second while the page is giving, closes it. Logs `pad nav:`. Off, those screens take touch and B alone |
| `BISCOTTI_WEB_SETTINGS_BACK` | Back from the Proxy and User Names and Passwords pages returns Settings to where it was scrolled, and asks "Discard the changes you made?" only when what's showing isn't what's kept. Logs `settings back:`. Off, Back returns to the top with no question |
| `BISCOTTI_WEB_DRAW_CACHE` | While something moves on the GamePad, like the 2D Mii's sway or the TV curtain's reminder, the toolbar's and the top bar's quads are kept between frames and only the moving parts are built again. Text in a scale animation, like Settings, History and the book opening, is drawn once at its full size and the picture is scaled. Logs `draw cache:`. Off, the layer builds the toolbar and top bar every frame and draws animated text again as it scales |
| `BISCOTTI_WEB_MII_SWAY` | The toolbar's Mii sways while the page shows and hops when tapped |
| `BISCOTTI_WEB_MII_MOTION` | The 2D Mii moves between the toolbar and the open bookmark book instead of cutting. Tapping the bookmarks button hops it, and then the head springs up and the picture grows from the toolbar's size to the book's over the stock Mii's 35-frame ReadBookMark (77 frames for the long first opening) as the closed book unfolds. In the book it keeps swaying on the stock 200-frame WaitBookMark period. Closing plays the 25-frame CloseBookMark back to the toolbar. Taps never wait on it: Back works at once and the Mii turns around from where it is. Needs `BISCOTTI_WEB_MII_SWAY`. Logs `mii: book opening` and `mii: book closing`. Off, the book cuts in with the open-book Mii standing still |
| `BISCOTTI_WEB_MII3D` | Off unless it's 1. The 2D Mii holds a closed book on the toolbar and an open one in the bookmark book, both in its favorite color. With 1, the Mii on the toolbar and in the book is the browser's own 3D one, read from its title folder at the start, with the account's face picture on its head. It waits, and takes out its book when the book button is pressed. If the files can't be read or the GPU can't draw it, it's the 2D face |
| `BISCOTTI_WEB_AUTH_DIALOG` | A site or proxy that answers 401 or 407 with a Basic or Digest challenge gets the User Authentication dialog: tap User Name or Password to type it, Login sends them and Cancel refuses. The log says each ask with the host and the length of the realm, never a name or password |
| `BISCOTTI_WEB_INFO_DIALOGS` | The page's title bar button opens Page Information with the title, address, a lock for a secure page and the certificate's subject, issuer and dates, scrolling with a drag or the D-pad. A titled message too tall for its box, like the Set User Agent warning, scrolls the same way instead of being cut off. A certificate that doesn't check out asks in the console browser's way, with the error, subject, root CA and dates under the question. Cancel leaves the page that was showing |
| `BISCOTTI_WEB_STOCK_DIALOGS` | The reset confirmation draws as the console browser's DFormat, the text over a blue Reset button and a dark Cancel under it. The search engine question draws as DSelectEngine: the Google and Yahoo! logos side by side with a check on the pick, Left and Right or a tap to move it, and OK to take it. Set to 0 for the plain two-button and one-button dialogs. | 1 |
| `BISCOTTI_WEB_SEARCH_SUGGEST` | A search typed with the search button shows WordSearch over the top of the GamePad: the engine switch, the text with a delete button, and the engine's suggestions for the text so far in two columns of five, with arrows to page through more. A tap on a suggestion searches for it. The text goes to Google or Yahoo! as it is typed, a quarter second after the last key, so it is off unless this is 1. Needs live typing. | 0 |
| `BISCOTTI_WEB_SUSPENDED_TITLE` | A name to show in AppliTitle's balloon over the toolbar's search button, "Search for " and the name and "!", for 9 seconds or until search is tapped. The browser can't ask the system for the suspended software's name, so the balloon only comes up when this is set. | not set |
| `BISCOTTI_WEB_HTTP_ERRORS` | An answer with an HTTP error status (400 and up) and no body shows the error page, `Error Code: 112-1` and the status (112-1404 for a 404) over `Could not display page.`. An answer with a body shows the server's page. With it off, an empty one is a blank page |
| `BISCOTTI_WEB_RIPPLES` | A tap on the page puts the browser's touch ripple, a ring of blue dots that spins out and fades in 25 frames, on the GamePad where the finger landed and on the TV at the same place on the page |
| `BISCOTTI_WEB_CONTROL_RIPPLES` | A tap on one of the GamePad's own buttons (toolbar, tab strip, book, dialogs) puts the smaller ripple, `TouchEffectSDrc`, 10 frames, where the finger landed. The TV doesn't show it. Log `touch: small ripple for Back`, 20 lines at most with the page's ripple lines. `BISCOTTI_WEB_CONTROL_RIPPLES=0` turns it off |
| `BISCOTTI_WEB_LOADING_SCREEN` | The browser's loading screen, its logo and spinner, covers the TV from the start until the first page has loaded or failed, then fades out over 20 frames. The TV's empty progress bar, DummyProgBarTv, is over its top edge until the fade starts. It leaves by itself after 20 seconds |
| `BISCOTTI_WEB_DROPDOWN` | A page's select opens the browser's own list on the GamePad: up to five rows, the chosen one checked, a scroll bar whose thumb can be dragged, and a finger resting on the top or bottom row's edge scrolls a row after 300 ms, then one every 150 ms. Off, it's Biscotti Web's own drawn list |
| `BISCOTTI_WEB_HOLD_MENU` | Holding still on a link, image or video for 525 ms, within 13 px, brings up the long-press menu: one centered box that always shows Open in a New Tab, Image Preview and Play Video in Web Page, with the rows that don't fit what's under the finger dimmed (a link lights row 1, a linked image rows 1 and 2, a video poster row 3). There's no Open Full Screen row. The stock browser treated 500 ms as a tap and opened the menu at 550 ms, and kept the hold through 12 px and dropped it at 14, so 525 ms and 13 px sit between those bounds for the console to tune. A new tab opens behind the one showing |
| `BISCOTTI_WEB_IMAGE_VIEWER` | Image Preview shows the image alone on black over the whole GamePad and the TV, with the viewer's toolbar: Close, zoom out and zoom in (fit, 1.5x, 2x, 3x, 4x), and a drag moves it while zoomed. Copy Image Location puts the image's address on the clipboard that Paste uses, and Display sends the picture to the TV alone with the bar along the GamePad's top (the GamePad shows nothing else), and back. B closes it |
| `BISCOTTI_WEB_IMAGE_DISPLAY` | Image Preview's Display button works. `0` grays it out and the picture stays on both screens |
| `BISCOTTI_WEB_FOCUS_FRAME` | A D-pad press that moves to a link or field puts the browser's focus frame around it on both screens, playing In there. It follows the element as the page scrolls and zooms, and plays Out when focus goes or the page is touched |
| `BISCOTTI_WEB_LINK_SHADE` | A finger on a link puts the browser's dark rounded shade under it on both screens, from the touch until the lift, then it fades over 15 frames. A touch that turns into a drag or a long press takes it away. Logged as `link shade:` |
| `BISCOTTI_WEB_SELECT_FRAME` | A finger on a form control (a field, button, checkbox or select) puts the browser's cyan corner marks around it on the GamePad: In over 4 frames, a shimmer while the finger stays, Out over 10 on the lift. The marks stand 8 px outside the control. Logged as `select frame:` |
| `BISCOTTI_WEB_PAGE_SHADOW` | The browser's drop shadow, a soft dark halo 25 px wide on the GamePad and 50 px on the TV, goes around the page wherever the page leaves an edge of its screen, such as the sides of a page narrower than the screen. It sits under the bars. Logged at start as `page shadow:` |
| `BISCOTTI_WEB_DOUBLE_TAP` | Two taps on the page within 275 ms (from the first lift to the second touch) and 35 px zoom to the block under them, so it fills the GamePad's width with 10 px to spare, up to 1.42x, over 15 frames. Another double tap goes back. Over a link or a field both taps stay clicks. The stock browser zoomed at 250 ms and 30 px and not at 300 ms and 40 px, so 275 ms and 35 px sit between those bounds for the console to tune. The first tap of a pair still reaches the page as a click, where the stock browser sent the page nothing. The page lays out 1280 px wide here, where the stock browser's GamePad page is 980 px at about 0.871 |
| `BISCOTTI_WEB_TEXT_SELECT` | Holding still on plain text, where the long-press menu has nothing, selects the word, and sliding takes in more. Lifting brings up Copy and Search in place of the toolbar. It needs `BISCOTTI_WEB_HOLD_MENU` |
| `BISCOTTI_WEB_STICK_ZOOM` | Pressing the right stick goes back to the fit, or at the fit zooms in on the block in the middle |
| `BISCOTTI_WEB_FIELD_FOCUS` | On by default. `0`: only a tap or A on a page's field brings up the keyboard, so a field that takes focus on its own later doesn't |
| `BISCOTTI_WEB_FORM_CURSOR` | On by default. `0`: A on the sign-in dialog always picks the right-hand button, and the D-pad doesn't move a cursor over its fields and buttons |
| `BISCOTTI_WEB_KEYBOARD_READS` | On by default. `0`: the keyboard doesn't read the GamePad itself while the engine's thread is busy |
| `BISCOTTI_WEB_RESTORE_TABS` | The tabs open when Biscotti Web closes come back at the next start, from `tabs.txt` in `sd:/wiiu/biscottiweb/`: each one's address and title and which one showed, six at most. It's written a few seconds after a tab opens, closes, switches or changes page, and when Biscotti Web closes. A missing or damaged file gives the one start page tab. Reset Save Data deletes it |
| `BISCOTTI_WEB_DEFAULT_BOOKMARKS` | With no `bookmarks.txt`, the book starts with Google, Nintendo, Yahoo!, Wii U Image Share and About, in that order, and they're saved. A book that's there, even an empty one, is left as it is. Reset Save Data puts the five back |
| `BISCOTTI_WEB_HOLD_B` | Holding B for 500 ms on the page closes the tab showing, the same as its X, and the last tab stays unless `BISCOTTI_WEB_LONE_TAB_X` lets it go to the start page. A tap of B goes back as it lifts, not as it goes down. The log says `B held 500 ms` with the tabs open. 500 ms is my pick, since the browser's own isn't known. It needs `BISCOTTI_WEB_STOCK_INPUT` |
| `BISCOTTI_WEB_LOCAL_TEXT` | The browser's own text (Settings, its dialogs and their buttons, the error messages, the keyboard guides and the labels the shell draws) comes out in the console's language, from the browser's message packs: a text that is exactly one the US English pack holds is swapped for that label's text in the pack the language and region pick (`US_French`, `EU_German`, `JP_Japanese` and so on, as the stock browser picks). The packs are read from `browser/messages/` in the content or in `sd:/wiiu/biscottiweb/browser/messages/`, and the build packs them with the other console assets. A language with no pack (Chinese, Korean), a missing pack, or US English leaves the text as it is. The error pages and the page messages (file upload and download refusals, the PDF refusal, the video failure) take the pack's text and its error code heading too; the file type line after a refusal and the no-network balloon stay English. The start page is not translated yet. The Japanese and Russian packs need glyphs the console's font may not have. Logged as `text: the PACK pack, N texts in the console's language, M words two ways` |
| `BISCOTTI_WEB_FOREGROUND_EVENT` | When the browser comes back from the HOME Menu the page showing hears `WiiUForeground` on its window, as in the stock browser. Logged as `foreground: back from the HOME Menu, WiiUForeground fires on the page` |
| `BISCOTTI_WEB_AMIIBO` | Off by default. With `=1` the console's NFC reader runs, read only, for the page showing, which hears `AmiiboInitStart`, `AmiiboInitEnd`, `AmiiboTagSearchStart`, `AmiiboTagDetected`, `AmiiboTagLost` and `AmiiboTagSearchCancel` as events on its window, each with the tag's figure ids in hex (`characterId`, `seriesId`, `numberingId`, `figureType`) as `event.detail` and `event.info` for a detected tag. The event names are the stock browser's; the shape of what they carry and when the stock browser starts the search are my reading, since the page that used them is gone. A tag that is lost starts the search again. Logged as `amiibo:` lines |
| `BISCOTTI_WEB_PER_USER` | Bookmarks, settings, the tabs left open and saved user names and passwords are kept for each Wii U user, in `user1` to `user12` under `sd:/wiiu/biscottiweb/` by the account slot, as the stock browser keeps them. The first user to start with the shared files there takes them over (copied, with the site icons), and a user who comes after starts with nothing. A shared `logins.bin` is moved, not copied, to that same user, or to the first user to start when nobody took the shared files over, so no other user gets those logins or the proxy's password. The log stays shared. Cookies, web storage and the cache are kept for each account by the engine (persistent id, `WEBKIT_ACCOUNT_PROFILES`, on by default), in `data/accounts/` beside the `user` folders; the first account to start takes the shared ones over. With `=0` everyone uses the shared files. Logged as `users: account slot N` and a line saying what the folder started with |
| `BISCOTTI_WEB_FATAL_DIALOG` | A C++ exception that gets out of the browser's loop shows the console's "An unexpected error has occurred. The browser will now close." with OK, saves the tabs and closes. An abort still ends the app at once, since nothing can draw then. The save-full message of the stock browser is not here: its text is in the console's own files. Logged as `fatal: an exception left the loop: ...` |
| `BISCOTTI_WEB_EARLY_SCREEN` | On by default. The loading screen is drawn on the TV as soon as the look is loaded, before the bookmarks, history, logins, ad block and the Mii are read, so the TV isn't blank while they load. `BISCOTTI_WEB_EARLY_SCREEN=0` draws it after the ad block, before the Mii, as the earlier builds did. The log has a `startup:` line at each stage with how long the one before took, and a closing line if the screen came after a stage that takes long. The 20 seconds it may stay for a page count from when the start's work is done |
| `BISCOTTI_WEB_HOME_NIX` | While the loading screen is up (the first page loading, 20 seconds at most) the HOME menu is refused, as in the stock browser, and a press of HOME shows the crossed-out house in the TV's top left corner for about 1.3 seconds with the error sound. The menu comes back when the loading screen goes. Logged as `home: the HOME menu is refused while the loading screen is up`, `home: HOME pressed while it is refused, the sign shows` and `home: the HOME menu is back` |
| `BISCOTTI_WEB_KEYBOARD_GUIDES` | The address and search keyboards carry the system keyboard's word prediction row, as the stock browser's do (not when the keys alone are the keyboard), and a page's password field asks with the console's guide, "Enter Password", not the page's placeholder. Logged as `keyboard: password field, the guide is Enter Password, not the page's placeholder` |
| `BISCOTTI_WEB_APD_NOTICE` | When the console is within a minute of powering down on its own, the TV shows its auto power-down notice, "The Wii U console has not been used for some time and will power down shortly. Press any button on a controller to continue using the console.", fading in and out. The minute is my pick, since the stock browser's lead time is not known. Logged as `power: N s before the console powers down, the notice is up on the TV` |
| `BISCOTTI_WEB_APD_VIDEO` | While a video plays full screen or in the page (any playing media element), the console is asked (IMStartAPDVideoMode) not to power down on its auto power-down timer, when the video starts and every 10 seconds after. Logged as `power: a video plays, the console's auto power-down is asked to wait (IMStartAPDVideoMode)` and `power: the video stopped, ...` |
| `BISCOTTI_WEB_PLAYER_SHOULDERS` | In the full-screen player, ZL steps to the previous video and ZR to the next in a marked playlist, when the GamePad row shows those buttons. The page doesn't get the press. `0` leaves ZL and ZR to the page. Logged as the buttons' own taps are, `media: full-screen player goes to the next element in <list>'s list, N to M` |
| `BISCOTTI_WEB_NET_NOTICE` | A page that fails to load because it can't resolve or reach its host (112-1006, 112-1007) while the console has no connection shows the console's notice, "An Internet connection is required to access websites. Please set up a connection in System Settings.", once until the console is connected again. The error page still loads under it. Logged as `net: the console has no connection, the notice asks for one in System Settings` |
| `BISCOTTI_WEB_STRIP_HOLD` | A tab a page opens by itself (window.open, a link with target=_blank) shows the tab strip until a tap on the page, as the stock browser does. Off, the strip goes away after 2 seconds. Logged as `tabs: a page opened tab N, the strip stays up until a tap on the page` |
| `BISCOTTI_WEB_TILT_SCROLL` | ZL and ZR pressed together start tilt scrolling with the GamePad, as in the stock browser, and again to end it. It starts off every time. The pose the pad is in when it starts is the rest: tip it past 6 degrees and the page scrolls, faster the farther, up to 1,500 px a second. It ends on its own when the player opens or the page isn't showing. One of the two alone still switches tab, after 80 ms with no second press. These two buttons then don't ask for a find term, the hold still does. `0` gives ZL and ZR back to tabs and Find. The Wii Remote's tilt is the framework's `WIIMOTE_TILT_SCROLL`. |
| `BISCOTTI_WEB_LOUPE` | While tilt scrolling is on, the TV has the browser's glowing frame (`LoupeFrame`, a 15 frame fade and a slow pulse) and both screens have the rails down their sides (`LoupeRailDrc`, `LoupeRailTv`). For the first 3 s the TV also shows `Loupe`, the GamePad picture, tipped up or down as far as the pad is from the rest (all the way at 20 degrees). The pulse redraws ten times a second, the fades every frame. Logs `loupe: frame and rails in, the tipping GamePad on the TV for 3 s` and `loupe: frame and rails out`. Needs `BISCOTTI_WEB_TILT_SCROLL`. `BISCOTTI_WEB_LOUPE=0` turns the marks off and leaves tilting as it was |
| `BISCOTTI_WEB_MII_TIPS` | The Mii by the toolbar says one thing a start in the browser's `MiiTipsDrc` balloon, 2 s after the toolbar and a page first show together: New Year's Day gets `Balloon_Time_NewYear`, a start 14 days or more after the last one `Balloon_Time_ComeBack`, the first 20 starts the browser's tips in turn (passing over the ones whose control is off), and later starts `Balloon_Time_Morning` (5 to 10), `Noon` (11 to 13) or `Night` (17 to 21) by the console's clock, or nothing. Two hours into a start brings `Balloon_Time_LongPlay`. The balloon pops in, stays 6 s and goes, sooner on a tap on it or when the toolbar, the page or the keyboard goes. The count lives in `tips.txt` in the user's folder. Logs `tips: start N, Balloon_Tips_History`, `tips: Balloon_Tips_History up for 6 s`, `tips: balloon down, tapped`. `BISCOTTI_WEB_MII_TIPS=0` turns it off. The TV's `MiiTipsTv` isn't drawn |
| `BISCOTTI_WEB_PAGE_FADE` | The page fades out and back in around Back and Forward, growing or shrinking a little as it goes, and fades in when a tab switch shows another tab, by the stock Desk layout's `PrevFadeOut`/`PrevFadeIn`, `NextFadeOut`/`NextFadeIn` and `In`. The page's composited layers, a video say, don't fade and hide only while the page is fully out. Log `page fade: Back, PrevFadeOut then PrevFadeIn` (or Forward, or `tab switch, In`). `BISCOTTI_WEB_PAGE_FADE=0` keeps the page still |
| `BISCOTTI_WEB_MANUAL` | The start page's Manual button opens Biscotti Web's own manual (`manual.html`), over the start page's entry so Back comes back to it. Log `manual: opened from the start page's Manual button`. `BISCOTTI_WEB_MANUAL=0` leaves the button doing nothing (`manual: Manual tapped, BISCOTTI_WEB_MANUAL=0`) |
| `BISCOTTI_WEB_MANUAL_CHROME` | While the manual is up, its own toolbar takes the browser toolbar's place on the GamePad: Contents (Y) opens a list of the manual's headings over a dimmed page, and picking one (A or a tap) scrolls to it. Back (B or L) undoes the last jump and never leaves the manual, and Close goes back to the page it was opened from. The TV shows a key guide of the curtain, Back and forward, and zoom. Logs `manual mode: on`, `manual: Contents open`, `manual: jumped to #<id>`, `manual: Back, <n> jumps left to undo` and `manual: Close`. `BISCOTTI_WEB_MANUAL_CHROME=0` leaves the manual with the browser's own toolbar (`manual chrome: off`) |
| `BISCOTTI_WEB_BITMAP_DIGITS` | The tab count on the toolbar, the page numbers in the bookmark book, and the start page's date and time are set in the browser's own digit fonts, barimonoM and barimonoL, read from the browser title's `initial.oma` (or the packed copy) and drawn from their BFFNT glyph sheets. Only digits and `/ : . + -` are in them, so any text with another character stays in the console's font. `0` leaves all of them in the console's font. The log says `digits:` for each font read, its size, and the start page's two glyph strips, or why a font stays out. |
| `BISCOTTI_WEB_FIND` | With `BISCOTTI_WEB_TILT_SCROLL=0`, ZL and ZR pressed together (one alone still switches tab, after 80 ms with no second press) ask for a term on the keyboard, then outline every place it's on the page, ignoring case, and put Previous and Next along the bottom of the GamePad with how many places there are, as in Next 3/12. They wrap past either end, and 999 is as high as the count goes. B, another page or tab, or a screen coming up ends it. Find isn't in the console browser, so this one is Biscotti Web's own. It needs `BISCOTTI_WEB_STOCK_INPUT`. The log says `find:` with the term's length and the count, never the term |
| `BISCOTTI_WEB_FIND_HOLD` | Holding still on a spot with no link, image, video or word under it asks for the find term, the same as ZL and ZR together. A plain-text word still selects, a field still edits, and a hold during a find does nothing new. The stock browser's long-press menu has three fixed rows and no Find, so Biscotti Web adds it to the hold on empty page instead. It needs `BISCOTTI_WEB_FIND`. Logged as `find: held on nothing at X,Y, asking for a term` |
| `BISCOTTI_WEB_DELETE_STORED` | After Delete Cookies is confirmed, a second question (No or Delete) deletes the saved pages and the data sites keep: web storage, IndexedDB, the memory cache and the disk cache. Cookies are already gone by then, and bookmarks, settings and tabs stay, which Reset Save Data doesn't do. The stock Settings screen has only the two rows, so this sits behind the first. Off, Delete Cookies stops after its own answer. The HSTS list in `hsts.txt` isn't touched. Logged as `settings: cache and site data deleted, cookies and settings kept` or `settings: stored site data kept` |
| `BISCOTTI_WEB_CLEAN_EXIT` | A file named `running` in the data folder is written at start and removed when the browser closes on its own, after the tabs are saved. The "An unexpected error has occurred" exit leaves it. If it's still there at the next start, the last run ended without closing (a crash, that error, or a hang that needed a power-off), so that start opens the tab that was showing on the start page, leaves the other saved tabs unloaded until they're shown, and doesn't load the page that was open. The page that was showing is dropped from the saved tabs. It needs `BISCOTTI_WEB_RESTORE_TABS`; with `BISCOTTI_WEB_RESTORE_TABS=0` it only writes and logs the marker. Off, no file is written. Logged as `run: marker found, the last run did not end cleanly` or `run: marker not found, the last run ended cleanly`, and `run: marker removed` at exit, or `run: marker kept after a fatal exit, the next start opens the start page` |
| `BISCOTTI_WEB_SCREENSHOT=1` | - and + pressed together save the TV's and the GamePad's last frame as PNGs in `sd:/wiiu/biscottiweb/screenshots/`, named with the time, a count and the screen. One of the two alone still zooms, after 80 ms with no second press. It's off unless set, since the read-back of a frame is for test apps so far, and the console browser has no such buttons: its BtnScreenShotTv and BtnScreenShotDrc choose a suspended game's picture to upload. The log says `screenshot:` with the screen, size and file name, never the page |
| `BISCOTTI_WEB_RUMBLE=1` | The GamePad gives a short tick when a toolbar or tab button is pressed and a double one when a page's error shows, never while a video plays or the full-screen player is open, and never twice within 150 ms. It's off unless set, since the console browser never rumbles. The log says `rumble:` with press or error |
| `AUDIO_SOUND_TRACE=1` | A line for each of the browser's sounds as it starts: `sounds trace: SE_BAR_BTN_TOUCH_OFF on voice 1, idle after SE_CMN_TOUCH_ON, state 0, SRC type 1 ratio 0.6667 for 32000 Hz, clip ends as loaded`, with `still playing <name> at frame <n> of <m>, cut` when it took a busy voice, `clip ends CHANGED` when the clip's first or last 64 samples in memory differ from what was loaded, and the most the two voices can reach together when the other one is playing. 250 ms after each sound ends, `sounds trace: <name> on voice <n> over after <ms> ms, <k> AX frame gaps over 6 ms while it played`, with the longest. A 1 ms alarm on the core that loads the sounds logs each time it comes over 8 ms late: `sounds trace: core held <ms> ms while playing <name>, ended at <address>, lr <address>, callers ...`, where the addresses are where the code it interrupted was when interrupts came back on. The start line gives the sound block's physical range and `holdTick`'s address, to line the addresses up with the ELF. Off unless set |
| `BISCOTTI_WEB_SAVED_LOGINS` | After a login form goes, the offer to save its user name and password (Save, Not Now, Never for This Site) or update the password, and a saved login filled in when the form's field gets focus. User Names and Passwords in Settings opens its page. Off, the row is grayed, nothing is offered or filled, and `logins.bin` is still read for the proxy's password. The log has counts only, never a site, user name or password: `logins: logins.bin opened; N saved, N never-for-this-site sites, ...` at start, `tab N: logins: a login form went, asking to save it` (or `update the password`, `already saved`, `not offered, ...`), `logins: saved, N saved`, `logins: password updated`, `logins: not now`, `logins: never for this site, N sites`, `tab N: logins: a login form has focus, filled the saved login`, `logins: all deleted, ...` and `logins: offering to save on` or `off` |
| `BISCOTTI_WEB_ADBLOCK` | Unset or `0`, Block Ads in Settings decides, off until it's checked. `1` turns it on and `off` turns it off, and the checks show grayed. The filter is the engine's, over `sd:/wiiu/biscottiweb/adblock.txt`, which Biscotti Web puts together from the lists it downloads (EasyList, and EasyPrivacy with Also Block Trackers) or which you put there yourself. Biscotti Web comes with no list. A download comes over HTTPS through the app's curl and CA bundle, asks with `If-None-Match` and `If-Modified-Since` when there's a list, gives up after 15 s to connect or 180 s in all, refuses more than 8 MiB or a file whose first line isn't `[Adblock Plus` or `! Title:`, takes the element hiding rules out and is saved through a `.new` file, so the old list stays when anything fails. A list over 4 MB, or one that isn't text, isn't read. The first start with a new list parses it on its own thread, which takes seconds (tens of them for EasyList), and keeps what it made in `data/AdFilter` so the next start loads it in a moment. Each page's host and count go to `adblock-log.txt` in the user's folder, the last 100 pages, and never to the log. The log has `adblock: adblock.txt there, N bytes of at most 4194304, N downloaded lists; ...` at start, `adblock: easylist updated, HTTP 200, N bytes, N rules kept, N element hiding rules dropped, N s` (or `unchanged`, or the error) for each download, `adblock: adblock.txt put together`, `adblock: parsed N KiB, ... N ms on core N; ready N ms after asking, heap N MiB, +N MiB` (or `from the cache, N KiB`) once it's on, `settings: Block Ads on` or `off`, `adblock: Back, the download carries on` (a download keeps going after Settings closes), `adblock: Block Ads off, the download stops`, and `adblock: off, the filter's memory handed back`. There's no per-site allow: the engine only turns the filter on or off for a whole tab. |
| `BISCOTTI_WEB_ADBLOCK_URL`, `BISCOTTI_WEB_ADBLOCK_URL2` | Where EasyList and EasyPrivacy are downloaded from, in place of `https://easylist.to/easylist/easylist.txt` and `.../easyprivacy.txt`, for testing against a server of your own. |
| `BISCOTTI_WEB_COPY_PASTE` | The keyboards for the address, a search, a page's text field, a bookmark's title and address and a proxy's names show Copy and Paste beside the keys. A password, a PIN and a port number never do. The log's `keyboard: ask` line ends with `copypaste=1` or `0` |
| `BISCOTTI_WEB_PARENTAL` | A console whose Parental Controls restrict the browser for the account playing gets the console's question, "Would you like to remove this restriction temporarily?", before any page loads or tab comes back, with only the start page behind it. Remove asks for the PIN, three tries. Cancel, a third wrong PIN, or a restriction with no PIN read each show the console's "restricted by Parental Controls" message and close Biscotti Web. The log says `parental:` with each step, never the PIN. Off, the restriction isn't checked. It reads the same flags as the Settings gates, with or without `BISCOTTI_WEB_SETTINGS` |
| `BISCOTTI_WEB_INLINE_EDIT` | While a page field is edited with the keys alone, the browser's strip sits over the top of the keys on the GamePad with Copy and Paste at the left. Copy keeps all of the field's text and selects it, and "Text is being selected..." comes in at the right until the text changes. Paste puts what was kept at the end of the text, or in place of it while it's selected, as much as the field takes. Copy is grayed out while the field is empty and Paste while nothing is kept. swkbd draws its word suggestions over the same row, so every touch goes to the keys too, and a tap that lifts on a button counts as Copy or Paste only if the text hasn't changed 250 ms later; a changed text is a suggestion pick, logged as `keyboard: suggestion picked`. It needs `BISCOTTI_WEB_KEYBOARD_ONLY` and `BISCOTTI_WEB_LIVE_TYPING`. The log says `inline edit:` with each step and byte counts, never the text |
| `BISCOTTI_WEB_PREMULTIPLIED` | Page icons in the top bar, the tabs and the book stay premultiplied, as the engine and the icon cache hand them over, and draw with the blend of UniversalPanes' P_PremultipliedAlpha, so a faint edge pixel keeps its color. Off, they're made straight and drawn alpha over as before. The Mii's picture takes P_Default's. Logged at start as `spare panes:` |
| `BISCOTTI_WEB_COOKIE_NOTICE` | When a web page has loaded and the engine can't keep cookies on the SD card, because it couldn't read `cookie.jar.db` at start and hasn't managed to since, a dialog says sign-ins may not last to the next start. It shows once a run, and the log says `cookies: not kept on the SD card when a web page loaded`. `=0` keeps the log line and drops the dialog. |

The app icon in `branding/icon.png` is a draft: a blue cup of coffee with a biscottiweb in it, under
a starry sky. `branding/source/icon-512.png` is the larger render for retouching. The wuhb carries
the icon and no boot images, so the menu shows the icon with the name and a launch goes straight to
the app.

## Built with AI assistance

The code and docs here were done with AI help. That doesn't mean I did nothing and let it
vibecode the whole thing unchecked. I directed, reviewed and tested everything in here. This
wasn't thrown together without planning, thought or care.

If you'd rather not run software built that way, that's fair. I'd sooner you knew before you
install anything.

## License

Biscotti Web is GPL-3.0. It links Biscotti, whose video player takes moonlight-wiiu's decoder code,
by GaryOderNichts, a port of Moonlight Embedded, both under GPL-3.0. The full text is in `LICENSE`,
and `NOTICE` lists the third-party components, FFmpeg among them, with their licenses and where
their source is.

## What is here

```
src/main.cpp             the main thread: ProcUI and a frame on both screens every vsync
src/Browser.cpp          the engine thread: the page, the GamePad, the keyboard, dialogs and lists
src/Shell.cpp            the top bar, toolbar, TV bar, dialogs and lists, drawn over the page
src/Scene.cpp            the console browser's layouts, posed and turned into quads for the GPU
src/Layer.cpp            the quads and their textures, handed to the screen
src/Look.cpp             the console browser's look, read through the native assets loader
src/ScrollIndicators.cpp the scroll bars over the page on both screens
src/ScrollMath.h         how a drag and the stick scroll, the page between the bars, the bars' places
src/VideoControls.cpp    the controls over a page's videos
src/Bookmarks.cpp        the bookmarks and their icons, kept on the SD card
src/BookmarkScreen.cpp   the bookmark book on the GamePad
src/Settings.cpp         the search engine, proxy, drag and Image Share address, kept on the SD card, and the user agents
src/LoginStore.cpp       saved logins, the Never sites and the proxy's password, sealed in logins.bin
about.html               the About page template, filled in at configure time using the version from src/AppInfo.h
src/ImageShare.h         which Image Share address opens, and the bookmark addresses the browser answers itself
src/SettingsScreen.cpp   the settings pages on the GamePad
src/Parental.cpp         what the console's Parental Controls hold back
src/LoadScreen.cpp       the loading screen on the TV, and LoadScreenTimer.h when it's up and when the waiting sound plays
src/StartStages.h        the order the engine thread's start runs in and its `startup:` log lines
src/TouchRipple.cpp      the touch ripples over the page on both screens and the small one on the GamePad's buttons, timed by RippleTimer.h
src/LoupePane.cpp        the tilt scrolling marks: LoupeFrame, the rails and the tipping GamePad
src/MiiTipsPane.cpp      the Mii's tips balloon, with MiiTips.h picking what it says and timing it
manual.html         the manual the start page's Manual button opens
src/Dropdown.cpp         a page's select list as DropdownList, placed and scrolled by DropdownModel.h
src/HoldMenu.cpp         the long-press menu, with LongPress.h telling a hold from a tap and HoldMenuModel.h its entries
src/PageShadow.cpp       the drop shadow around the page on both screens, placed by PageShadowModel.h
src/FocusFrame.cpp       the D-pad's frame around the focused element, placed and timed by FocusFrameModel.h
src/LinkShade.cpp        the shade under the link a finger is on, placed and timed by PointerFrameModel.h
src/SelectFrame.cpp      the corner marks around the control a finger is on, on the GamePad
src/DoubleTap.h          when two taps are a double tap, where its zoom goes and the point it scales around
src/SelectionBar.cpp     Copy and Search along the bottom while text is selected
src/TextSelection.h      touch, slide and lift for selecting text, with TabSelection.h the engine's side
src/Clipboard.h          what Copy kept, and selected text cut into search terms
src/ImageViewerScreen.cpp Image Preview, with ImagePreview.h its page, zoom steps and toolbar's touch boxes and ViewerToolbar.cpp the toolbar's pose
src/AuthDialog.h         the sign-in dialog's flow: asks, tries again, hands the engine the answer
src/DialogForm.h         fields and scrolling rows in a dialog, and the page information and certificate text
src/Account.cpp          the Mii name of the user signed in on the console
src/MiiDraw.cpp          the Mii's picture and the 3D Mii's quads, placed where the browser has its Mii
src/MiiBook.cpp          the book the 2D Mii holds, closed on the toolbar and open in the bookmark book, in its favorite color
src/Mii3D.cpp            the 3D Mii: the browser's files read at the start, drawn on the GPU each frame
src/MiiFigure.cpp        the 3D Mii's mesh, its frame from a pose, and when it waits or reads
start.html          the start page
app.cmake                Biscotti Web sources, version, layouts and code-area budgets for mk/webapp
content.cmake            pages, art and other files packaged with the app
Makefile            builds the engine and packages the app
```
