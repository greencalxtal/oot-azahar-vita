// SPDX-License-Identifier: GPL-2.0-or-later

/* syslog.h for the PS Vita.
 *
 * Some VitaSDK newlibs ship no syslog.h, and libressl's compat/syslog.h forwards to one with
 * #include_next. The console has no system logger: the calls are accepted and dropped.
 */

#pragma once

#include <stdarg.h>

#define LOG_EMERG 0
#define LOG_ALERT 1
#define LOG_CRIT 2
#define LOG_ERR 3
#define LOG_WARNING 4
#define LOG_NOTICE 5
#define LOG_INFO 6
#define LOG_DEBUG 7

#define LOG_KERN (0 << 3)
#define LOG_USER (1 << 3)
#define LOG_DAEMON (3 << 3)
#define LOG_AUTH (4 << 3)
#define LOG_LOCAL0 (16 << 3)
#define LOG_LOCAL1 (17 << 3)
#define LOG_LOCAL2 (18 << 3)

#define LOG_PID 0x01
#define LOG_CONS 0x02
#define LOG_NDELAY 0x08

static inline void openlog(const char* ident, int option, int facility) {
    (void)ident;
    (void)option;
    (void)facility;
}

static inline void closelog(void) {}

static inline void vsyslog(int priority, const char* format, va_list ap) {
    (void)priority;
    (void)format;
    (void)ap;
}

static inline void syslog(int priority, const char* format, ...) {
    (void)priority;
    (void)format;
}
