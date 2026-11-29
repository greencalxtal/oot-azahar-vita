// SPDX-License-Identifier: GPL-2.0-or-later

/* sys/un.h for the PS Vita.
 *
 * Some VitaSDK newlibs ship no sys/un.h, which boost::asio's socket headers include
 * unconditionally. The console has no local sockets: this is only the BSD address layout
 * (the console's struct sockaddr is BSD's, with sa_len first) so the headers compile.
 */

#pragma once

#include <sys/socket.h>

struct sockaddr_un {
    uint8_t sun_len;
    sa_family_t sun_family;
    char sun_path[104];
};
