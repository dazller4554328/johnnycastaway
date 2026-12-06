#!/usr/bin/env bash
# Remove everything install.sh put on the system.
#   ./uninstall.sh          remove the saver, keep your story progress (~/.jc_reborn)
#   ./uninstall.sh --purge  also delete the story progress
set -euo pipefail
sudo rm -f  /usr/lib/xscreensaver/johnnycastaway \
            /usr/libexec/xscreensaver/johnnycastaway \
            /usr/lib/x86_64-linux-gnu/xscreensaver/johnnycastaway \
            /usr/share/applications/screensavers/johnnycastaway.desktop \
            /usr/share/xscreensaver/config/johnnycastaway.xml
sudo rm -rf /usr/share/johnnycastaway
XSS_PREFS="${XSCREENSAVER_PREFS:-$HOME/.xscreensaver}"
if [ -f "$XSS_PREFS" ] && grep -q 'johnnycastaway' "$XSS_PREFS"; then
    sed -i '/johnnycastaway/d' "$XSS_PREFS"
    echo "removed from $XSS_PREFS"
fi
if [ "${1:-}" = "--purge" ]; then
    rm -f "$HOME/.jc_reborn" "$HOME/.jc_reborn.tmp"
fi
if [ -n "${DISPLAY:-}" ] && command -v xfce4-screensaver >/dev/null && pgrep -x xfce4-screensaver >/dev/null; then
    xfce4-screensaver-command --exit >/dev/null 2>&1 || true
    sleep 1
    (setsid xfce4-screensaver >/dev/null 2>&1 &)
fi
echo "Johnny Castaway screensaver removed."
