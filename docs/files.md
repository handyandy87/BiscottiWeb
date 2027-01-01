# Files and resetting

Biscotti Web keeps everything in `sd:/wiiu/biscottiweb/`.

| File | What it holds |
|---|---|
| `env.txt` | Your switches, if you made one. See [settings](settings.md) |
| `log.txt`, `log.prev.txt` | The log from this run, and from the one before it. See [the log](log.md) |
| `user1/` to `user12/` | One folder for each Wii U user. A new user in a deleted user's place gets one like `user3-8000000b/` |
| `data/` | Cookies, site data, and the cache, plus the font folder. Each user's part is under `data/accounts/` |
| `player.txt` | The captions, audio and quality picked on each site |
| `adblock.txt`, `adblock/` | The list the filter reads, and the downloads it's made from |
| `look-cache.bin` | The Internet Browser's art and sounds, about 8 MB, so later starts are quicker |
| `wiimote-calibration.txt` | Your Wii Remote's calibration |
| `screenshots/` | The pictures you take with `BISCOTTI_WEB_SCREENSHOT=1` |
| `last-game.txt` | The last game's short name, title ID, and closing time, shared by all users. The optional BiscottiCompanion plugin writes it, as `last-game.tmp` first |
| `running` | Only there while the app is open. If it's left behind, the last run didn't close properly |

At startup the search button suggests the game once if it closed less than 10 minutes ago.
Biscotti Web deletes the file even if it's too old, dated in the future or unreadable as a game
record. Set `BISCOTTI_WEB_LAST_GAME=0` in [env.txt](settings.md) to skip the read and deletion.
Remove the plugin to stop saving the name.

Each user's folder has `bookmarks.txt`, `icons/`, `settings.txt`, `history.txt`, `tabs.txt`,
`logins.bin`, `tips.txt`, `adblock-log.txt` and `account`, which says whose it is. Older versions
kept one set of bookmarks, icons, settings, tabs, and saved passwords right in
`sd:/wiiu/biscottiweb/`. The first user to start the app gets those, and everyone after that starts
with nothing.

If you delete your Wii U user and make it again, you start with an empty folder. Your old folder is
still on the card. To get your things back, close the app and copy everything except `account` from
the old folder into the new one.

You can also use your own `adblock.txt`, up to 4 MB. It stays until you press Update List, as long
as the `adblock/` folder isn't there. If you put a `Skin.dat` or `UserCss.dat` in
`sd:/wiiu/biscottiweb/browser/`, the app uses it in place of the Internet Browser's.

## Resetting

Close the app before you delete anything by hand. Here are your choices, from smallest to biggest:

- **The cache:** delete `data/`. Your cookies go with it, so you're signed out of sites. Your
  bookmarks, settings, history, tabs, and saved passwords stay.
- **Your own data:** Reset Save Data in Settings puts this user's bookmarks and settings back to the
  first start's, deletes their history, tabs, saved passwords, cookies and site data, and clears the
  player's picks for everyone. Other users keep the rest.
- **Everything:** delete `sd:/wiiu/biscottiweb/`. The app itself stays in `sd:/wiiu/apps/`.

## Passwords that won't open

A `logins.bin` from another console can't be opened here. It's never deleted or written over. Before
a new login is saved or the old ones are deleted, it's renamed to `logins-unopened-<UTC date and
time>.bin`. To get those logins back, rename the file to `logins.bin` again on the console it came
from. Reset Save Data leaves these files alone, so delete them yourself when you don't want them.

## Reporting a problem

Send `log.txt` from the run that went wrong, or `log.prev.txt` if you've started the app once since,
and `env.txt` if you made one. Say what you did and which version you have (it's on the About page).
Read the log before you post it.

Never share these:

- `data/`: the cookies in it can sign someone in as you.
- `logins.bin`: your saved passwords, and the proxy's.
- `settings.txt`: it can have your proxy's user name in plain text, and a file from an older version
  can have the password too.
- `tabs.txt`: the title and address of every open tab.
- A zip of the whole folder.
