# Switches and settings files

Most people never need these, since the settings you'd change day to day are on the browser's own
Settings screen.

## env.txt

Create `sd:/wiiu/biscottiweb/env.txt` with one `name=value` per line, like `IDLE=1`. The browser
reads it at startup, treats `#` as the start of a comment, and skips any line over 1023 bytes.
[The log](log.md) lists which switches are on each time the browser starts.

### Common ones

All of these are off unless you set them to 1, except `BISCOTTI_WEB_STOCK_UA`, which turns on for
any value other than 0.

| Switch | What it does |
|---|---|
| `IDLE=1` | Turns on the screensaver. Its own switches are [below](#screensaver) |
| `BISCOTTI_WEB_TV_CURTAIN=1` | Starts the TV with the curtain closed, as in the Internet Browser |
| `BISCOTTI_WEB_STOCK_UA` | Starts with the Internet Browser's user agent, for pages that check for it |
| `BISCOTTI_WEB_SEARCH_SUGGEST` | Shows search suggestions as you type. Text goes to Google or Yahoo! as it's typed. Needs `BISCOTTI_WEB_LIVE_TYPING` |
| `BISCOTTI_WEB_AUTOPLAY=1` | Lets WebKit's own rule decide what plays automatically instead of requiring a touch or button press |
| `BISCOTTI_WEB_SCREENSHOT=1` | Pressing - and + together saves both screens as PNGs in `screenshots/` |
| `BISCOTTI_WEB_RUMBLE=1` | Makes the GamePad tick once for a button and twice for an error, never during a video |
| `BISCOTTI_WEB_WAITING_SOUND=1` | Plays the browser's waiting sound once a load has lasted 2 seconds |
| `BISCOTTI_WEB_ADDRESS_KEYS` | Types addresses with just the keys instead of the full-screen keyboard |
| `BISCOTTI_WEB_MII3D` | Shows the Internet Browser's 3D Mii instead of the picture |
| `BISCOTTI_WEB_AMIIBO` | Lets pages hear amiibo events from the NFC reader (read-only) |
| `BISCOTTI_WEB_START_PAGE_ZOOM=1` | Allows zooming on the start page |

### Screensaver

| Switch | What it does | Default |
|---|---|---|
| `IDLE_SCREENSAVER_SECONDS` | Seconds with no input before it starts, 5 to 86400 | 1800 |
| `IDLE_SCREENSAVER_MOVE_SECONDS` | Seconds between moves, 2 to 3600 | 30 |
| `IDLE_PHONE_COMMANDS_WAKE=1` | Does nothing in this app; it's for engine apps that take commands from a phone | 0 |
| `IDLE_APD=keep` | Holds off auto power-down while the screensaver is up and audio is playing | `system` |

### Pages and tabs

From here through Memory, any switch listed by name alone or with a 0 is on by default, and 0 turns
it off. Rows shown with a 0 describe what happens when it's off, while switches that take other
values explain what they accept.

| Switch | What it does |
|---|---|
| `BISCOTTI_WEB_RESTORE_TABS=0` | Stops open tabs from coming back on the next start |
| `BISCOTTI_WEB_CLEAN_EXIT` | After a run that didn't close cleanly, the tab that was showing opens on the start page |
| `BISCOTTI_WEB_HISTORY_SCREEN` | Enables the history list. When off, nothing is kept or read |
| `BISCOTTI_WEB_HISTORY` | Caps each tab's Back and Forward list at 16 pages. When off, the limit is 100 |
| `BISCOTTI_WEB_BOOKMARKS=0` | Leaves out the bookmark book |
| `BISCOTTI_WEB_DEFAULT_BOOKMARKS` | Gives a first start Google, Nintendo, Yahoo!, Wii U Image Share, and About |
| `BISCOTTI_WEB_FAVORITES` | Lists five bookmarks on the start page, chosen from the ones opened most often and most recently |
| `BISCOTTI_WEB_SITE_ICONS` | Shows each bookmark's site icon |
| `BISCOTTI_WEB_ICON_RELOAD_WAIT` | Makes the start page wait 2 seconds with no touch before showing new icons |
| `BISCOTTI_WEB_LONE_TAB_X` | Shows an X on the only open tab too, which goes to the start page |
| `BISCOTTI_WEB_STRIP_HOLD` | When a page opens a tab, keeps the tab strip up until you tap the page |
| `BISCOTTI_WEB_POPUP_RULES` | Only lets the visible tab open a new tab, and only from a tap, click, or key |
| `BISCOTTI_WEB_WINDOW_CLOSE` | Lets a page's `window.close()` close its tab |
| `BISCOTTI_WEB_LEAVE_SITE` | Asks before you leave a page with unsaved work |
| `BISCOTTI_WEB_HTTP_ERRORS` | Shows the error page instead of a blank one for an HTTP error with no body |
| `BISCOTTI_WEB_NET_NOTICE` | Tells you to set up a connection if a load has none |
| `BISCOTTI_WEB_PROMPT` | Shows `prompt()` in a dialog |
| `BISCOTTI_WEB_AUTH_DIALOG` | Shows a sign-in dialog when a site or proxy asks for one |
| `BISCOTTI_WEB_INFO_DIALOGS` | Shows page and certificate details, with scrolling when they're long |
| `BISCOTTI_WEB_OPTION_CAP` | Caps a list at its first 500 items |
| `BISCOTTI_WEB_FIND` | Enables Find on the page |
| `BISCOTTI_WEB_FIND_HOLD` | Holding an empty spot asks for text to find. Needs `BISCOTTI_WEB_HOLD_MENU` |
| `BISCOTTI_WEB_MANUAL=0` | Makes the start page's Manual button do nothing |
| `BISCOTTI_WEB_MANUAL_CHROME=0` | Shows the manual with the browser's own toolbar |
| `BISCOTTI_WEB_FOREGROUND_EVENT` | Sends `WiiUForeground` to pages after the HOME Menu |
| `BISCOTTI_WEB_SCRIPT_LIMIT=<seconds>` | How long a script runs before you're asked to stop it (60 by default, 0 never asks) |
| `BISCOTTI_WEB_IMAGE_SHARE_URL` | Sets the address the Image Share bookmark opens, overriding `settings.txt` |

### Settings, users and passwords

| Switch | What it does |
|---|---|
| `BISCOTTI_WEB_SETTINGS=0` | Leaves out Settings and skips reading `settings.txt` |
| `BISCOTTI_WEB_PER_USER` | Gives each Wii U user their own data. When off, everyone shares |
| `WEBKIT_ACCOUNT_PROFILES` | Does the same for cookies, site data, and the cache. Neither switch changes the other |
| `BISCOTTI_WEB_PARENTAL` | Asks for the PIN when the browser is restricted by Parental Controls |
| `BISCOTTI_WEB_SAVED_LOGINS` | Enables saving and filling passwords |
| `BISCOTTI_WEB_COOKIE_NOTICE` | Warns when cookies can't be kept on the SD card |
| `BISCOTTI_WEB_DELETE_STORED` | Makes Delete Cookies also ask about saved pages and site data |
| `BISCOTTI_WEB_ADBLOCK` | When unset or 0, the Settings screen decides. `1` turns ad blocking on and `off` turns it off |
| `BISCOTTI_WEB_ADBLOCK_URL`, `BISCOTTI_WEB_ADBLOCK_URL2` | Sets where EasyList and EasyPrivacy come from, for testing |
| `BISCOTTI_WEB_CONSOLE_PROXY` | Uses the console's own proxy when the one in Settings is off |
| `BISCOTTI_WEB_SYSTEM_PROXY` | Shows on the proxy page when the console's proxy is on |
| `BISCOTTI_WEB_SETTINGS_BACK` | Keeps your place on Back and asks before dropping changes |
| `BISCOTTI_WEB_ASK_ENGINE` | Asks which search engine to use on the first search |
| `BISCOTTI_WEB_UA_LOCALE` | Uses the console's language and region for user agents in Settings that name them |
| `BISCOTTI_WEB_LANGUAGES` | Requests pages in the console's language |
| `BISCOTTI_WEB_LOCAL_TEXT` | Shows the browser's own text in the console's language |

### Buttons and touch

| Switch | What it does |
|---|---|
| `BISCOTTI_WEB_STOCK_INPUT=0` | Makes both sticks scroll, maps B to Escape, and makes ZL and ZR page up and down |
| `BISCOTTI_WEB_REPEAT` | Holding a direction repeats |
| `BISCOTTI_WEB_HOLD_B` | Holding B closes the tab. Needs `BISCOTTI_WEB_STOCK_INPUT` |
| `BISCOTTI_WEB_TILT_SCROLL=0` | Pressing ZL and ZR together asks for text to find instead of tilt scrolling |
| `BISCOTTI_WEB_LOUPE=0` | Hides the frame and rails on the screens during tilt scrolling |
| `BISCOTTI_WEB_STICK_TOOLBAR` | Pressing the left stick hides or shows the toolbar |
| `BISCOTTI_WEB_STICK_ZOOM` | Pressing the right stick zooms to fit or to the block in the middle |
| `BISCOTTI_WEB_PAD_NAV` | Enables button controls in Settings, history, bookmarks, the image viewer, and the manual |
| `BISCOTTI_WEB_CURTAIN` | X controls the curtain. When off, X focuses the address field and `BISCOTTI_WEB_TV_CURTAIN` does nothing |
| `BISCOTTI_WEB_CURTAIN_SHOW` | Holding X to open the curtain plays the show |
| `BISCOTTI_WEB_HOLD_MENU` | Enables the menu when you hold a link, image, or video |
| `BISCOTTI_WEB_TEXT_SELECT` | Holding text selects it. Needs `BISCOTTI_WEB_HOLD_MENU` |
| `BISCOTTI_WEB_IMAGE_VIEWER` | Enables Image Preview. Needs `BISCOTTI_WEB_HOLD_MENU` |
| `BISCOTTI_WEB_IMAGE_DISPLAY` | Enables Image Preview's Display button |
| `BISCOTTI_WEB_DOUBLE_TAP` | Double-tapping zooms the page |
| `BISCOTTI_WEB_DRAG_PAGE` | Sends a drag on something like a map to the page as a mouse drag |
| `BISCOTTI_WEB_DROPDOWN` | Opens a page's list using the Internet Browser's own dropdown |
| `BISCOTTI_WEB_TOP_BAR_HIT` | Lets top bar buttons accept touches 14 pixels below the bar |
| `BISCOTTI_WEB_BOOK_SWIPE` | Swiping turns pages in the bookmark book |
| `BISCOTTI_WEB_BOOK_SWIPE_PX=<px>` | How far that swipe must travel, 1 to 1000 (70 by default) |
| `BISCOTTI_WEB_BOOK_SPREAD` | Opens the bookmark book where you left off |
| `BISCOTTI_WEB_BOOK_MARKS` | Shows where a bookmark will go while you're moving it |
| `BISCOTTI_WEB_TAP_SLOP=<px>` | How far a touch moves before it's a drag, 1 to 60 (13 by default). Same as `GAMEPAD_TAP_SLOP`, and this one wins |
| `BISCOTTI_WEB_DRAG_INVERT=1` | Moves the page opposite to your finger when dragging. Overrides `settings.txt` |
| `BISCOTTI_WEB_DRAG_EDGE_GUARD=0` | Still sends a drag into the end of the page to the engine |

These switches change how the GamePad is read, and they work in the engine's other apps too.

| Switch | What it does | Default |
|---|---|---|
| `GAMEPAD_STICKS=0` | Stops the sticks from scrolling or zooming | 1 |
| `GAMEPAD_TIGHT=0` | Reads the GamePad once a frame instead of every 8 ms (`VPAD_TIGHT` is the old name) | 1 |
| `GAMEPAD_FILTER=0` | Leaves touch points unfiltered | 1 |
| `GAMEPAD_FILTER_MINCUTOFF` | In Hz. Lower values hold a still stylus steadier | 1.5 |
| `GAMEPAD_FILTER_BETA` | Higher values keep a fast stylus from trailing | 0.04 |
| `GAMEPAD_MEDIAN=0` | Removes spikes by distance instead of a 3-sample median | 1 |
| `GAMEPAD_GATE_PX` | That spike distance | 40 |
| `GAMEPAD_SETTLE=0` | Keeps the first touch sample even when it's far from the next two | 1 |
| `GAMEPAD_SAMPLE_MS` | Milliseconds between two touch samples | 5.56 |
| `GAMEPAD_VELOCITY_MS` | How far back a flick's speed is calculated over | 30 |
| `GAMEPAD_BISCOTTI_WEB_FLING=0` | Makes a flick glide at the last move's speed | 1 |
| `GAMEPAD_AXIS_LOCK=0` | Stops a drag from locking straight up or across | 1 |
| `GAMEPAD_WHEEL_AT_TOUCH=0` | Scrolls the page on a drag instead of the box under your finger | 1 |
| `GAMEPAD_BUSY_LOOP_MS` | Shortest loop interval while a finger is down, up to 33 | 16 |
| `GAMEPAD_SCROLL_INDICATORS=0` | Same as `BISCOTTI_WEB_SCROLL_INDICATORS=0` | 1 |
| `WIIMOTE` | Set to 0 to leave Wii Remotes alone | 1 |
| `WIIMOTE_CALIBRATION=0` | Ignores saved calibration and disables - and + for calibrating | 1 |
| `WIIMOTE_RUMBLE=0` | Disables the buzz over links | 1 |
| `WIIMOTE_TILT_SCROLL` | Set to 0 to turn off tilt scrolling with the Wii Remote | 1 |

`GAMEPAD_DRAG_SCROLL` does nothing in this app.

### The keyboard

| Switch | What it does |
|---|---|
| `BISCOTTI_WEB_LIVE_TYPING` | Sends text to a page's field as you type it |
| `BISCOTTI_WEB_KEYBOARD_ONLY` | Shows only the keys for a page's field, with the page above. Needs `BISCOTTI_WEB_LIVE_TYPING` |
| `BISCOTTI_WEB_KEYBOARD_SCROLL` | Lifts the page so the keys don't cover the field. Needs `BISCOTTI_WEB_KEYBOARD_ONLY` |
| `BISCOTTI_WEB_SUGGEST_ROOM` | Lifts it further so a list under the field shows too |
| `BISCOTTI_WEB_INLINE_EDIT` | Places Copy and Paste over the keys. Needs `BISCOTTI_WEB_KEYBOARD_ONLY` |
| `BISCOTTI_WEB_COPY_PASTE` | Shows Copy and Paste on the other keyboards (never for a password, PIN, or port) |
| `BISCOTTI_WEB_PREDICT` | Enables word prediction for a page's field |
| `BISCOTTI_WEB_KEYBOARD_GUIDES` | Enables word prediction for addresses and searches, plus the console's own password guide |
| `BISCOTTI_WEB_FIELD_FOCUS` | Only a tap or A opens the keyboard. When off, a field the page focuses within 800 ms of one also opens it |
| `BISCOTTI_WEB_FORM_CURSOR` | Lets the D-pad move across the sign-in dialog |
| `BISCOTTI_WEB_KEYBOARD_READS` | Lets the keyboard read the GamePad itself while the engine is busy |

### Video and sound

| Switch | What it does |
|---|---|
| `BISCOTTI_WEB_MEDIA_ELEMENTS=0` | Disables all video and audio playback |
| `WEBKIT_MEDIA_CONTROLS=0` | Leaves out the video controls |
| `WEBKIT_FULLSCREEN=0` | Leaves out the full-screen player and the Fullscreen API |
| `WEBKIT_VIDEOPLAYER=0` | Leaves `window.wiiu.videoplayer` off pages |
| `BISCOTTI_WEB_VIDEO_INLINE=0` | Sends any video without `playsinline` full screen as soon as it starts |
| `BISCOTTI_WEB_VIDEO_AREA=0` | Keeps a video with no visible area in the page (cutoff is 64 by 36 pixels) |
| `BISCOTTI_WEB_PAGE_FULLSCREEN=1` | Off by default. Lets a page's own player fill the screen inside the page instead of the full-screen player, though a video with captions may still open it |
| `BISCOTTI_WEB_PLAYER_MENU` | Shows the settings button for captions, audio, quality, speed, and loop |
| `BISCOTTI_WEB_CAPTIONS` | Enables captions and subtitles |
| `BISCOTTI_WEB_AUDIO_CONTROLS` | Shows a control bar for `<audio controls>` |
| `BISCOTTI_WEB_INLINE_SPINNER` | Shows a spinner on an in-page video while it waits |
| `BISCOTTI_WEB_PLAYER_SHOULDERS` | Maps ZL and ZR to the previous and next video |
| `BISCOTTI_WEB_CONTROLS_WITH_PAGE=0` | Draws controls on the app's layer instead of the page's |
| `WEBKIT_SCREEN_GESTURE=0` | Lets an auto-starting video take the screen from one that's playing |
| `WEBKIT_SCREEN_GUARD=0` | Lets two videos pass the screen back and forth without limit |
| `BISCOTTI_WEB_APD_VIDEO` | Holds off auto power-down while a video plays |
| `BISCOTTI_WEB_SOUNDS` | Plays the browser's button sounds |
| `BISCOTTI_WEB_UI_SOUNDS_EXTRA` | Adds extra sounds: touches, slides off a button, and scroll ticks |
| `BISCOTTI_WEB_PLAYER_SOUNDS` | Plays the full-screen player's button sounds |
| `BISCOTTI_WEB_SOUND_TAIL` | Fades each sound out at its end so it doesn't click |

### Look and motion

| Switch | What it does |
|---|---|
| `BISCOTTI_WEB_LAYOUT_WIDTH=<px>` | How wide pages are laid out, 320 to 4096 (980 by default, 0 for the TV picture's width) |
| `BISCOTTI_WEB_START_PAGE_FIT=0` | Uses that width for the start page too, so it doesn't fill the screen |
| `BISCOTTI_WEB_PAGE_BETWEEN_BARS=1` | Off by default. Places the page between the GamePad's bars instead of under them |
| `BISCOTTI_WEB_PAGE_BELOW_BAR=0` | Starts pages at the top of the screen instead of below the top bar |
| `BISCOTTI_WEB_SCROLL_INDICATORS=0` | Hides scroll bars over the page |
| `BISCOTTI_WEB_LOADING_SCREEN` | Shows the loading screen on the TV |
| `BISCOTTI_WEB_EARLY_SCREEN=0` | Shows the loading screen later during startup |
| `BISCOTTI_WEB_HOME_NIX` | Blocks HOME while the loading screen is up, for 5 seconds at most |
| `BISCOTTI_WEB_APD_NOTICE` | Shows a notice on the TV when the console is about to power down |
| `BISCOTTI_WEB_FATAL_DIALOG` | Shows a message before closing when an error forces the browser to quit |
| `BISCOTTI_WEB_STOCK_DIALOGS` | Styles the reset and search engine prompts like the Internet Browser's |
| `BISCOTTI_WEB_BITMAP_DIGITS` | Uses the Internet Browser's digits for the clock, tab count, and page numbers |
| `BISCOTTI_WEB_FOCUS_FRAME` | Draws the frame around what the D-pad is on |
| `BISCOTTI_WEB_LINK_SHADE` | Shades links when you touch them |
| `BISCOTTI_WEB_SELECT_FRAME` | Draws marks around a field or button you touch |
| `BISCOTTI_WEB_RIPPLES` | Shows a ripple where you tap the page |
| `BISCOTTI_WEB_CONTROL_RIPPLES=0` | Disables the ripple on the GamePad's own buttons |
| `BISCOTTI_WEB_TOUCH_MARK` | Shows your finger on the TV while you scroll |
| `BISCOTTI_WEB_PAGE_SHADOW` | Draws the shadow around the page |
| `BISCOTTI_WEB_PAGE_FADE=0` | Disables the fade on Back, Forward, and tab switches |
| `BISCOTTI_WEB_DIALOG_MOTION` | Animates dialogs moving in and out |
| `BISCOTTI_WEB_STATE_MOTION` | Animates buttons, tabs, and load bars |
| `BISCOTTI_WEB_PROGRESS_STEPS` | Moves load bars in 1% steps instead of 5% |
| `BISCOTTI_WEB_BOOK_FIRST` | Opens the book the long way the first time and every 7 days |
| `BISCOTTI_WEB_MII=0` | Hides the Mii |
| `BISCOTTI_WEB_MII_SWAY` | Makes the Mii sway, and hop when tapped |
| `BISCOTTI_WEB_MII_MOTION` | Moves the Mii to the bookmark book and back. Needs `BISCOTTI_WEB_MII_SWAY` |
| `BISCOTTI_WEB_MII_TIPS=0` | Keeps the Mii silent |
| `BISCOTTI_WEB_MII3D_FIT=scale,face,anchor[,drop]` | Controls how the 3D Mii is framed (`7.7,5.5,10,0.8` by default) |
| `BISCOTTI_WEB_LAST_GAME=0` | Leaves [last-game.txt](files.md) alone at startup. BiscottiCompanion still writes it if it's installed |
| `BISCOTTI_WEB_SUSPENDED_TITLE` | Sets a name for the "Search for" balloon over the search button (unset by default). It's used instead of the last game's name, even with `BISCOTTI_WEB_LAST_GAME=0` |
| `BISCOTTI_WEB_NATIVE_ASSETS=title\|packed\|auto` | Chooses where the look comes from: the Internet Browser, a copy in the app, or `auto` (the first, then the second) |
| `BISCOTTI_WEB_PACKED_FOLDER=<name>` | Reads that copy from `sd:/wiiu/biscottiweb/<name>/` |
| `BISCOTTI_WEB_LOOK_CACHE=0` | Reads the look's files on every start instead of using `look-cache.bin` |

These switches are for comparing how things draw, and all are on by default:
`BISCOTTI_WEB_PROJECTED_MAPS=0` (`all` includes disabled buttons), `BISCOTTI_WEB_BAR_FACES=0`,
`BISCOTTI_WEB_SECOND_MAPS=0`, `BISCOTTI_WEB_SPINNER_STOCK=0`, `BISCOTTI_WEB_PREMULTIPLIED`,
`BISCOTTI_WEB_DRAW_CACHE`, and `BISCOTTI_WEB_IDLE_FRAMES=0` (which draws every frame even when
nothing has changed). `BISCOTTI_WEB_VIDEO_SYNC=1` logs how far a video's picture is from its page.

### Memory

| Switch | What it does | Default |
|---|---|---|
| `BISCOTTI_WEB_RELEASE_MIB=<MiB>` | A load that starts with more than this in use drops the pages kept for Back once it finishes (0 keeps them, 2048 max) | 300 |
| `WEBKIT_MEMORY_PRESSURE=0` | Skips releasing memory when it runs low. When on, caches are released past 360 MiB, and compiled code and decoded images past 510 MiB | 1 |

When a page is too big for the console, Biscotti Web asks whether you want to reload it. On a
YouTube watch page, it also offers Video Only, which opens just the video.

The logging switches are in [the log](log.md).

## settings.txt

The Settings screen writes this file in your user folder. It supports two extra lines that have no
place on screen. Change any setting first so the file exists, then close the app and add them below
its first line:

- `drag.invert`, a tab, then `1`: dragging moves the page opposite to your finger.
  `BISCOTTI_WEB_DRAG_INVERT` overrides this either way.
- `imageshare.url`, a tab, then an http or https address: sets what the Wii U Image Share bookmark
  opens (up to 2048 bytes, with no spaces).
