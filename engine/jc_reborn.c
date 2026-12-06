/*
 *  This file is part of 'Johnny Reborn'
 *
 *  An open-source engine for the classic
 *  'Johnny Castaway' screensaver by Sierra.
 *
 *  Copyright (C) 2019 Jeremie GUILLAUME
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "mytypes.h"
#include "utils.h"
#include "resource.h"
#include "dump.h"
#include "graphics.h"
#include "events.h"
#include "sound.h"
#include "ttm.h"
#include "ads.h"
#include "story.h"
#include "datadir.h"


static int  argDump     = 0;
static int  argBench    = 0;
static int  argTtm      = 0;
static int  argAds      = 0;
static int  argPlayAll  = 0;
static int  argIsland   = 0;

static char *args[3];
static int  numArgs  = 0;

static const char *argDataDir  = NULL;
static int         argRoot     = 0;
static int         argSound    = 0;


static void usage()
{
        printf("\n");
        printf(" Usage :\n");
        printf("         jc_reborn\n");
        printf("         jc_reborn help\n");
        printf("         jc_reborn version\n");
        printf("         jc_reborn dump\n");
        printf("         jc_reborn [<options>] bench\n");
        printf("         jc_reborn [<options>] ttm <TTM name>\n");
        printf("         jc_reborn [<options>] ads <ADS name> <ADS tag no>\n");
        printf("\n");
        printf(" Available options are:\n");
        printf("         -root      - draw into the window given by $XSCREENSAVER_WINDOW\n");
        printf("                      (xscreensaver / xfce4-screensaver mode)\n");
        printf("         -window-id <id> - draw into the X window <id> (decimal or 0x hex)\n");
        printf("         -sound     - in -root mode, play sounds (primary monitor only)\n");
        printf("         -nosound   - quiet mode\n");
        printf("         -datadir <dir>  - directory holding RESOURCE.MAP, RESOURCE.001\n");
        printf("                      (default: $JOHNNY_CASTAWAY_DATA, ., ~/.local/share/johnnycastaway,\n");
        printf("                       /usr/local/share/johnnycastaway, /usr/share/johnnycastaway)\n");
        printf("         window     - play in windowed mode\n");
        printf("         nosound    - quiet mode\n");
        printf("         island     - display the island as background for ADS play\n");
        printf("         debug      - print some debug info on stdout\n");
        printf("         hotkeys    - enable hot keys\n");
        printf("\n");
        printf(" While-playing hot-keys (if enabled):\n");
        printf("         Esc        - Terminate immediately\n");
        printf("         Alt+Return - Toggle full screen / windowed mode\n");
        printf("         Space      - Toggle pause / unpause\n");
        printf("         Return     - When paused, advance one frame\n");
        printf("         <M>        - toggle max / normal speed\n");
        printf("\n");
        exit(1);
}


static void version()
{
        printf("\n");
        printf("    Johnny Reborn, an open-source engine for\n");
        printf("    the classic Johnny Castaway screensaver by Sierra.\n");
        printf("    Development version Copyright (C) 2019 Jeremie GUILLAUME\n");
        printf("\n");
        exit(1);
}


static unsigned long parseWindowId(const char *str)
{
    char *end = NULL;
    unsigned long id = strtoul(str, &end, 0);

    if (end == str || *end != '\0' || id == 0) {
        fprintf(stderr, "Invalid window id: %s\n", str);
        usage();
    }

    return id;
}


/* xscreensaver-style options start with one or two dashes; strip them */
static const char *stripDashes(const char *arg)
{
    while (*arg == '-')
        arg++;
    return arg;
}


static void parseArgs(int argc, char **argv)
{
    int numExpectedArgs = 0;

    for (int i=1; i < argc; i++) {

        if (numExpectedArgs) {
            args[numArgs++] = argv[i];
            numExpectedArgs--;
        }
        else if (argv[i][0] == '-') {
            const char *opt = stripDashes(argv[i]);

            int needsValue = !strcmp(opt, "window-id") || !strcmp(opt, "datadir");

            if (needsValue && i + 1 >= argc) {
                fprintf(stderr, "Option %s needs a value\n", argv[i]);
                usage();
            }

            if (!strcmp(opt, "root")) {
                argRoot = 1;
            }
            else if (!strcmp(opt, "window-id")) {
                grEmbedWindowId = parseWindowId(argv[++i]);
            }
            else if (!strcmp(opt, "datadir")) {
                argDataDir = argv[++i];
            }
            else if (!strcmp(opt, "sound")) {
                argSound = 1;
            }
            else if (!strcmp(opt, "nosound")) {
                soundDisabled = 1;
            }
            else if (!strcmp(opt, "window")) {
                grWindowed = 1;
            }
            else if (!strcmp(opt, "debug")) {
                debugMode = 1;
            }
            else if (!strcmp(opt, "help")) {
                usage();
            }
            else {
                // xscreensaver passes assorted flags (-visual, -fps, ...)
                fprintf(stderr, "Ignoring unknown option: %s\n", argv[i]);
            }
        }
        else {
            if (!strcmp(argv[i], "help")) {
                usage();
            }
            if (!strcmp(argv[i], "version")) {
                version();
            }
            else if (!strcmp(argv[i], "dump")) {
                argDump = 1;
            }
            else if (!strcmp(argv[i], "bench")) {
                argBench = 1;
            }
            else if (!strcmp(argv[i], "ttm")) {
                argTtm = 1;
                numExpectedArgs = 1;
            }
            else if (!strcmp(argv[i], "ads")) {
                argAds = 1;
                numExpectedArgs = 2;
            }
            else if (!strcmp(argv[i], "window")) {
                grWindowed = 1;
            }
            else if (!strcmp(argv[i], "nosound")) {
                soundDisabled = 1;
            }
            else if (!strcmp(argv[i], "island")) {
                argIsland = 1;
            }
            else if (!strcmp(argv[i], "debug")) {
                debugMode = 1;
            }
            else if (!strcmp(argv[i], "hotkeys")) {
                evHotKeysEnabled = 1;
            }
        }
    }

    if (numExpectedArgs)
        usage();

    if (argDump + argBench + argTtm + argAds > 1)
        usage();

    if (argDump + argBench + argTtm + argAds == 0)
        argPlayAll = 1;

    // -root : use the window the screen saver daemon hands us, if any.
    // Without XSCREENSAVER_WINDOW we simply run full screen.
    if (argRoot && grEmbedWindowId == 0) {
        const char *env = getenv("XSCREENSAVER_WINDOW");
        if (env != NULL && env[0] != '\0')
            grEmbedWindowId = parseWindowId(env);
        else
            fprintf(stderr, "Warning: -root given but XSCREENSAVER_WINDOW is not set, running full screen\n");
    }

    if (grEmbedWindowId != 0)
        grWindowed = 0;
}


// When embedded, sound is opt-in (-sound) and only the primary monitor's
// instance plays it; the preferences preview is always silent.
static void applyEmbeddedSoundPolicy()
{
    if (grEmbedWindowId == 0)
        return;

    if (!argSound || !grEmbedIsPrimary)
        soundDisabled = 1;
}


int main(int argc, char **argv)
{
    parseArgs(argc, argv);

    if (argDump)
        debugMode = 1;

    datadirEnter(argDataDir);

    parseResourceFiles("RESOURCE.MAP");

    if (argPlayAll) {
        graphicsInit();
        applyEmbeddedSoundPolicy();
        soundInit();

        storyPlay();

        soundEnd();
        graphicsEnd();
    }

    else if (argDump) {
        dumpAllResources();
    }

    else if (argBench) {
        graphicsInit();
        adsPlayBench();
        graphicsEnd();
    }

    else if (argTtm) {
        graphicsInit();
        soundInit();

        adsPlaySingleTtm(args[0]);

        soundEnd();
        graphicsEnd();
    }

    else if (argAds) {

        graphicsInit();
        soundInit();

        if (argIsland)
            adsInitIsland();
        else
            adsNoIsland();

        adsPlay(args[0], atoi(args[1]));

        soundEnd();
        graphicsEnd();
    }

    return 0;
}

