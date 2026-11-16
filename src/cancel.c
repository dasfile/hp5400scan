/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#include "cancel.h"

#include <stdio.h>
#include <windows.h>

static volatile LONG g_cancel;
static HANDLE g_cancel_event;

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

    /* Optional cross-process cancel event created by hp5400gui.exe. */
    g_cancel_event = OpenEventA(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE,
                                "Local\\hp5400scan_cancel");
}

void cancel_reset(void)
{
    (void)InterlockedExchange(&g_cancel, 0);
    if (g_cancel_event) {
        (void)ResetEvent(g_cancel_event);
    }
}

int cancel_requested(void)
{
    if (g_cancel != 0) {
        return 1;
    }
    if (g_cancel_event &&
        WaitForSingleObject(g_cancel_event, 0) == WAIT_OBJECT_0) {
        return 1;
    }
    return 0;
}
