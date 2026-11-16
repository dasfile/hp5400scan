/* SPDX-License-Identifier: GPL-2.0-only
 * Copyright (C) 2026 hp5400scan contributors
 */
#include "cancel.h"

#include <stdio.h>
#include <windows.h>

static volatile LONG g_cancel;

static BOOL WINAPI ctrl_handler(DWORD type)
{
    if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT) {
        if (InterlockedExchange(&g_cancel, 1) == 0) {
            fprintf(stderr, "[WARN] cancel requested, finishing safely...\n");
            return TRUE;
        }
        return FALSE; /* second Ctrl+C terminates immediately */
    }
    return FALSE;
}

void cancel_init(void)
{
    (void)SetConsoleCtrlHandler(ctrl_handler, TRUE);
}

void cancel_reset(void)
{
    (void)InterlockedExchange(&g_cancel, 0);
}

int cancel_requested(void)
{
    return g_cancel != 0;
}
