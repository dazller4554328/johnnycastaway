#!/usr/bin/env bash
#
# Build and install Johnny Castaway as an xfce4-screensaver / xscreensaver saver.
#
#   ./install.sh            build, fetch data files, install system-wide (asks for sudo)
#   ./install.sh --no-fetch skip downloading; use data files already in ./data
#   ./install.sh --sound    same, but the saver plays its sound effects
#   ./install.sh --xscreensaver  also add it to the programs list in ~/.xscreensaver
#
# What gets installed:
#   /usr/lib/xscreensaver/johnnycastaway     the engine (xfce4-screensaver only runs
#                                            savers from this kind of directory)
#   /usr/share/johnnycastaway/               RESOURCE.MAP, RESOURCE.001, sound*.wav
#   /usr/share/applications/screensavers/johnnycastaway.desktop
#   /usr/share/xscreensaver/config/johnnycastaway.xml   (for plain xscreensaver)
#
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DATA_SRC="$HERE/data"
FETCH=1
SOUND=0
XSS=0
for arg in "$@"; do
    case "$arg" in
        --no-fetch)     FETCH=0 ;;
        --sound)        SOUND=1 ;;
        --xscreensaver) XSS=1 ;;
        -h|--help)  sed -n '2,20p' "$0"; exit 0 ;;
        *) echo "unknown option: $arg (try --help)" >&2; exit 2 ;;
    esac
done
[ "$(id -u)" != 0 ] || { echo "run this as your normal user; it uses sudo where needed" >&2; exit 2; }

SAVER_DIR=/usr/lib/xscreensaver
# xscreensaver 6 (Mint 21/22, Debian 12+) keeps its hacks here and its settings
# dialog reports anything outside that directory as "not installed".
XSS_HACK_DIRS="/usr/libexec/xscreensaver /usr/lib/x86_64-linux-gnu/xscreensaver"
DATA_DIR=/usr/share/johnnycastaway
DESKTOP_DIR=/usr/share/applications/screensavers
XSS_CONFIG_DIR=/usr/share/xscreensaver/config
XSS_PREFS="${XSCREENSAVER_PREFS:-$HOME/.xscreensaver}"

# Downloads are pinned: a fixed archive.org item and a fixed JCOS commit,
# both verified against these SHA-256 sums before anything is unpacked.
ARCHIVE_URL="https://archive.org/download/johnny-castaway-screensaver/scrantic-run.zip"
ARCHIVE_SHA256="111c384aa44fc810c0453f524d8c02dee58ea3358ee788316b2fc1f2059afc56"
SOUNDS_URL="https://github.com/nivs1978/Johnny-Castaway-Open-Source/archive/be6afefd43a3334acc66fc9d777c162c8bfb9558.zip"
SOUNDS_SHA256="37cbe04e7be37a3e729a87d44b18bc94fb96596c2ad2339f91c14bddc1b5c822"
MAX_DOWNLOAD_BYTES=20000000

say()  { printf '\n==> %s\n' "$*"; }
die()  { printf 'error: %s\n' "$*" >&2; exit 1; }

need_pkgs() {
    local missing=()
    dpkg -s build-essential >/dev/null 2>&1 || missing+=(build-essential)
    dpkg -s libsdl2-dev     >/dev/null 2>&1 || missing+=(libsdl2-dev)
    dpkg -s libx11-dev      >/dev/null 2>&1 || missing+=(libx11-dev)
    dpkg -s libxext-dev     >/dev/null 2>&1 || missing+=(libxext-dev)
    command -v unzip >/dev/null             || missing+=(unzip)
    command -v curl  >/dev/null             || missing+=(curl)
    if [ ${#missing[@]} -gt 0 ]; then
        say "Installing build dependencies: ${missing[*]}"
        sudo apt-get update
        sudo apt-get install -y "${missing[@]}"
    fi
}

# download <url> <sha256> <dest>  (retries: archive.org occasionally answers 500)
download() {
    local url="$1" sum="$2" dest="$3" attempt
    for attempt in 1 2 3 4 5; do
        if curl -fsSL --retry 3 --max-filesize "$MAX_DOWNLOAD_BYTES" -o "$dest" "$url" \
           && echo "$sum  $dest" | sha256sum -c --quiet - 2>/dev/null; then
            return 0
        fi
        echo "   download attempt $attempt failed (or checksum mismatch), retrying..."
        rm -f "$dest"
        sleep 3
    done
    return 1
}

fetch_data() {
    mkdir -p "$DATA_SRC"
    local tmp
    tmp="$(mktemp -d)"
    trap 'rm -rf "$tmp"' RETURN

    if [ ! -f "$DATA_SRC/RESOURCE.MAP" ] || [ ! -f "$DATA_SRC/RESOURCE.001" ]; then
        say "Downloading the original data files from archive.org"
        download "$ARCHIVE_URL" "$ARCHIVE_SHA256" "$tmp/run.zip" \
            || die "could not download and verify $ARCHIVE_URL"
        unzip -o -q -j "$tmp/run.zip" RESOURCE.MAP RESOURCE.001 -d "$DATA_SRC"
    fi

    if ! ls "$DATA_SRC"/sound*.wav >/dev/null 2>&1; then
        say "Downloading the sound effects (JCOS project)"
        if download "$SOUNDS_URL" "$SOUNDS_SHA256" "$tmp/jcos.zip"; then
            unzip -o -q -j "$tmp/jcos.zip" '*/JCOS/Resources/sound*.wav' -d "$DATA_SRC"
        else
            echo "   warning: sounds not downloaded; the saver will run silently."
        fi
    fi
}

build() {
    say "Building the Johnny Reborn engine"
    make -C "$HERE/engine" -f Makefile.linux -j"$(nproc)"
}

install_files() {
    say "Installing (sudo)"
    sudo install -d "$SAVER_DIR" "$DATA_DIR" "$DESKTOP_DIR" "$XSS_CONFIG_DIR"
    sudo install -m 755 "$HERE/engine/jc_reborn" "$SAVER_DIR/johnnycastaway"
    # make it visible wherever an installed xscreensaver looks for hacks
    local d
    for d in $XSS_HACK_DIRS; do
        if [ -d "$d" ] && [ "$d" != "$SAVER_DIR" ]; then
            sudo ln -sfn "$SAVER_DIR/johnnycastaway" "$d/johnnycastaway"
        fi
    done
    sudo install -m 644 "$DATA_SRC"/RESOURCE.MAP "$DATA_SRC"/RESOURCE.001 "$DATA_DIR/"
    if ls "$DATA_SRC"/sound*.wav >/dev/null 2>&1; then
        sudo install -m 644 "$DATA_SRC"/sound*.wav "$DATA_DIR/"
    fi
    if [ "$SOUND" = 1 ]; then
        sed 's|^Exec=.*|Exec=/usr/lib/xscreensaver/johnnycastaway -root -sound|' \
            "$HERE/packaging/johnnycastaway.desktop" > "$HERE/packaging/.johnnycastaway.desktop.tmp"
        sudo install -m 644 "$HERE/packaging/.johnnycastaway.desktop.tmp" "$DESKTOP_DIR/johnnycastaway.desktop"
        rm -f "$HERE/packaging/.johnnycastaway.desktop.tmp"
    else
        sudo install -m 644 "$HERE/packaging/johnnycastaway.desktop" "$DESKTOP_DIR/"
    fi
    sudo install -m 644 "$HERE/packaging/johnnycastaway.xml" "$XSS_CONFIG_DIR/"
}

# Plain xscreensaver only offers hacks listed under "programs:" in ~/.xscreensaver.
# Entries are one per line, each line ending in "\n\" as a continuation.
add_to_xscreensaver() {
    local entry="johnnycastaway -root"
    [ "$SOUND" = 1 ] && entry="$entry -sound"
    local line
    line="$(printf '\t\t%s\t\t\t    \\n\\' "$entry")"

    say "Adding \"$entry\" to $XSS_PREFS"
    if [ -f "$XSS_PREFS" ] && grep -q 'johnnycastaway' "$XSS_PREFS"; then
        echo "   already listed, leaving $XSS_PREFS unchanged"
    elif [ -f "$XSS_PREFS" ] && grep -q '^programs:' "$XSS_PREFS"; then
        # insert as the first program, right after the "programs:" header line
        # (awk via ENVIRON: neither sed nor awk -v would keep the backslashes)
        LINE="$line" awk '{ print } /^programs:/ && !done { print ENVIRON["LINE"]; done = 1 }' \
            "$XSS_PREFS" > "$XSS_PREFS.tmp" && mv "$XSS_PREFS.tmp" "$XSS_PREFS"
    else
        # no prefs file (or no programs list yet): xscreensaver fills in the
        # rest with defaults the first time it reads this
        printf 'programs:\t\t\t\t\\\n%s\n' "$line" >> "$XSS_PREFS"
    fi

    if [ -n "${DISPLAY:-}" ] && pgrep -x xscreensaver >/dev/null; then
        xscreensaver-command -restart >/dev/null 2>&1 || true
    fi
}

restart_daemon() {
    # xfce4-screensaver reads the theme list at start-up.
    if [ -n "${DISPLAY:-}" ] && command -v xfce4-screensaver >/dev/null && pgrep -x xfce4-screensaver >/dev/null; then
        say "Restarting xfce4-screensaver so it sees the new saver"
        xfce4-screensaver-command --exit >/dev/null 2>&1 || true
        sleep 1
        (setsid xfce4-screensaver >/dev/null 2>&1 &)
    fi
}

need_pkgs
[ "$FETCH" = 1 ] && fetch_data
[ -f "$DATA_SRC/RESOURCE.MAP" ] || die "no data files in $DATA_SRC (run without --no-fetch)"
build
install_files
[ "$XSS" = 1 ] && add_to_xscreensaver
restart_daemon

say "Done."
cat <<MSG
Open  Settings > Screensaver  and pick "Johnny Castaway" in the theme list.
(Plain xscreensaver users: run with --xscreensaver, or add "johnnycastaway -root"
to the programs list in ~/.xscreensaver, then choose it in xscreensaver-settings.)
Preview it from a terminal with:
    $SAVER_DIR/johnnycastaway window
The saver is silent by default. For the original sound effects, re-run
    ./install.sh --sound
(or set  Exec=$SAVER_DIR/johnnycastaway -root -sound  in $DESKTOP_DIR/johnnycastaway.desktop).
MSG
