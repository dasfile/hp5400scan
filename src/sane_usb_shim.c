/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 *
 * Implementation of the sanei_usb subset used by hp5400_sanei.c.
 */
#include "sane_compat.h"
#include "usb_win32.h"

#include <libusb.h>
#include <string.h>

static usb_device_t g_usb;
static int g_usb_open;

SANE_Status sanei_usb_open(SANE_String_Const devname, SANE_Int *dn)
{
    int rc;

    (void)devname;

    if (!dn) {
        return SANE_STATUS_INVAL;
    }

    if (g_usb_open) {
        usb_close_scanner(&g_usb);
        g_usb_open = 0;
    }

    rc = usb_open_scanner(&g_usb, HP5400_USB_VID, HP5400_USB_PID_5470C, 0);
    if (rc == 2) {
        rc = usb_open_scanner(&g_usb, HP5400_USB_VID, HP5400_USB_PID_5400C, 0);
    }
    if (rc != 0) {
        return SANE_STATUS_IO_ERROR;
    }

    g_usb_open = 1;
    *dn = 0;
    return SANE_STATUS_GOOD;
}

void sanei_usb_close(SANE_Int dn)
{
    (void)dn;
    if (g_usb_open) {
        usb_close_scanner(&g_usb);
        g_usb_open = 0;
    }
}

SANE_Status sanei_usb_get_vendor_product(SANE_Int dn, SANE_Word *vendor,
                                         SANE_Word *product)
{
    (void)dn;
    if (!g_usb_open || !vendor || !product) {
        return SANE_STATUS_INVAL;
    }
    *vendor = g_usb.vid;
    *product = g_usb.pid;
    return SANE_STATUS_GOOD;
}

SANE_Status sanei_usb_control_msg(SANE_Int dn, SANE_Int rtype, SANE_Int req,
                                  SANE_Int value, SANE_Int index,
                                  SANE_Int len, SANE_Byte *data)
{
    int rc;

    (void)dn;
    if (!g_usb_open) {
        return SANE_STATUS_INVAL;
    }

    rc = libusb_control_transfer(g_usb.handle, (uint8_t)rtype, (uint8_t)req,
                                 (uint16_t)value, (uint16_t)index, data,
                                 (uint16_t)len, HP5400_CONTROL_TIMEOUT_MS);
    if (rc < 0) {
        return SANE_STATUS_IO_ERROR;
    }
    return SANE_STATUS_GOOD;
}

SANE_Status sanei_usb_read_bulk(SANE_Int dn, SANE_Byte *buffer, size_t *size)
{
    int transferred = 0;
    int rc;

    (void)dn;
    if (!g_usb_open || !buffer || !size) {
        return SANE_STATUS_INVAL;
    }

    rc = libusb_bulk_transfer(g_usb.handle, g_usb.ep_bulk_in, buffer,
                              (int)*size, &transferred,
                              HP5400_BULK_TIMEOUT_MS);
    *size = (size_t)transferred;
    if (rc != 0) {
        return SANE_STATUS_IO_ERROR;
    }
    return SANE_STATUS_GOOD;
}

SANE_Status sanei_usb_write_bulk(SANE_Int dn, const SANE_Byte *buffer,
                                 size_t *size)
{
    int transferred = 0;
    int rc;

    (void)dn;
    if (!g_usb_open || !buffer || !size) {
        return SANE_STATUS_INVAL;
    }

    rc = libusb_bulk_transfer(g_usb.handle, g_usb.ep_bulk_out,
                              (unsigned char *)buffer, (int)*size,
                              &transferred, HP5400_BULK_TIMEOUT_MS);
    *size = (size_t)transferred;
    if (rc != 0) {
        return SANE_STATUS_IO_ERROR;
    }
    return SANE_STATUS_GOOD;
}
