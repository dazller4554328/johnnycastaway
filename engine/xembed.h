/*
 *  Presenting the 640x480 picture inside a window owned by a screen saver
 *  daemon (xscreensaver / xfce4-screensaver), scaled with Xlib directly.
 *  Part of the Linux screensaver packaging of Johnny Reborn.
 *  Licensed under the GNU GPL v3 or later, like the rest of the engine.
 */

#ifndef XEMBED_H
#define XEMBED_H

#include <SDL2/SDL.h>

/* Attach to the X window 'windowId'. Fatal error if that is impossible. */
void xembedOpen(unsigned long windowId);

/* Scale 'screen' (32 bpp, 0x00RRGGBB) into the window, letterboxed. */
void xembedPresent(SDL_Surface *screen);

void xembedClose(void);

/*
 * 1 when the window sits at the top-left corner of the X screen and is at
 * least 'minHeight' pixels high: the instance on the primary monitor, as
 * opposed to a second monitor or the preferences dialog's preview widget.
 */
int xembedIsPrimary(int minHeight);

#endif
