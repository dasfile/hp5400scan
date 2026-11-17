/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cancel.h"
#include "hp5400.h"
#include "hp5400_debug.h"
#include "hp5400_internal.h"
#include "image.h"
#include "image_transform.h"
#include "log.h"
#include "usb_win32.h"

#define CMD_GETVERSION 0x1200
#define MM_TO_UNITS(mm) ((int)((mm) * 300.0 / 25.4 + 0.5))

typedef struct {
    int smoke;
    int preview;
    int scan;
    int debug;
    int dpi;
    image_mode_t mode;
    double x_mm;
    double y_mm;
    double w_mm;
    double h_mm;
    double gamma;
    int invert;
    int swap_rb;
    int sharpen;
    const char *output;
} options_t;

static void usage(const char *argv0)
{
    printf("Usage:\n");
    printf("  %s --smoke [--verbose|--debug]\n", argv0);
    printf("  %s --preview [--output out.png] [--verbose|--debug]\n", argv0);
    printf("  %s --scan [--dpi N] [--mode color|gray|lineart]\n", argv0);
    printf("            [--area x,y,w,h] [--output out.png|out.ppm]\n");
    printf("\n");
    printf("  --smoke    find the scanner and read firmware version; no movement\n");
    printf("  --preview  full page at 75 dpi to output.ppm (moves the carriage!)\n");
    printf("  --scan     scan with the given parameters (moves the carriage!)\n");
    printf("  --dpi N    scan resolution, default 300\n");
    printf("  --mode M   color (default), gray, lineart\n");
    printf("  --area     x,y,w,h in millimetres, default 0,0,216,297\n");
    printf("  --output   output file; default scan.png for --scan\n");
    printf("  --raw      disable tone curves (identity)\n");
    printf("  --invert   invert 8-bit samples (diagnostic)\n");
    printf("  --gamma N  custom gamma instead of default curves (1.0 = linear)\n");
    printf("  --swap-rb  swap red and blue channels (diagnostic)\n");
    printf("  --sharpen N  unsharp mask amount 0..200, default 0 (off)\n");
    printf("  --verbose  informational logging (default)\n");
    printf("  --debug    libusb debug logging\n");
    printf("  --help     show this help\n");
    printf("\n");
    printf("--smoke does not move the scanner carriage.\n");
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

static int has_png_ext(const char *path)
{
    const char *dot = strrchr(path, '.');
    return dot && _stricmp(dot, ".png") == 0;
}

static int parse_mode(const char *s, image_mode_t *mode)
{
    if (strcmp(s, "color") == 0) {
        *mode = IMAGE_MODE_COLOR;
        return 0;
    }
    if (strcmp(s, "gray") == 0 || strcmp(s, "grey") == 0) {
        *mode = IMAGE_MODE_GRAY;
        return 0;
    }
    if (strcmp(s, "lineart") == 0) {
        *mode = IMAGE_MODE_LINEART;
        return 0;
    }
    return -1;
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

static int run_preview(const options_t *o)
{
    THWParams scanner;
    int rc;

    LOG_WARN("preview will move the scanner carriage; keep the power switch reachable");
    cancel_reset();
    hp5400_dbg_start();
    (void)InitHp5400_internal();

    if (HP5400Open(&scanner, NULL) < 0) {
        LOG_ERROR("HP5400Open failed");
        (void)FreeHp5400_internal();
        return 4;
    }

    rc = PreviewScan(scanner.iXferHandle);
    HP5400Close(&scanner);
    (void)FreeHp5400_internal();

    if (rc < 0) {
        LOG_ERROR("PreviewScan failed");
        return 4;
    }

    if (o->output) {
        if (!has_png_ext(o->output)) {
            LOG_ERROR("preview conversion supports only .png output");
            return 1;
        }
        if (image_convert_ppm("output.ppm", o->output, o->mode,
                              o->sharpen) != 0) {
            return 4;
        }
    }

    LOG_INFO("preview written to %s", o->output ? o->output : "output.ppm");
    return 0;
}

static int run_scan(const options_t *o)
{
    THWParams scanner;
    TScanParams params;
    const char *ppm_path;
    char temp_ppm[512];
    int to_png;
    int rc;

    if (!o->output) {
        LOG_ERROR("--scan requires an output file");
        return 1;
    }

    to_png = has_png_ext(o->output);
    if (o->mode != IMAGE_MODE_COLOR && !to_png) {
        LOG_ERROR("gray/lineart modes require .png output");
        return 1;
    }

    if (to_png) {
        snprintf(temp_ppm, sizeof(temp_ppm), "output.ppm");
        ppm_path = temp_ppm;
    } else {
        ppm_path = o->output;
    }

    memset(&params, 0, sizeof(params));
    params.iDpi = o->dpi;
    params.iLpi = o->dpi;
    params.iLeft = MM_TO_UNITS(o->x_mm);
    params.iTop = MM_TO_UNITS(o->y_mm);
    params.iWidth = MM_TO_UNITS(o->w_mm);
    params.iHeight = MM_TO_UNITS(o->h_mm);
    params.iColourOffset = 0;

    LOG_WARN("scan will move the scanner carriage; keep the power switch reachable");
    cancel_reset();
    LOG_INFO("scan: dpi=%d mode=%d area=%.1f,%.1f %.1fx%.1f mm -> %s",
             o->dpi, (int)o->mode, o->x_mm, o->y_mm, o->w_mm, o->h_mm,
             o->output);

    hp5400_dbg_start();
    (void)InitHp5400_internal();

    if (HP5400Open(&scanner, NULL) < 0) {
        LOG_ERROR("HP5400Open failed");
        (void)FreeHp5400_internal();
        return 4;
    }

    rc = hp5400_scan(scanner.iXferHandle, &params, &scanner, ppm_path);
    HP5400Close(&scanner);
    (void)FreeHp5400_internal();

    if (rc < 0) {
        LOG_ERROR("hp5400_scan failed");
        return 4;
    }

    if (to_png &&
        image_convert_ppm(ppm_path, o->output, o->mode, o->sharpen) != 0) {
        return 4;
    }

    LOG_INFO("scan written to %s", o->output);
    return 0;
}

int main(int argc, char **argv)
{
    options_t o;
    int actions = 0;

    memset(&o, 0, sizeof(o));
    o.dpi = 300;
    o.mode = IMAGE_MODE_COLOR;
    o.w_mm = 216.0;
    o.h_mm = 297.0;
    o.gamma = 0.0; /* use default per-channel curves */

    log_set_level(LOG_LEVEL_INFO);
    cancel_init();

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--smoke") == 0) {
            o.smoke = 1;
        } else if (strcmp(argv[i], "--preview") == 0) {
            o.preview = 1;
        } else if (strcmp(argv[i], "--scan") == 0) {
            o.scan = 1;
        } else if (strcmp(argv[i], "--verbose") == 0) {
            log_set_level(LOG_LEVEL_INFO);
        } else if (strcmp(argv[i], "--debug") == 0) {
            log_set_level(LOG_LEVEL_DEBUG);
            o.debug = 1;
        } else if (strcmp(argv[i], "--help") == 0 ||
                   strcmp(argv[i], "-h") == 0) {
            usage(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "--dpi") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--dpi requires a value\n");
                return 1;
            }
            o.dpi = atoi(argv[i]);
            if (o.dpi <= 0) {
                fprintf(stderr, "invalid --dpi: %s\n", argv[i]);
                return 1;
            }
        } else if (strcmp(argv[i], "--mode") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--mode requires a value\n");
                return 1;
            }
            if (parse_mode(argv[i], &o.mode) != 0) {
                fprintf(stderr, "invalid --mode: %s\n", argv[i]);
                return 1;
            }
        } else if (strcmp(argv[i], "--area") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--area requires x,y,w,h\n");
                return 1;
            }
            if (sscanf(argv[i], "%lf,%lf,%lf,%lf",
                       &o.x_mm, &o.y_mm, &o.w_mm, &o.h_mm) != 4) {
                fprintf(stderr, "invalid --area: %s\n", argv[i]);
                return 1;
            }
        } else if (strcmp(argv[i], "--output") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--output requires a file name\n");
                return 1;
            }
            o.output = argv[i];
        } else if (strcmp(argv[i], "--raw") == 0) {
            o.gamma = 1.0;
            o.invert = 0;
            o.swap_rb = 0;
        } else if (strcmp(argv[i], "--invert") == 0) {
            o.invert = 1;
        } else if (strcmp(argv[i], "--swap-rb") == 0) {
            o.swap_rb = 1;
        } else if (strcmp(argv[i], "--sharpen") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--sharpen requires a value\n");
                return 1;
            }
            o.sharpen = atoi(argv[i]);
            if (o.sharpen < 0 || o.sharpen > 200) {
                fprintf(stderr, "invalid --sharpen: %s\n", argv[i]);
                return 1;
            }
        } else if (strcmp(argv[i], "--gamma") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--gamma requires a value\n");
                return 1;
            }
            o.gamma = atof(argv[i]);
            if (o.gamma <= 0.0) {
                fprintf(stderr, "invalid --gamma: %s\n", argv[i]);
                return 1;
            }
        } else {
            fprintf(stderr, "unknown argument: %s\n", argv[i]);
            usage(argv[0]);
            return 1;
        }
    }

    actions = o.smoke + o.preview + o.scan;
    if (actions > 1) {
        fprintf(stderr, "choose exactly one of --smoke, --preview, --scan\n");
        return 1;
    }
    if (actions == 0) {
        usage(argv[0]);
        return 0;
    }

    if (o.w_mm <= 0.0 || o.h_mm <= 0.0 || o.x_mm < 0.0 || o.y_mm < 0.0) {
        fprintf(stderr, "invalid scan area\n");
        return 1;
    }

    if (o.smoke) {
        return run_smoke(o.debug);
    }

    image_transform_set(o.gamma, o.invert, o.swap_rb);

    if (o.preview) {
        return run_preview(&o);
    }

    if (!o.output) {
        o.output = "scan.png";
    }
    return run_scan(&o);
}
