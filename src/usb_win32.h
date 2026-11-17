/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#ifndef HP5400_USB_WIN32_H
#define HP5400_USB_WIN32_H

#include <stddef.h>
#include <stdint.h>

#include <libusb.h>

#define HP5400_USB_VID          0x03F0
#define HP5400_USB_PID_5400C    0x1005
#define HP5400_USB_PID_5470C    0x1105

#define HP5400_CONTROL_TIMEOUT_MS 5000
#define HP5400_BULK_TIMEOUT_MS    60000

typedef struct {
    libusb_context *ctx;
    libusb_device_handle *handle;

    uint16_t vid;
    uint16_t pid;
    uint8_t bus_number;
    uint8_t device_address;

    int interface_number;
    int claimed;

    uint8_t ep_bulk_in;
    uint8_t ep_bulk_out;
    uint8_t ep_interrupt_in;
} usb_device_t;

/*
 * Open the first device matching vid/pid, print its descriptors, claim
 * interface 0. Returns 0 on success, 2 if not found, 3 on open/claim error.
 */
int usb_open_scanner(usb_device_t *dev, uint16_t vid, uint16_t pid, int debug);

void usb_close_scanner(usb_device_t *dev);

int usb_control_in(usb_device_t *dev, uint8_t request, uint16_t value,
                   uint16_t index, uint8_t *data, uint16_t len,
                   unsigned timeout_ms);

int usb_control_out(usb_device_t *dev, uint8_t request, uint16_t value,
                    uint16_t index, const uint8_t *data, uint16_t len,
                    unsigned timeout_ms);

const char *usb_error_name(int rc);
void usb_print_version(void);

/*
 * Driver state of the scanner as seen by Windows (independent of libusb).
 * USB_DIAG_OTHER_DRIVER means the device is enumerated but is bound to a
 * driver other than WinUSB (for example the original HP usbscan driver).
 */
typedef enum {
    USB_DIAG_NOT_PRESENT = 0,
    USB_DIAG_OTHER_DRIVER = 1,
    USB_DIAG_WINUSB = 2
} usb_diag_t;

/*
 * Look the device up in the Windows device tree and report the driver
 * service bound to it. service/friendly may be NULL and receive the Windows
 * driver service name (e.g. "WinUSB") and the friendly device name.
 */
usb_diag_t usb_diag_driver(uint16_t vid, uint16_t pid,
                           char *service, size_t service_len,
                           char *friendly, size_t friendly_len);

/*
 * Print a human-readable verdict for vid:pid, including what to do next.
 * Used when the scanner cannot be opened.
 */
void usb_print_diagnosis(uint16_t vid, uint16_t pid);

#endif /* HP5400_USB_WIN32_H */
