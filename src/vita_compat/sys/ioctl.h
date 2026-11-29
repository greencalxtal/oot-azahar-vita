// SPDX-License-Identifier: GPL-2.0-or-later

/* sys/ioctl.h for the PS Vita.
 *
 * Some VitaSDK newlibs ship no sys/ioctl.h. The only request the vendored libraries make is
 * FIONBIO (libressl's BIO_socket_ioctl; enet uses fcntl instead), done here through fcntl's
 * O_NONBLOCK. Anything else fails with ENOTTY.
 */

#pragma once

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>

#ifndef FIONBIO
#define FIONBIO 0x8004667e
#endif

static inline int ioctl(int fd, unsigned long request, ...) {
    if (request != FIONBIO) {
        errno = ENOTTY;
        return -1;
    }
    va_list ap;
    va_start(ap, request);
    const int* on = va_arg(ap, const int*);
    va_end(ap);
    const int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) {
        return -1;
    }
    return fcntl(fd, F_SETFL, (on && *on) ? (flags | O_NONBLOCK) : (flags & ~O_NONBLOCK));
}
