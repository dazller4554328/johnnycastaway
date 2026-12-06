/*
 *  Presenting the 640x480 picture inside a window owned by a screen saver
 *  daemon, scaled with Xlib directly.
 *
 *  SDL is deliberately not used for this: a window SDL did not create has
 *  no OpenGL visual, and SDL does not reliably track such a window's size
 *  changes (the preferences preview is resizable; the real saver window
 *  may be created before it reaches its final size).
 *
 *  Part of the Linux screensaver packaging of Johnny Reborn.
 *  Licensed under the GNU GPL v3 or later, like the rest of the engine.
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XShm.h>

#include "mytypes.h"
#include "utils.h"
#include "xembed.h"

#define SRC_WIDTH   640
#define SRC_HEIGHT  480


static Display *dpy = NULL;
static Window   win = 0;
static GC       gc  = NULL;
static Visual  *visual = NULL;
static int      depth  = 0;

static int rShift = 16, gShift = 8, bShift = 0;
static uint32 alphaBits = 0;

static XImage *image = NULL;
static XShmSegmentInfo shmInfo;
static int useShm = 0;

static int winWidth = 0, winHeight = 0;    /* current window size   */
static int dstX = 0, dstY = 0;             /* letterboxed picture   */
static int dstW = 0, dstH = 0;
static int *xMap = NULL;                   /* dest column -> source column */


static int quietErrorHandler(Display *d, XErrorEvent *e)
{
    // The daemon destroys our window when the saver is deactivated;
    // whatever we were drawing then is simply over.
    char msg[128];
    XGetErrorText(d, e->error_code, msg, sizeof(msg));
    debugMsg("X error (%s), exiting", msg);
    _exit(0);
    return 0;
}


static int shmFailed = 0;

static int shmProbeErrorHandler(Display *d, XErrorEvent *e)
{
    (void) d; (void) e;
    shmFailed = 1;
    return 0;
}


static int shiftOf(unsigned long mask)
{
    int shift = 0;

    if (mask == 0)
        return 0;

    while (!(mask & 1)) {
        mask >>= 1;
        shift++;
    }

    return shift;
}


static void releaseImage()
{
    if (image == NULL)
        return;

    if (useShm) {
        XShmDetach(dpy, &shmInfo);
        XDestroyImage(image);
        shmdt(shmInfo.shmaddr);
        shmctl(shmInfo.shmid, IPC_RMID, NULL);
    }
    else {
        XDestroyImage(image);  // also frees image->data
    }

    image = NULL;
}


static int createShmImage(int w, int h)
{
    int (*oldHandler)(Display *, XErrorEvent *);

    image = XShmCreateImage(dpy, visual, depth, ZPixmap, NULL, &shmInfo, w, h);
    if (image == NULL)
        return 0;

    shmInfo.shmid = shmget(IPC_PRIVATE, (size_t) image->bytes_per_line * h, IPC_CREAT | 0600);
    if (shmInfo.shmid < 0) {
        XDestroyImage(image); image = NULL;
        return 0;
    }

    shmInfo.shmaddr = image->data = shmat(shmInfo.shmid, NULL, 0);
    shmInfo.readOnly = False;

    if (shmInfo.shmaddr == (void *) -1) {
        shmctl(shmInfo.shmid, IPC_RMID, NULL);
        XDestroyImage(image); image = NULL;
        return 0;
    }

    // XShmAttach fails asynchronously (e.g. over the network): probe it
    shmFailed = 0;
    oldHandler = XSetErrorHandler(shmProbeErrorHandler);
    XShmAttach(dpy, &shmInfo);
    XSync(dpy, False);
    XSetErrorHandler(oldHandler);

    if (shmFailed) {
        XDestroyImage(image); image = NULL;
        shmdt(shmInfo.shmaddr);
        shmctl(shmInfo.shmid, IPC_RMID, NULL);
        return 0;
    }

    // The segment is attached by the server now; mark it for removal so
    // it disappears with the last detach even if we crash.
    shmctl(shmInfo.shmid, IPC_RMID, NULL);
    return 1;
}


static void createPlainImage(int w, int h)
{
    char *data = safe_malloc((size_t) w * h * 4);

    image = XCreateImage(dpy, visual, depth, ZPixmap, 0, data, w, h, 32, 0);

    if (image == NULL)
        fatalError("XCreateImage failed");
}


/* Picture rectangle: largest 4:3 box that fits, centered */
static void computeLayout()
{
    if (winWidth * SRC_HEIGHT <= winHeight * SRC_WIDTH) {
        dstW = winWidth;
        dstH = winWidth * SRC_HEIGHT / SRC_WIDTH;
    }
    else {
        dstH = winHeight;
        dstW = winHeight * SRC_WIDTH / SRC_HEIGHT;
    }

    if (dstW < 1) dstW = 1;
    if (dstH < 1) dstH = 1;

    dstX = (winWidth  - dstW) / 2;
    dstY = (winHeight - dstH) / 2;

    free(xMap);
    xMap = safe_malloc(dstW * sizeof(int));

    for (int x = 0; x < dstW; x++)
        xMap[x] = x * SRC_WIDTH / dstW;
}


static void resizeIfNeeded()
{
    XWindowAttributes attr;

    if (!XGetWindowAttributes(dpy, win, &attr))
        fatalError("XGetWindowAttributes failed");

    if (attr.width == winWidth && attr.height == winHeight && image != NULL)
        return;

    winWidth  = attr.width;
    winHeight = attr.height;

    computeLayout();
    releaseImage();

    useShm = useShm && createShmImage(dstW, dstH);

    if (!useShm)
        createPlainImage(dstW, dstH);

    debugMsg("Embedded window %dx%d, picture %dx%d at (%d,%d), %s",
             winWidth, winHeight, dstW, dstH, dstX, dstY,
             useShm ? "MIT-SHM" : "XPutImage");

    // Black borders around the picture
    XSetForeground(dpy, gc, BlackPixel(dpy, DefaultScreen(dpy)));
    XFillRectangle(dpy, win, gc, 0, 0, winWidth, winHeight);
}


static int isLocalDisplay()
{
    const char *name = XDisplayString(dpy);
    return name[0] == ':' || !strncmp(name, "unix:", 5) || !strncmp(name, "localhost:", 10);
}


void xembedOpen(unsigned long windowId)
{
    XWindowAttributes attr;
    int shmMajor, shmMinor;
    Bool shmPixmaps;

    dpy = XOpenDisplay(NULL);
    if (dpy == NULL)
        fatalError("Cannot open X display");

    win = (Window) windowId;

    if (!XGetWindowAttributes(dpy, win, &attr))
        fatalError("Window 0x%lx does not exist", windowId);

    visual = attr.visual;
    depth  = attr.depth;

    if (visual->class != TrueColor || (depth != 24 && depth != 32))
        fatalError("Unsupported visual: class %d, depth %d (need TrueColor 24/32)",
                   visual->class, depth);

    rShift = shiftOf(visual->red_mask);
    gShift = shiftOf(visual->green_mask);
    bShift = shiftOf(visual->blue_mask);
    alphaBits = (depth == 32) ? ~(visual->red_mask | visual->green_mask | visual->blue_mask) : 0;

    gc = XCreateGC(dpy, win, 0, NULL);

    useShm = isLocalDisplay()
          && XShmQueryVersion(dpy, &shmMajor, &shmMinor, &shmPixmaps);

    XSetErrorHandler(quietErrorHandler);

    resizeIfNeeded();
}


/* Convert and scale one source row into one destination row */
static void scaleRow(const uint32 *src, char *dstBytes)
{
    uint32 *dst = (uint32 *) dstBytes;

    for (int x = 0; x < dstW; x++) {
        uint32 p = src[xMap[x]];
        uint32 r = (p >> 16) & 0xff;
        uint32 g = (p >> 8)  & 0xff;
        uint32 b =  p        & 0xff;
        dst[x] = (r << rShift) | (g << gShift) | (b << bShift) | alphaBits;
    }
}


void xembedPresent(SDL_Surface *screen)
{
    int lastSrcY = -1;

    resizeIfNeeded();

    SDL_LockSurface(screen);

    for (int y = 0; y < dstH; y++) {
        int srcY = y * SRC_HEIGHT / dstH;
        char *dstRow = image->data + (size_t) y * image->bytes_per_line;

        if (srcY == lastSrcY)   // nearest neighbour: same row as above
            memcpy(dstRow, dstRow - image->bytes_per_line, (size_t) dstW * 4);
        else
            scaleRow((const uint32 *) ((const uint8 *) screen->pixels + srcY * screen->pitch), dstRow);

        lastSrcY = srcY;
    }

    SDL_UnlockSurface(screen);

    if (useShm)
        XShmPutImage(dpy, win, gc, image, 0, 0, dstX, dstY, dstW, dstH, False);
    else
        XPutImage(dpy, win, gc, image, 0, 0, dstX, dstY, dstW, dstH);

    // Make sure the server has consumed the buffer before we reuse it
    XSync(dpy, False);
}


int xembedIsPrimary(int minHeight)
{
    int rootX = 0, rootY = 0;
    Window child;

    XTranslateCoordinates(dpy, win, DefaultRootWindow(dpy), 0, 0, &rootX, &rootY, &child);

    debugMsg("Embedded window at root (%d,%d), height %d", rootX, rootY, winHeight);

    return rootX == 0 && rootY == 0 && winHeight >= minHeight;
}


void xembedClose(void)
{
    if (dpy == NULL)
        return;

    releaseImage();
    free(xMap);  xMap = NULL;
    XFreeGC(dpy, gc);
    XCloseDisplay(dpy);
    dpy = NULL;
}
