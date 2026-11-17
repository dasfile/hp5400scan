/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#include "usb_win32.h"

#include <stdio.h>
#include <string.h>

#include "log.h"

#include <windows.h>
#include <setupapi.h>

const char *usb_error_name(int rc)
{
    const char *name = libusb_error_name(rc);
    return name ? name : "LIBUSB_ERROR_UNKNOWN";
}

void usb_print_version(void)
{
    const struct libusb_version *v = libusb_get_version();
    LOG_INFO("libusb %u.%u.%u.%u%s",
             v->major, v->minor, v->micro, v->nano,
             v->rc ? v->rc : "");
}

usb_diag_t usb_diag_driver(uint16_t vid, uint16_t pid,
                           char *service, size_t service_len,
                           char *friendly, size_t friendly_len)
{
    HDEVINFO set;
    SP_DEVINFO_DATA info;
    DWORD index;
    char want[40];
    usb_diag_t result = USB_DIAG_NOT_PRESENT;
    int have_parent = 0;

    if (service && service_len > 0) {
        service[0] = '\0';
    }
    if (friendly && friendly_len > 0) {
        friendly[0] = '\0';
    }

    snprintf(want, sizeof(want), "VID_%04X&PID_%04X",
             (unsigned)vid, (unsigned)pid);

    set = SetupDiGetClassDevsA(NULL, "USB", NULL,
                               DIGCF_PRESENT | DIGCF_ALLCLASSES);
    if (set == INVALID_HANDLE_VALUE) {
        return USB_DIAG_NOT_PRESENT;
    }

    for (index = 0; ; ++index) {
        char instance[512];
        char svc[128] = "";
        char name[256] = "";
        DWORD type = 0;
        DWORD size = 0;
        usb_diag_t state;
        int is_child;

        memset(&info, 0, sizeof(info));
        info.cbSize = sizeof(info);
        if (!SetupDiEnumDeviceInfo(set, index, &info)) {
            break;
        }

        instance[0] = '\0';
        if (!SetupDiGetDeviceInstanceIdA(set, &info, instance,
                                         (DWORD)sizeof(instance), NULL)) {
            continue;
        }
        if (!strstr(instance, want)) {
            continue;
        }

        (void)SetupDiGetDeviceRegistryPropertyA(
            set, &info, SPDRP_SERVICE, &type, (PBYTE)svc,
            (DWORD)sizeof(svc), &size);
        (void)SetupDiGetDeviceRegistryPropertyA(
            set, &info, SPDRP_FRIENDLYNAME, &type, (PBYTE)name,
            (DWORD)sizeof(name), &size);

        /* USB\VID_xxxx&PID_yyyy&MI_00\... is a child interface. */
        is_child = strstr(instance, "&MI_") != NULL;
        state = (_stricmp(svc, "WinUSB") == 0) ? USB_DIAG_WINUSB
                                               : USB_DIAG_OTHER_DRIVER;

        if (!is_child) {
            result = state;
            have_parent = 1;
            if (service && service_len > 0) {
                snprintf(service, service_len, "%s", svc);
            }
            if (friendly && friendly_len > 0) {
                snprintf(friendly, friendly_len, "%s", name);
            }
            if (state == USB_DIAG_WINUSB) {
                break;
            }
        } else if (!have_parent) {
            result = state;
            if (service && service_len > 0) {
                snprintf(service, service_len, "%s", svc);
            }
            if (friendly && friendly_len > 0) {
                snprintf(friendly, friendly_len, "%s", name);
            }
        }
    }

    SetupDiDestroyDeviceInfoList(set);
    return result;
}

void usb_print_diagnosis(uint16_t vid, uint16_t pid)
{
    char service[128] = "";
    char friendly[256] = "";
    usb_diag_t state = usb_diag_driver(vid, pid, service, sizeof(service),
                                       friendly, sizeof(friendly));

    if (state == USB_DIAG_NOT_PRESENT) {
        LOG_ERROR("scanner %04X:%04X is not present on the USB bus",
                  (unsigned)vid, (unsigned)pid);
        LOG_ERROR("hint: check the USB cable and power supply, try another USB port");
        LOG_ERROR("hint: close VirtualBox/VMware USB filters that may hold the scanner");
        return;
    }

    if (state == USB_DIAG_WINUSB) {
        LOG_ERROR("scanner %04X:%04X is bound to WinUSB but libusb cannot open it",
                  (unsigned)vid, (unsigned)pid);
        LOG_ERROR("hint: close other scanner software (HP tools, GIMP, VM), then replug USB");
        return;
    }

    LOG_ERROR("scanner %04X:%04X found in Windows, driver service: %s",
              (unsigned)vid, (unsigned)pid,
              service[0] ? service : "(none)");
    if (friendly[0]) {
        LOG_ERROR("device name: %s", friendly);
    }
    LOG_ERROR("hint: run Zadig -> Options -> List All Devices ->");
    LOG_ERROR("hint:   HP Scanjet 5400C Series (03F0 1105) -> WinUSB -> Install Driver");
    LOG_ERROR("hint: after rebinding, WIA/TWAIN apps will no longer see the scanner (expected)");
}

static void print_descriptors(const struct libusb_device_descriptor *dd,
                              const struct libusb_config_descriptor *cfg)
{
    LOG_INFO("device %04X:%04X bcdUSB=%04X bcdDevice=%04X class=%02X/%02X/%02X",
             dd->idVendor, dd->idProduct, dd->bcdUSB, dd->bcdDevice,
             dd->bDeviceClass, dd->bDeviceSubClass, dd->bDeviceProtocol);

    LOG_INFO("config: interfaces=%u value=%u attrs=%02X maxpower=%u",
             cfg->bNumInterfaces, cfg->bConfigurationValue,
             cfg->bmAttributes, cfg->MaxPower);

    for (int i = 0; i < cfg->bNumInterfaces; ++i) {
        const struct libusb_interface *intf = &cfg->interface[i];
        for (int a = 0; a < intf->num_altsetting; ++a) {
            const struct libusb_interface_descriptor *id = &intf->altsetting[a];
            LOG_INFO("  interface %u alt %u class=%02X subclass=%02X proto=%02X endpoints=%u",
                     id->bInterfaceNumber, id->bAlternateSetting,
                     id->bInterfaceClass, id->bInterfaceSubClass,
                     id->bInterfaceProtocol, id->bNumEndpoints);

            for (int e = 0; e < id->bNumEndpoints; ++e) {
                const struct libusb_endpoint_descriptor *ep = &id->endpoint[e];
                const char *type = "?";
                switch (ep->bmAttributes & LIBUSB_TRANSFER_TYPE_MASK) {
                case LIBUSB_TRANSFER_TYPE_CONTROL:     type = "CONTROL"; break;
                case LIBUSB_TRANSFER_TYPE_ISOCHRONOUS: type = "ISO"; break;
                case LIBUSB_TRANSFER_TYPE_BULK:        type = "BULK"; break;
                case LIBUSB_TRANSFER_TYPE_INTERRUPT:   type = "INTERRUPT"; break;
                default: break;
                }
                LOG_INFO("    ep 0x%02X type=%s maxpacket=%u interval=%u",
                         ep->bEndpointAddress, type,
                         ep->wMaxPacketSize, ep->bInterval);
            }
        }
    }
}

int usb_open_scanner(usb_device_t *dev, uint16_t vid, uint16_t pid, int debug)
{
    libusb_device **list = NULL;
    struct libusb_device_descriptor dd;
    struct libusb_config_descriptor *cfg = NULL;
    ssize_t count;
    int rc;

    memset(dev, 0, sizeof(*dev));
    dev->vid = vid;
    dev->pid = pid;

    rc = libusb_init(&dev->ctx);
    if (rc != 0) {
        LOG_ERROR("libusb_init failed: %s (%d)", usb_error_name(rc), rc);
        return 3;
    }

    if (debug) {
        (void)libusb_set_option(dev->ctx, LIBUSB_OPTION_LOG_LEVEL,
                                LIBUSB_LOG_LEVEL_DEBUG);
    }

    count = libusb_get_device_list(dev->ctx, &list);
    if (count < 0) {
        LOG_ERROR("libusb_get_device_list failed: %s (%d)",
                  usb_error_name((int)count), (int)count);
        libusb_exit(dev->ctx);
        dev->ctx = NULL;
        return 3;
    }

    LOG_DEBUG("libusb device count: %ld", (long)count);

    for (ssize_t i = 0; i < count; ++i) {
        libusb_device *d = list[i];
        rc = libusb_get_device_descriptor(d, &dd);
        if (rc != 0) {
            continue;
        }
        if (dd.idVendor != vid || dd.idProduct != pid) {
            continue;
        }

        dev->bus_number = libusb_get_bus_number(d);
        dev->device_address = libusb_get_device_address(d);
        LOG_INFO("found %04X:%04X at bus %u address %u",
                 dd.idVendor, dd.idProduct,
                 dev->bus_number, dev->device_address);

        rc = libusb_open(d, &dev->handle);
        if (rc != 0) {
            LOG_ERROR("libusb_open failed: %s (%d)", usb_error_name(rc), rc);
            usb_print_diagnosis(vid, pid);
            libusb_free_device_list(list, 1);
            libusb_exit(dev->ctx);
            dev->ctx = NULL;
            return 3;
        }

        rc = libusb_get_active_config_descriptor(d, &cfg);
        if (rc != 0) {
            LOG_ERROR("libusb_get_active_config_descriptor failed: %s (%d)",
                      usb_error_name(rc), rc);
        } else {
            print_descriptors(&dd, cfg);
            for (int ii = 0; ii < cfg->bNumInterfaces; ++ii) {
                const struct libusb_interface *intf = &cfg->interface[ii];
                for (int a = 0; a < intf->num_altsetting; ++a) {
                    const struct libusb_interface_descriptor *id =
                        &intf->altsetting[a];
                    if (id->bInterfaceNumber != 0) {
                        continue;
                    }
                    for (int e = 0; e < id->bNumEndpoints; ++e) {
                        const struct libusb_endpoint_descriptor *ep =
                            &id->endpoint[e];
                        uint8_t type = ep->bmAttributes & LIBUSB_TRANSFER_TYPE_MASK;
                        if (type == LIBUSB_TRANSFER_TYPE_BULK) {
                            if (ep->bEndpointAddress & LIBUSB_ENDPOINT_IN) {
                                dev->ep_bulk_in = ep->bEndpointAddress;
                            } else {
                                dev->ep_bulk_out = ep->bEndpointAddress;
                            }
                        } else if (type == LIBUSB_TRANSFER_TYPE_INTERRUPT &&
                                   (ep->bEndpointAddress & LIBUSB_ENDPOINT_IN)) {
                            dev->ep_interrupt_in = ep->bEndpointAddress;
                        }
                    }
                }
            }
            libusb_free_config_descriptor(cfg);
            cfg = NULL;
        }

        dev->interface_number = 0;
        rc = libusb_claim_interface(dev->handle, dev->interface_number);
        if (rc != 0) {
            LOG_ERROR("libusb_claim_interface(%d) failed: %s (%d)",
                      dev->interface_number, usb_error_name(rc), rc);
            usb_print_diagnosis(vid, pid);
            libusb_close(dev->handle);
            dev->handle = NULL;
            libusb_free_device_list(list, 1);
            libusb_exit(dev->ctx);
            dev->ctx = NULL;
            return 3;
        }
        dev->claimed = 1;

        LOG_INFO("interface %d claimed", dev->interface_number);
        LOG_INFO("endpoints: bulk-in=0x%02X bulk-out=0x%02X interrupt-in=0x%02X",
                 dev->ep_bulk_in, dev->ep_bulk_out, dev->ep_interrupt_in);

        libusb_free_device_list(list, 1);
        return 0;
    }

    libusb_free_device_list(list, 1);
    libusb_exit(dev->ctx);
    dev->ctx = NULL;
    LOG_ERROR("device %04X:%04X not found", vid, pid);
    usb_print_diagnosis(vid, pid);
    return 2;
}

void usb_close_scanner(usb_device_t *dev)
{
    if (!dev) {
        return;
    }
    if (dev->handle) {
        if (dev->claimed) {
            (void)libusb_release_interface(dev->handle, dev->interface_number);
            dev->claimed = 0;
        }
        libusb_close(dev->handle);
        dev->handle = NULL;
    }
    if (dev->ctx) {
        libusb_exit(dev->ctx);
        dev->ctx = NULL;
    }
}

int usb_control_in(usb_device_t *dev, uint8_t request, uint16_t value,
                   uint16_t index, uint8_t *data, uint16_t len,
                   unsigned timeout_ms)
{
    int rc = libusb_control_transfer(dev->handle,
                                     LIBUSB_ENDPOINT_IN |
                                         LIBUSB_REQUEST_TYPE_VENDOR |
                                         LIBUSB_RECIPIENT_DEVICE,
                                     request, value, index, data, len,
                                     timeout_ms);
    if (rc < 0) {
        LOG_ERROR("control IN req=0x%02X value=0x%04X failed: %s (%d)",
                  request, value, usb_error_name(rc), rc);
        return rc;
    }
    LOG_DEBUG("control IN req=0x%02X value=0x%04X len=%u -> %d",
              request, value, len, rc);
    return rc;
}

int usb_control_out(usb_device_t *dev, uint8_t request, uint16_t value,
                    uint16_t index, const uint8_t *data, uint16_t len,
                    unsigned timeout_ms)
{
    int rc = libusb_control_transfer(dev->handle,
                                     LIBUSB_ENDPOINT_OUT |
                                         LIBUSB_REQUEST_TYPE_VENDOR |
                                         LIBUSB_RECIPIENT_DEVICE,
                                     request, value, index,
                                     (unsigned char *)data, len, timeout_ms);
    if (rc < 0) {
        LOG_ERROR("control OUT req=0x%02X value=0x%04X failed: %s (%d)",
                  request, value, usb_error_name(rc), rc);
        return rc;
    }
    LOG_DEBUG("control OUT req=0x%02X value=0x%04X len=%u -> %d",
              request, value, len, rc);
    return rc;
}

