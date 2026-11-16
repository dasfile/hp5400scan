/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#include "log.h"

#include <stdarg.h>
#include <stdio.h>

static log_level_t g_level = LOG_LEVEL_INFO;

void log_set_level(log_level_t level)
{
    g_level = level;
}

log_level_t log_get_level(void)
{
    return g_level;
}

void log_msg(log_level_t level, const char *fmt, ...)
{
    static const char *names[] = { "ERROR", "WARN", "INFO", "DEBUG" };
    va_list ap;

    if (level > g_level) {
        return;
    }

    fprintf(stderr, "[%s] ", names[level]);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}
