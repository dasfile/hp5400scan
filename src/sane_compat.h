/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 *
 * Minimal SANE type compatibility layer for the ported hp5400 backend.
 */
#ifndef HP5400_SANE_COMPAT_H
#define HP5400_SANE_COMPAT_H

#include <stddef.h>
#include <stdint.h>

#ifdef _WIN32
#include <winsock2.h>		/* u_long, htons, htonl */
#endif

typedef uint8_t SANE_Byte;
typedef int32_t SANE_Word;
typedef int32_t SANE_Int;
typedef int SANE_Bool;
typedef const char *SANE_String_Const;

typedef enum {
    SANE_STATUS_GOOD = 0,
    SANE_STATUS_UNSUPPORTED,
    SANE_STATUS_CANCELLED,
    SANE_STATUS_DEVICE_BUSY,
    SANE_STATUS_INVAL,
    SANE_STATUS_EOF,
    SANE_STATUS_JAMMED,
    SANE_STATUS_NO_DOCS,
    SANE_STATUS_COVER_OPEN,
    SANE_STATUS_IO_ERROR,
    SANE_STATUS_NO_MEM,
    SANE_STATUS_ACCESS_DENIED
} SANE_Status;

#ifndef SANE_TRUE
#define SANE_TRUE 1
#endif
#ifndef SANE_FALSE
#define SANE_FALSE 0
#endif

static inline const char *sane_strstatus(SANE_Status status)
{
    switch (status) {
    case SANE_STATUS_GOOD: return "good";
    case SANE_STATUS_UNSUPPORTED: return "unsupported";
    case SANE_STATUS_CANCELLED: return "cancelled";
    case SANE_STATUS_DEVICE_BUSY: return "device busy";
    case SANE_STATUS_INVAL: return "invalid argument";
    case SANE_STATUS_EOF: return "end of file";
    case SANE_STATUS_JAMMED: return "jammed";
    case SANE_STATUS_NO_DOCS: return "no documents";
    case SANE_STATUS_COVER_OPEN: return "cover open";
    case SANE_STATUS_IO_ERROR: return "I/O error";
    case SANE_STATUS_NO_MEM: return "out of memory";
    case SANE_STATUS_ACCESS_DENIED: return "access denied";
    default: return "unknown";
    }
}

/* Linux USB ch9 constants used by SANE's sanei_usb API. */
#ifndef USB_DIR_OUT
#define USB_DIR_OUT 0x00
#endif
#ifndef USB_DIR_IN
#define USB_DIR_IN 0x80
#endif
#ifndef USB_TYPE_VENDOR
#define USB_TYPE_VENDOR (0x02 << 5)
#endif
#ifndef USB_RECIP_DEVICE
#define USB_RECIP_DEVICE 0x00
#endif

#ifndef HP5400_SANE_STATIC
#define HP5400_SANE_STATIC
#endif

#endif /* HP5400_SANE_COMPAT_H */
