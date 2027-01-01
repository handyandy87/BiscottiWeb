# The log

The log is at `sd:/wiiu/biscottiweb/log.txt`. The one from the run before is `log.prev.txt`, and
older ones aren't kept. A line looks like this:

    [12.345] I tab 1: loading

The number is how many seconds the app had been running. The letter is I for a note, W for a
warning, E for an error and D for debug detail. The first lines give the console's uptime and local
time at zero, so a line can be matched to the system log. `LOG_SD_SPACE=1` also logs how much room
the card has.

Addresses are cut off at any `?` or `#`, and the log leaves out what you type, search for, or sign
in with. It does have the rest of each address and whatever a page prints to its console, so read it
before you share it.

## What the lines are about

At the start, most features log whether they're on and which switch changes that. After that, the
first word tells you what a line is about:

| Starts with | What it's about |
|---|---|
| `startup:` | Each stage of the start and how long it took |
| `env:` | An `env.txt` name that isn't read anywhere, with the closest real one, and a count of the lines. The lines themselves come first, as `NAME=value` |
| `look:`, `assets:` | The Internet Browser's art, sounds and text, and whether the cache was used |
| `tab N:` | That tab's page: loading, loaded, errors and its console messages |
| `tabs:`, `run:` | Tabs restored, and whether the last run closed cleanly |
| `users:` | The user slot, and what its folder started with |
| `memory:` | Releases, and pages dropped to make room |
| `media:` | Each video: where it plays, and what was picked |
| `touch:`, `scroll:`, `input:` | Taps, drags and sticks |
| `keyboard:` | The keyboard opening, and the page lifting to show a field |
| `logins:` | What was saved, filled or refused, never a name or password |
| `adblock:` | List downloads and how long the filter took to read them |
| `proxy:` | Which proxy applies |
| `idle:` | The screensaver, and what woke it or held it off |
| `power:`, `home:`, `net:` | Auto power-down, the HOME Menu and a lost connection |

## Crashes and hangs

After most crashes the call stack is at the end of `log.txt`, and the screen says where the log is.
`CRASH_CONTEXT=0` leaves a crash to the system.

If the main loop stops for 3 seconds, or the engine's loop for 10, the log gets a `watchdog` record
with the state of each thread. `HEARTBEAT_MAIN_STALL_MS` and `HEARTBEAT_ENGINE_STALL_MS` change
those times, and `HEARTBEAT=0` turns the record off.

## Memory

The engine's own memory lines go to the system log, not `log.txt`. To see what holds the memory, put
`WEBKIT_MEMORY_BREAKDOWN=1` and `WEBKIT_MEMORY_LOG_S=5` in `env.txt`. The
`memory: in use` and `memory: by kind` lines then come every 5 seconds.

## Profiling a page

To profile page loads, put a `profile.txt` in `sd:/wiiu/biscottiweb/`. It can be empty. Each load
then runs a sampling profiler on the engine's thread, and a load within 5 seconds of the last one
shares its profile. To change how it runs, add `name=value` lines like `seconds=20`. Each profile is
saved in the same folder as `profile-N.bin`, and the engine's `webtest/profile.py` reads it against
the app's ELF.

| Line | What it sets | Default |
|---|---|---|
| `interval` | Microseconds between samples, 100 at least | 1000 |
| `seconds` | How long a page is followed, 60 at most | 40 |
| `megabytes` | Room for the samples | 32 |

## The curtain and the sounds

`BISCOTTI_WEB_CURTAIN_TRACE=1` logs `ctrace` lines while the curtain show plays: slow frames, where
the drum roll's voice is, and how often the audio callback ran. To read them, run
`tools/curtain-trace.py` on the log. It labels each stall `stall`, `draw`, or `AX`.

`AUDIO_SOUND_TRACE=1` logs each sound as it starts and ends: its voice, any it cut off, a clip that
changed in memory, and anything that held up the core that loads them, with addresses to look up in
the ELF.
