/* SPDX-License-Identifier: GPL-2.0-only
 * Copyright (C) 2026 hp5400scan contributors
 */
#include <stdio.h>
#include <string.h>

#include "log.h"
#include "usb_win32.h"

#define CMD_GETVERSION 0x1200

static void usage(const char *argv0)
{
    printf("Usage: %s --smoke [--verbose|--debug]\n", argv0);
    printf("\n");
    printf("  --smoke    find the scanner, open WinUSB interface, read firmware version\n");
    printf("  --verbose  informational logging (default)\n");
    printf("  --debug    libusb debug logging\n");
    printf("  --help     show this help\n");
    printf("\n");
    printf("This command does not move the scanner carriage.\n");
}

static void dump_bytes(const uint8_t *data, int len)
{
    char ascii[65];
    int i;

    printf("hex:   ");
    for (i = 0; i < len; ++i) {
        printf("%02X", data[i]);
    }
    printf("\n");

    for (i = 0; i < len && i < 64; ++i) {
        unsigned char c = data[i];
        ascii[i] = (c >= 0x20 && c <= 0x7E) ? (char)c : '.';
    }
    ascii[i] = '\0';
    printf("ascii: %s\n", ascii);
}

static int run_smoke(int debug)
{
    static const uint16_t pids[] = {
        HP5400_USB_PID_5470C,
        HP5400_USB_PID_5400C
    };
    usb_device_t dev;
    uint8_t buf[33];
    int rc = 2;
    int n;

    usb_print_version();

    for (size_t i = 0; i < sizeof(pids) / sizeof(pids[0]); ++i) {
        rc = usb_open_scanner(&dev, HP5400_USB_VID, pids[i], debug);
        if (rc == 0) {
            break;
        }
        if (rc == 3) {
            return 3;
        }
    }

    if (rc != 0) {
        return rc;
    }

    memset(buf, 0, sizeof(buf));
    n = usb_control_in(&dev, 0x04, CMD_GETVERSION, 0, buf, 32,
                       HP5400_CONTROL_TIMEOUT_MS);
    if (n < 0) {
        usb_close_scanner(&dev);
        return 4;
    }

    printf("version length: %d\n", n);
    dump_bytes(buf, n);

    /* The first byte is a length/status byte (0x00), the string starts at +1. */
    if (strstr((const char *)buf + 1, "SilitekIBlizd C3 ScannerV0.84") != NULL ||
        strstr((const char *)buf + 1, "SilitekIBlizd C3 ScannerV0.86") != NULL) {
        LOG_INFO("smoke OK: known firmware version");
        usb_close_scanner(&dev);
        return 0;
    }

    LOG_WARN("smoke: unknown firmware version");
    usb_close_scanner(&dev);
    return 5;
}

int main(int argc, char **argv)
{
    int smoke = 0;
    int debug = 0;

    log_set_level(LOG_LEVEL_INFO);

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--smoke") == 0) {
            smoke = 1;
        } else if (strcmp(argv[i], "--verbose") == 0) {
            log_set_level(LOG_LEVEL_INFO);
        } else if (strcmp(argv[i], "--debug") == 0) {
            log_set_level(LOG_LEVEL_DEBUG);
            debug = 1;
        } else if (strcmp(argv[i], "--help") == 0 ||
                   strcmp(argv[i], "-h") == 0) {
            usage(argv[0]);
            return 0;
        } else {
            fprintf(stderr, "unknown argument: %s\n", argv[i]);
            usage(argv[0]);
            return 1;
        }
    }

    if (!smoke) {
        usage(argv[0]);
        return 0;
    }

    return run_smoke(debug);
}
