/*
 *  Locating the Johnny Castaway data files (RESOURCE.MAP, RESOURCE.001,
 *  soundNN.wav). Part of the Linux screensaver packaging of Johnny Reborn.
 *  Licensed under the GNU GPL v3 or later, like the rest of the engine.
 */

#ifndef DATADIR_H
#define DATADIR_H

/* Environment variable that may point at the data directory */
#define DATADIR_ENV_VAR  "JOHNNY_CASTAWAY_DATA"

/* Sub-directory name used under XDG / system data dirs */
#define DATADIR_NAME     "johnnycastaway"

/*
 * Make the data directory the current directory, so that the engine's
 * relative fopen() calls find the files. 'explicitDir' may be NULL.
 * Search order: explicitDir, $JOHNNY_CASTAWAY_DATA,
 * $XDG_DATA_HOME/johnnycastaway (or ~/.local/share/johnnycastaway),
 * /usr/local/share/johnnycastaway, /usr/share/johnnycastaway, then
 * the current directory.
 * Exits with a fatal error when a directory holding both RESOURCE.MAP
 * and RESOURCE.001 cannot be found.
 */
void datadirEnter(const char *explicitDir);

#endif
