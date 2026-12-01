// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

/* The folder on the memory card this frontend keeps its data in: settings, saves, mods, logs,
 * caches. The Ocarina of Time 3D edition keeps its own (ux0:data/oot3d-azahar-vita/), so that it
 * and a regular Azahar install never share or overwrite each other's files. The frontend is
 * built once per vpk, so this is fixed at build time; the libraries it shares with the other
 * vpk get theirs at start (citra_vita_main's SetupPaths).
 */

#ifdef AZAHAR_OOT3D_EDITION
#define VITA_DATA_NAME "oot3d-azahar-vita"
/// The edition's folder before the project was renamed: moved to VITA_DATA_NAME on start.
#define VITA_OLD_DATA_DIR "ux0:data/oot-azahar-vita"
#else
#define VITA_DATA_NAME "azahar"
#endif

/// "ux0:data/NAME/", for the console's own calls and fopen.
#define VITA_DATA_DIR "ux0:data/" VITA_DATA_NAME "/"
/// "ux0:/data/NAME/", the form FileUtil and the game list's folders take (file_util.cpp).
#define VITA_DATA_DIR_ROOTED "ux0:/data/" VITA_DATA_NAME "/"
