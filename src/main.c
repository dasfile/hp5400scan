/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cancel.h"
#include "color.h"
#include "image.h"
#include "log.h"
#include "scan_api.h"
#include "usb_win32.h"

#ifndef HP5400SCAN_VERSION
#define HP5400SCAN_VERSION "0.0.0-dev"
#endif

#define CMD_GETVERSION 0x1200

typedef struct {
    int smoke;
    int preview;
    int scan;
    int doctor;
    int dry_run;
    int debug;
    uint16_t vid;
    uint16_t pid;
    int dpi;
    image_mode_t mode;
    double x_mm;
    double y_mm;
    double w_mm;
    double h_mm;
    double gamma;
    int invert;
    int swap_rb;
    int no_color;
    int sharpen;
    int brightness;
    int contrast;
    int color_offset;
    int area_unit;
    const char *output;
    const char *icc;
    int icc_intent;
    int no_srgb_tag;
    const char *export_icc;
} options_t;

static void usage(const char *argv0)
{
    printf("Usage:\n");
    printf("  %s --smoke [--verbose|--debug]\n", argv0);
    printf("  %s --preview [--output out.png] [--verbose|--debug]\n", argv0);
    printf("  %s --scan [--dpi N] [--mode color|gray|lineart]\n", argv0);
    printf("            [--area x,y,w,h] [--output out.png|out.ppm]\n");
    printf("  %s --doctor [--vid 0x03F0 --pid 0x1105] [--verbose]\n", argv0);
    printf("  %s --version\n", argv0);
    printf("\n");
    printf("  --smoke    find the scanner and read firmware version; no movement\n");
    printf("  --preview  full page at 75 dpi to output.ppm (moves the carriage!)\n");
    printf("  --scan     scan with the given parameters (moves the carriage!)\n");
    printf("  --doctor   check USB/WinUSB driver state; no movement, safe to run\n");
    printf("  --dpi N    scan resolution: 75, 150, 300, 600, 1200\n");
    printf("             (2400 experimental), default 300\n");
    printf("  --mode M   color (default), gray, lineart\n");
    printf("  --area     x,y,w,h, default 0,0,216,297\n");
    printf("  --area-unit mm|cm|in|px, default mm\n");
    printf("  --output   output file; default scan.png for --scan\n");
    printf("  --no-color disable tone curves and colour matrix (identity)\n");
    printf("  --raw      deprecated alias for --no-color\n");
    printf("  --invert   invert 8-bit samples (diagnostic)\n");
    printf("  --gamma N  custom gamma instead of default curves (1.0 = linear)\n");
    printf("  --swap-rb  swap red and blue channels (diagnostic)\n");
    printf("  --sharpen N  unsharp mask amount 0..200, default 0 (off)\n");
    printf("  --brightness N  -100..100, default 0\n");
    printf("  --contrast N    -100..100, default 0\n");
    printf("  --color-offset N  experimental colour line offset, default 0\n");
    printf("  --icc FILE       input ICC profile: curves off, convert to sRGB\n");
    printf("  --icc-intent M   perceptual|relative|saturation|absolute (default relative)\n");
    printf("  --no-srgb-tag    do not embed sRGB metadata into PNG/JPEG\n");
    printf("  --export-icc F   write built-in tone curves as an ICC profile and exit\n");
    printf("  --dry-run  print resolved scan parameters and exit (no hardware)\n");
    printf("  --vid/--pid  override USB IDs for --doctor (default 03F0, both PIDs)\n");
    printf("  --verbose  informational logging (default)\n");
    printf("  --debug    libusb debug logging\n");
    printf("  --version  print version and exit\n");
    printf("  --help     show this help\n");
    printf("\n");
    printf("--smoke and --doctor do not move the scanner carriage.\n");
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

static int run_doctor(uint16_t vid, uint16_t pid, int debug)
{
    static const uint16_t auto_pids[] = {
        HP5400_USB_PID_5470C,
        HP5400_USB_PID_5400C
    };
    usb_device_t dev;
    int ready = 0;

    printf("hp5400scan %s\n", HP5400SCAN_VERSION);
    usb_print_version();

    if (pid != 0) {
        printf("\n-- checking %04X:%04X --\n", (unsigned)vid, (unsigned)pid);
        ready = usb_open_scanner(&dev, vid, pid, debug) == 0;
    } else {
        for (size_t i = 0; i < sizeof(auto_pids) / sizeof(auto_pids[0]); ++i) {
            printf("\n-- checking %04X:%04X --\n",
                   (unsigned)HP5400_USB_VID, (unsigned)auto_pids[i]);
            if (usb_open_scanner(&dev, HP5400_USB_VID, auto_pids[i], debug) == 0) {
                ready = 1;
                break;
            }
        }
    }

    if (ready) {
        usb_close_scanner(&dev);
        printf("\ndoctor: scanner ready (WinUSB + libusb)\n");
        return 0;
    }

    printf("\ndoctor: scanner is NOT ready - see the hints above\n");
    printf("doctor: docs\\install.md and docs\\troubleshooting.md explain the fix\n");
    return 2;
}


int main(int argc, char **argv)
{
    options_t o;
    int actions = 0;

    memset(&o, 0, sizeof(o));
    o.vid = HP5400_USB_VID;
    o.pid = 0; /* 0 = try all supported PIDs in --doctor */
    o.dpi = 300;
    o.mode = IMAGE_MODE_COLOR;
    o.w_mm = 216.0;
    o.h_mm = 297.0;
    o.gamma = 0.0; /* use default per-channel curves */
    o.icc_intent = 1; /* relative colorimetric */

    log_set_level(LOG_LEVEL_INFO);
    cancel_init();

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--smoke") == 0) {
            o.smoke = 1;
        } else if (strcmp(argv[i], "--preview") == 0) {
            o.preview = 1;
        } else if (strcmp(argv[i], "--scan") == 0) {
            o.scan = 1;
        } else if (strcmp(argv[i], "--doctor") == 0) {
            o.doctor = 1;
        } else if (strcmp(argv[i], "--dry-run") == 0) {
            o.dry_run = 1;
        } else if (strcmp(argv[i], "--version") == 0 ||
                   strcmp(argv[i], "-V") == 0) {
            printf("hp5400scan %s\n", HP5400SCAN_VERSION);
            return 0;
        } else if (strcmp(argv[i], "--vid") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--vid requires a value (e.g. 0x03F0)\n");
                return 1;
            }
            o.vid = (uint16_t)strtoul(argv[i], NULL, 0);
        } else if (strcmp(argv[i], "--pid") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--pid requires a value (e.g. 0x1105)\n");
                return 1;
            }
            o.pid = (uint16_t)strtoul(argv[i], NULL, 0);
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
        } else if (strcmp(argv[i], "--area-unit") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--area-unit requires mm, cm, in or px\n");
                return 1;
            }
            if (strcmp(argv[i], "mm") == 0) {
                o.area_unit = 0;
            } else if (strcmp(argv[i], "cm") == 0) {
                o.area_unit = 1;
            } else if (strcmp(argv[i], "in") == 0) {
                o.area_unit = 2;
            } else if (strcmp(argv[i], "px") == 0) {
                o.area_unit = 3;
            } else {
                fprintf(stderr, "invalid --area-unit: %s\n", argv[i]);
                return 1;
            }
        } else if (strcmp(argv[i], "--color-offset") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--color-offset requires a value\n");
                return 1;
            }
            o.color_offset = atoi(argv[i]);
            if (o.color_offset < 0 || o.color_offset > 24) {
                fprintf(stderr,
                        "invalid --color-offset: %s (experimental range 0..24)\n",
                        argv[i]);
                return 1;
            }
        } else if (strcmp(argv[i], "--icc") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--icc requires a profile path\n");
                return 1;
            }
            o.icc = argv[i];
        } else if (strcmp(argv[i], "--icc-intent") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--icc-intent requires a value\n");
                return 1;
            }
            if (strcmp(argv[i], "perceptual") == 0) {
                o.icc_intent = 0;
            } else if (strcmp(argv[i], "relative") == 0) {
                o.icc_intent = 1;
            } else if (strcmp(argv[i], "saturation") == 0) {
                o.icc_intent = 2;
            } else if (strcmp(argv[i], "absolute") == 0) {
                o.icc_intent = 3;
            } else {
                fprintf(stderr, "invalid --icc-intent: %s\n", argv[i]);
                return 1;
            }
        } else if (strcmp(argv[i], "--no-srgb-tag") == 0) {
            o.no_srgb_tag = 1;
        } else if (strcmp(argv[i], "--export-icc") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--export-icc requires a file name\n");
                return 1;
            }
            o.export_icc = argv[i];
        } else if (strcmp(argv[i], "--output") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--output requires a file name\n");
                return 1;
            }
            o.output = argv[i];
        } else if (strcmp(argv[i], "--no-color") == 0) {
            o.no_color = 1;
        } else if (strcmp(argv[i], "--raw") == 0) {
            /* Deprecated alias: raw here means "no colour correction". */
            o.no_color = 1;
        } else if (strcmp(argv[i], "--brightness") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--brightness requires a value\n");
                return 1;
            }
            o.brightness = atoi(argv[i]);
            if (o.brightness < -100 || o.brightness > 100) {
                fprintf(stderr, "invalid --brightness: %s\n", argv[i]);
                return 1;
            }
        } else if (strcmp(argv[i], "--contrast") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "--contrast requires a value\n");
                return 1;
            }
            o.contrast = atoi(argv[i]);
            if (o.contrast < -100 || o.contrast > 100) {
                fprintf(stderr, "invalid --contrast: %s\n", argv[i]);
                return 1;
            }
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

    if (o.export_icc) {
        return color_export_default_icc(o.export_icc) == 0 ? 0 : 1;
    }

    actions = o.smoke + o.preview + o.scan + o.doctor;
    if (actions > 1) {
        fprintf(stderr, "choose exactly one of --smoke, --preview, --scan, --doctor\n");
        return 1;
    }
    if (actions == 0) {
        usage(argv[0]);
        return 0;
    }

    if (o.doctor) {
        return run_doctor(o.vid, o.pid, o.debug);
    }

    if (o.area_unit == 1) { /* cm -> mm */
        o.x_mm *= 10.0;
        o.y_mm *= 10.0;
        o.w_mm *= 10.0;
        o.h_mm *= 10.0;
    } else if (o.area_unit == 2) { /* inch -> mm */
        o.x_mm *= 25.4;
        o.y_mm *= 25.4;
        o.w_mm *= 25.4;
        o.h_mm *= 25.4;
    } else if (o.area_unit == 3) { /* output pixels at --dpi -> mm */
        double mm_per_px = 25.4 / (double)o.dpi;
        o.x_mm *= mm_per_px;
        o.y_mm *= mm_per_px;
        o.w_mm *= mm_per_px;
        o.h_mm *= mm_per_px;
    }

    if (o.w_mm <= 0.0 || o.h_mm <= 0.0 || o.x_mm < 0.0 || o.y_mm < 0.0) {
        fprintf(stderr, "invalid scan area\n");
        return 1;
    }

    if ((o.scan || o.dry_run) && !scan_dpi_supported(o.dpi)) {
        fprintf(stderr, "unsupported --dpi %d: use 75, 150, 300, 600, "
                        "1200 or 2400 (experimental)\n", o.dpi);
        fprintf(stderr, "for 200 dpi scan at 300 and downscale in an editor\n");
        return 1;
    }

    if (o.dry_run) {
        printf("dry-run: dpi=%d mode=%d area=%.3f,%.3f,%.3f,%.3f mm\n",
               o.dpi, (int)o.mode,
               o.x_mm, o.y_mm, o.w_mm, o.h_mm);
        return 0;
    }

    if (o.smoke) {
        return run_smoke(o.debug);
    }

    {
        scan_options_t so;
        scan_options_init(&so);
        so.dpi = o.dpi;
        so.mode = o.mode;
        so.x_mm = o.x_mm;
        so.y_mm = o.y_mm;
        so.w_mm = o.w_mm;
        so.h_mm = o.h_mm;
        so.gamma = o.gamma;
        so.invert = o.invert;
        so.swap_rb = o.swap_rb;
        so.no_color = o.no_color;
        so.sharpen = o.sharpen;
        so.brightness = o.brightness;
        so.contrast = o.contrast;
        so.color_offset = o.color_offset;
        so.icc = o.icc;
        so.icc_intent = o.icc_intent;
        so.no_srgb_tag = o.no_srgb_tag;

        if (o.preview) {
            so.output = o.output ? o.output : "preview.png";
            return scan_api_preview(&so);
        }

        so.output = o.output ? o.output : "scan.png";
        return scan_api_scan(&so);
    }
}
