/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 *
 * Minimal sanei_usb API subset required by the SANE hp5400 transport.
 */
#ifndef HP5400_SANEI_USB_SHIM_H
#define HP5400_SANEI_USB_SHIM_H

#include "sane_compat.h"

#ifdef __cplusplus
extern "C" {
#endif

SANE_Status sanei_usb_open(SANE_String_Const devname, SANE_Int *dn);
void sanei_usb_close(SANE_Int dn);

SANE_Status sanei_usb_get_vendor_product(SANE_Int dn, SANE_Word *vendor,
                                         SANE_Word *product);

SANE_Status sanei_usb_control_msg(SANE_Int dn, SANE_Int rtype, SANE_Int req,
                                  SANE_Int value, SANE_Int index,
                                  SANE_Int len, SANE_Byte *data);

SANE_Status sanei_usb_read_bulk(SANE_Int dn, SANE_Byte *buffer,
                                size_t *size);

SANE_Status sanei_usb_write_bulk(SANE_Int dn, const SANE_Byte *buffer,
                                 size_t *size);

#ifdef __cplusplus
}
#endif

#endif /* HP5400_SANEI_USB_SHIM_H */
