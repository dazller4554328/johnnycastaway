# Johnny Castaway screensaver for Linux (XFCE / xfce4-screensaver)

*The Adventures of Johnny Castaway* (Sierra / Dynamix, 1992) was a Windows 3.1
screensaver. This repository packages the open-source re-implementation of its
engine, **[Johnny Reborn](https://github.com/jno6809/jc_reborn)** (C, SDL2,
GPLv3), so it runs as a native screensaver under **xfce4-screensaver** on
Linux Mint XFCE (also works with plain xscreensaver).

The original data files (`RESOURCE.MAP`, `RESOURCE.001`) are fetched from
[archive.org](https://archive.org/details/johnny-castaway-screensaver) at
install time; the sound effects come from the
[JCOS](https://github.com/nivs1978/Johnny-Castaway-Open-Source) project.
They are not part of this repository.

## Install (Linux Mint XFCE, Ubuntu, Debian)

```bash
git clone https://github.com/dazller4554328/johnnycastaway.git
cd johnnycastaway
./install.sh
```

The script installs the build dependencies (`build-essential`, `libsdl2-dev`,
`libx11-dev`, `libxext-dev`, `unzip`, `curl`) with apt if they are missing, downloads the
data files (pinned URLs, SHA-256 verified), builds the engine and installs,
using sudo:

| Path | What |
|------|------|
| `/usr/lib/xscreensaver/johnnycastaway` | the engine binary |
| `/usr/libexec/xscreensaver/johnnycastaway` | symlink to it, if that directory exists (xscreensaver 6 looks there) |
| `/usr/share/johnnycastaway/` | `RESOURCE.MAP`, `RESOURCE.001`, `sound*.wav` |
| `/usr/share/applications/screensavers/johnnycastaway.desktop` | makes it appear in Screensaver Preferences |
| `/usr/share/xscreensaver/config/johnnycastaway.xml` | settings page for plain xscreensaver |

Then open **Settings ▸ Screensaver** and choose **Johnny Castaway**.

### Plain xscreensaver

xscreensaver only offers hacks listed under `programs:` in `~/.xscreensaver`.
Run `./install.sh --xscreensaver` (combinable with `--sound`) and the
installer adds `johnnycastaway -root` to that list and restarts the daemon;
then pick it in `xscreensaver-settings`. The launch protocol is the same as
xfce4-screensaver's (`-root` plus `XSCREENSAVER_WINDOW`, or `-window-id` for
the settings preview). `./uninstall.sh` removes the entry again.

The binary has to live in `/usr/lib/xscreensaver`: xfce4-screensaver refuses
to launch savers from any other directory.

### Sound

The saver is silent by default. For the original sound effects run
`./install.sh --sound`, or set
`Exec=/usr/lib/xscreensaver/johnnycastaway -root -sound` in the `.desktop`
file and restart the daemon (`xfce4-screensaver-command --exit`, then start
`xfce4-screensaver` again, or log out and in). With several monitors only
the instance on the primary monitor makes noise, and the small preview in
the preferences dialog is always silent.

### Try it without installing as a screensaver

```bash
./install.sh                     # once, for the data files and build
/usr/lib/xscreensaver/johnnycastaway window           # in a resizable window
/usr/lib/xscreensaver/johnnycastaway                  # full screen, any key quits
/usr/lib/xscreensaver/johnnycastaway window nosound   # silent
/usr/lib/xscreensaver/johnnycastaway hotkeys          # Space pauses, M = max speed, Esc quits
```

Standalone runs play sound unless `nosound` is given.

The engine looks for its data files in `$JOHNNY_CASTAWAY_DATA`, the current
directory, `~/.local/share/johnnycastaway`, `/usr/local/share/johnnycastaway`
and `/usr/share/johnnycastaway`, or wherever `-datadir <dir>` points.

### Uninstall

```bash
./uninstall.sh
```

## How the story progresses

Like the original, the story advances one "day" each calendar day the saver
runs (eleven days, then it loops). Progress is kept in `~/.jc_reborn`; delete
that file to start over.

## What was changed in the engine

Upstream Johnny Reborn is vendored under `engine/` (commit `524a580`). The
changes made here, all GPLv3 like upstream:

- `graphics.c`: the engine now draws into a 640×480 surface which is scaled
  (aspect preserved, nearest-neighbour, black letterbox) onto the real window
  through an SDL renderer. The window can be one handed over by the
  screensaver daemon (`SDL_CreateWindowFrom`), a borderless desktop-resolution
  fullscreen window, or a resizable normal window. No more 640×480 mode
  switching.
  Embedded mode seeds the random generator per process and detects whether
  it is the primary monitor's instance or the preferences preview.
- `xembed.c` (new): in embedded mode the picture is scaled and pushed into
  the daemon's window with plain Xlib (MIT-SHM when local), checking the
  window size every frame. SDL is not asked to adopt a window it did not
  create: it has no OpenGL visual and SDL does not follow its resizes.
- `jc_reborn.c`: xscreensaver-style options `-root`, `-window-id <id>`,
  `-datadir <dir>`, `-sound`, `-nosound`, `-window`, `-debug`; unknown
  dash-options are ignored (the upstream bare-word options still work).
- `datadir.c`: finds the data directory (see above) instead of requiring the
  current directory to hold the files.
- `config.c`: the story-progress file is written atomically, since one
  process per monitor shares it.
- `events.c`: quitting on a key press is a normal exit (status 0).
- `island.c`: one buffer-size warning fixed.

## Tests

`tests/smoke.sh <datadir>` builds a tiny X11 host that mimics
xfce4-screensaver (creates a window, exports `XSCREENSAVER_WINDOW`, launches
the engine inside it) and runs the engine under Xvfb embedded full-size,
embedded at preview size (300×225), fullscreen, windowed, and embedded in a
window that is resized mid-run. Each case must actually draw the island.
Needs `xvfb-run`, `xdotool`, ImageMagick and `libx11-dev`.

```bash
make -C engine -f Makefile.linux
tests/smoke.sh ./data
```

## Credits

- Engine: Jeremie Guillaume, [Johnny Reborn](https://github.com/jno6809/jc_reborn), GPLv3.
- File-format groundwork: Hans Milling, [JCOS](https://github.com/nivs1978/Johnny-Castaway-Open-Source).
- Original screensaver: Dynamix / Sierra On-Line, 1992. The data files remain
  their copyright; they are downloaded from archive.org for personal use.
