// SPDX-License-Identifier: GPL-2.0-or-later

/* sys/mman.h for the PS Vita.
 *
 * Some VitaSDK newlibs ship no sys/mman.h. Its one user in this build is httplib's file
 * mapping for serving static files, which the console never does. The console has no file
 * mapping: mmap always fails with ENOSYS.
 *
 * It fails with NULL rather than MAP_FAILED on purpose: httplib tests the result against
 * nullptr, and would take MAP_FAILED for a mapping. boost::iostreams' mapped_file, which does
 * test MAP_FAILED, is left out of the Vita build (externals/CMakeLists.txt).
 */

#pragma once

#include <errno.h>
#include <stddef.h>
#include <sys/types.h>

#define PROT_NONE 0x0
#define PROT_READ 0x1
#define PROT_WRITE 0x2
#define PROT_EXEC 0x4

#define MAP_SHARED 0x01
#define MAP_PRIVATE 0x02
#define MAP_FIXED 0x10
#define MAP_ANONYMOUS 0x20
#define MAP_ANON MAP_ANONYMOUS
#define MAP_FAILED ((void*)-1)

static inline void* mmap(void* addr, size_t length, int prot, int flags, int fd, off_t offset) {
    (void)addr;
    (void)length;
    (void)prot;
    (void)flags;
    (void)fd;
    (void)offset;
    errno = ENOSYS;
    return NULL;
}

static inline int munmap(void* addr, size_t length) {
    (void)addr;
    (void)length;
    errno = EINVAL;
    return -1;
}
