# Using Biscotti Web

This covers everything the browser does and what every button is for. The start page's Manual button
opens a shorter version on the console.

## Getting around

- Tap the address field to type an address or a search. If you leave off the
  `http://`, the browser adds it, and it searches for anything that isn't an address.
- Tap to click, drag to scroll, and flick to keep scrolling. A double tap zooms in on the block
  under your finger, and another one zooms back out. On a link or field, a double tap is just a tap.
- Hold a link, image, or video for a menu with Open in a New Tab, Image Preview, and Play Video in
  Web Page. Rows that don't fit what you held are dimmed.
- Hold a word to select it, slide to select more, then pick Copy or Search. Copied text is kept
  until the app closes.
- Hold an empty spot to find text on the page. Previous and Next step through the matches,
  and B ends the search.
- On the start page, the top bar has Close and Settings. Everywhere else it has the start page
  button and stop or reload. Tap a page's title to see its address and certificate.
- When you move with the D-pad, both the GamePad and the TV draw a frame around what you're on.

## Tabs

You can have up to six tabs open. The tab button shows how many there are, and brings up the strip
where you pick, close, or add one. A page can only open a tab when you tap, click, or press a key.

Your open tabs come back at the next start. The one you were looking at loads right away, and the
others load when you first switch to them. Their Back and Forward pages don't come back. After a
crash or a power-off, the tab that was showing opens on the start page, so a page that took the
browser down doesn't do it again.

## Bookmarks and history

- Y or the toolbar's bookmark button opens the book, 16 pages of 5. Turn
  pages with L and R, the side tabs, or a swipe toward the spine.
- Tap a bookmark to open it, or tap its corner to edit or delete it. Hold one to move it. The button
  along the bottom adds the page you're on.
- Press + in the book to open your history. It's sorted by day and holds up to 1,000 pages. Press Y
  or hold your finger on a page to remove it. Clear or + removes them all, along with the ad block
  counts and the player's picks. Both ask first.
- Your history leaves out user names, passwords, everything after `?` or `#` on a sign-in page, and
  parameters like `token` and `code` on any page.
- The Wii U Image Share bookmark says the service is gone, unless you set an address for it in
  [settings.txt](settings.md#settingstxt).

## Video

Videos play in the page, with their own controls. The full screen button opens the player. The
player also opens for a video with no visible area in the page, like a link straight to a video
file.

- Tap the picture to hide or show the bar. It hides by itself after 15 seconds of playing.
- Display puts the video on the TV alone and the page on the GamePad.
- The settings button lists what the video has: Subtitles/CC, Audio, Quality, Speed (0.5x to 2x) and
  Loop. Your captions, audio and quality picks are kept for each site.
- Nothing plays by itself until you touch the page or press a button.

| In the player | What it does |
|---|---|
| A | Plays or pauses. Once the video is finished, plays it again from the start |
| B | Closes the player |
| X | Turns Display on or off |
| Y | Turns captions on or off |
| + | Opens the settings list |
| L / R | Skips back 10 seconds / forward 15 |
| Hold R | Plays at double speed until you let go. A video too big for that speeds up less, and live video doesn't speed up |
| ZL / ZR | Plays the previous / next video, when the page has them |
| D-pad, left stick, left and right | Move through the video |
| Left stick press | Hides or shows the bar |

## Settings

Open these from the corner of the top bar on the start page.

- **Search engine:** Google or Yahoo!.
- **Delete Cookies:** also asks a second question, about saved pages and site data. Your bookmarks
  and settings stay.
- **Reset Save Data:** see [resetting](files.md#resetting).
- **Proxy:** used for pages, videos, and the app's own downloads. When it's off, the console's own
  proxy setting applies.
- **User agent:** applies to every tab until the app closes.
- **User Names and Passwords:** turns the offer to save on or off, or deletes what's saved.
- **Block Ads:** off until you turn it on. The browser downloads EasyList from easylist.to. Once
  that list expires, it gets a new one the next time it starts. A list that doesn't say when it
  expires lasts 4 days. Also Block Trackers adds EasyPrivacy. Both lists are by The EasyList
  authors, under GPL-3.0 or CC BY-SA 3.0.
- **Developer Tools:** it's on the screen, but it does nothing.

The console's Parental Controls hold back the same rows as in the Internet Browser. When the browser
itself is restricted, Biscotti Web asks for the PIN before it opens a site, and closes after three
wrong tries.

## Saved passwords

After you sign in to a site, Biscotti Web offers to save your user name and password. You can also
pick Not Now or Never for This Site. Next time, it fills them in when you pick the empty field, or
when the page moves to that field as you tap or press A. It doesn't fill them in when a page jumps
there by itself.

This only works on HTTPS pages with a certificate that checks out. A login only goes back to the
same scheme, host, and port it was saved from, and a form in a frame from another site gets nothing.

Each Wii U user's passwords are kept in `logins.bin`, up to 256 of them, sealed with a key made from
the console's serial number. The file can't be read on a computer or another console, but anyone
with this console and its card can sign in with them.

## Browser buttons

| Button | What it does |
|---|---|
| A | Opens the link or field in the frame |
| B | Goes back, or cancels a dialog. Hold it for half a second to close the tab. If it's your only tab, it goes to the start page |
| D-pad | Moves between links and fields |
| Left stick | Scrolls. Press it to hide or show the toolbar |
| Right stick | Zooms. Press it to fit the page, or to zoom to the block in the middle |
| L / R | Goes back / forward |
| ZL / ZR | Switches to the tab on the left / right |
| ZL and ZR together | Turns tilt scrolling on or off. While it's on, tip the GamePad to scroll |
| - / + | Zooms out / in |
| X | Closes the TV's curtain, and opens it again. Hold it to open with a show |
| Y | Opens your bookmarks |
| HOME | Opens the HOME Menu, except while the loading screen is up |

## Wii Remote and Pro Controller

Point a Wii Remote at the TV and a hand shows where it points.

| Button | What it does |
|---|---|
| A | Clicks what's under the hand. Hold it and move to scroll |
| B | Goes back |
| D-pad | Hides the hand and moves between links. Point at the TV again to bring the hand back |
| 1 and 2, held half a second | Turns tilt scrolling on or off |
| - and +, held 3 seconds | Lines the pointer up with your TV |

To line it up, point at the middle of each cross and press A, or press B to cancel. A green frame
means it worked, and a red one means two points were too close together or crossed.

In menus and dialogs, the D-pad moves, A picks, and B closes. In the player, you can point at the
bar on the TV and press A or 2.

The Pro Controller and Classic Controller work like the GamePad's buttons, except that X opens the
address field.

## The screensaver

The screensaver is off by default, like in the Internet Browser. To turn it on, put `IDLE=1` in
`env.txt`. After 30 minutes with no input, both screens go black and show the date and time, which
move every 30 seconds. Any button, touch, or movement wakes them. A playing video holds the
screensaver off, but audio alone doesn't. Its other switches are in
[settings](settings.md#screensaver).

## What it doesn't do

- It can't show PDFs, upload files or download them.
- It has no per-site ad block setting.
- Its Mii doesn't have the 3D look unless `BISCOTTI_WEB_MII3D` is 1.
