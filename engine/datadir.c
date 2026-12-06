/*
 *  Locating the Johnny Castaway data files.
 *  Part of the Linux screensaver packaging of Johnny Reborn.
 *  Licensed under the GNU GPL v3 or later, like the rest of the engine.
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "mytypes.h"
#include "utils.h"
#include "datadir.h"

#define MAP_FILE      "RESOURCE.MAP"
#define RES_FILE      "RESOURCE.001"
#define MAX_PATH_LEN  4096


static int hasFile(const char *dir, const char *name)
{
    char path[MAX_PATH_LEN];

    if (snprintf(path, sizeof(path), "%s/%s", dir, name) >= (int) sizeof(path))
        return 0;

    return access(path, R_OK) == 0;
}


static int hasMapFile(const char *dir)
{
    if (dir == NULL || dir[0] == '\0')
        return 0;

    return hasFile(dir, MAP_FILE) && hasFile(dir, RES_FILE);
}


/* $XDG_DATA_HOME/johnnycastaway, falling back to ~/.local/share/johnnycastaway */
static int userDataDir(char *out, size_t outLen)
{
    const char *xdg  = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    int n;

    if (xdg != NULL && xdg[0] != '\0')
        n = snprintf(out, outLen, "%s/%s", xdg, DATADIR_NAME);
    else if (home != NULL && home[0] != '\0')
        n = snprintf(out, outLen, "%s/.local/share/%s", home, DATADIR_NAME);
    else
        return 0;

    return n > 0 && n < (int) outLen;
}


void datadirEnter(const char *explicitDir)
{
    char userDir[MAX_PATH_LEN];
    const char *candidates[6];
    int numCandidates = 0;

    if (explicitDir != NULL) {
        if (!hasMapFile(explicitDir))
            fatalError("No %s found in data directory: %s", MAP_FILE, explicitDir);
        if (chdir(explicitDir) != 0)
            fatalError("Cannot enter data directory: %s", explicitDir);
        return;
    }

    candidates[numCandidates++] = getenv(DATADIR_ENV_VAR);
    if (userDataDir(userDir, sizeof(userDir)))
        candidates[numCandidates++] = userDir;
    candidates[numCandidates++] = "/usr/local/share/" DATADIR_NAME;
    candidates[numCandidates++] = "/usr/share/" DATADIR_NAME;
    candidates[numCandidates++] = ".";   // last: the daemon's cwd is arbitrary

    for (int i = 0; i < numCandidates; i++) {
        if (hasMapFile(candidates[i])) {
            if (chdir(candidates[i]) != 0)
                fatalError("Cannot enter data directory: %s", candidates[i]);
            debugMsg("Using data directory: %s", candidates[i]);
            return;
        }
    }

    fatalError("%s not found. Put RESOURCE.MAP and RESOURCE.001 in the current\n"
               " directory, in ~/.local/share/%s, in /usr/share/%s,\n"
               " or point %s / -datadir at them.",
               MAP_FILE, DATADIR_NAME, DATADIR_NAME, DATADIR_ENV_VAR);
}
