/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 *
 * Shared scan job layer for CLI, GUI (future direct link) and tools.
 */
#include "scan_api.h"

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "cancel.h"
#include "color.h"
#include "hp5400.h"
#include "hp5400_debug.h"
#include "hp5400_internal.h"
#include "image_transform.h"
#include "log.h"

#define MM_TO_UNITS(mm) ((int)((mm) * 300.0 / 25.4 + 0.5))

void scan_options_init(scan_options_t *opts)
{
    memset(opts, 0, sizeof(*opts));
    opts->dpi = 300;
    opts->mode = IMAGE_MODE_COLOR;
    opts->w_mm = 216.0;
    opts->h_mm = 297.0;
    opts->gamma = 0.0; /* default curves */
    opts->sharpen = 0;
    opts->brightness = 0;
    opts->contrast = 0;
    opts->color_offset = 0;
    opts->icc = NULL;
    opts->icc_intent = 1; /* relative colorimetric */
    opts->no_srgb_tag = 0;
}

static int has_image_ext(const char *path)
{
    const char *dot = strrchr(path, '.');
    return dot && (_stricmp(dot, ".png") == 0 ||
                   _stricmp(dot, ".jpg") == 0 ||
                   _stricmp(dot, ".jpeg") == 0);
}

static void apply_transform(const scan_options_t *opts)
{
    if ((opts->icc && opts->icc[0]) || opts->no_color) {
        image_transform_set(1.0, 0, 0);
    } else {
        image_transform_set(opts->gamma, opts->invert, opts->swap_rb);
    }
}

int scan_dpi_supported(int dpi)
{
    return dpi == 75 || dpi == 150 || dpi == 300 ||
           dpi == 600 || dpi == 1200 || dpi == 2400;
}

static void tag_output(const scan_options_t *opts, int dpi)
{
    int has_icc = opts->icc && opts->icc[0];
    int tag_srgb = !opts->no_srgb_tag && (!opts->no_color || has_icc);

    /* Raw device RGB is not sRGB, but the output still has a real DPI.
     * color_tag_output() always writes resolution and only adds the sRGB
     * chunks when tag_srgb is set. */
    (void)color_tag_output(opts->output, dpi, tag_srgb);
}

int scan_api_preview(const scan_options_t *opts)
{
    THWParams scanner;
    int rc;

    if (!opts || !opts->output) {
        return 1;
    }

    LOG_WARN("preview will move the scanner carriage; keep the power switch reachable");
    apply_transform(opts);
    if (color_begin(opts->icc, opts->icc_intent) != 0) {
        return 4;
    }
    cancel_reset();
    hp5400_dbg_start();
    (void)InitHp5400_internal();

    if (HP5400Open(&scanner, NULL) < 0) {
        LOG_ERROR("HP5400Open failed");
        (void)FreeHp5400_internal();
        color_end();
        return 4;
    }

    rc = PreviewScan(scanner.iXferHandle);
    HP5400Close(&scanner);
    (void)FreeHp5400_internal();

    if (rc < 0) {
        LOG_ERROR("PreviewScan failed");
        color_end();
        return 4;
    }

    if (has_image_ext(opts->output)) {
        if (image_convert_ppm("output.ppm", opts->output, opts->mode,
                              opts->sharpen, opts->brightness,
                              opts->contrast) != 0) {
            color_end();
            return 4;
        }
    } else if (_stricmp(strrchr(opts->output, '.') ? strrchr(opts->output, '.') : "",
                        ".ppm") == 0) {
        if (_stricmp(opts->output, "output.ppm") != 0 &&
            !CopyFileA("output.ppm", opts->output, FALSE)) {
            LOG_ERROR("CopyFile(%s) failed: %lu", opts->output,
                      (unsigned long)GetLastError());
            color_end();
            return 4;
        }
    } else {
        LOG_ERROR("preview output must be .png, .jpg or .ppm");
        color_end();
        return 1;
    }

    tag_output(opts, 75); /* PreviewScan() always scans at 75 dpi. */
    color_end();
    LOG_INFO("preview written to %s", opts->output);
    return 0;
}

int scan_api_scan(const scan_options_t *opts)
{
    THWParams scanner;
    TScanParams params;
    const char *ppm_path;
    char temp_ppm[512];
    int to_image;
    int rc;

    if (!opts || !opts->output) {
        LOG_ERROR("scan requires an output file");
        return 1;
    }

    if (!scan_dpi_supported(opts->dpi)) {
        LOG_ERROR("unsupported dpi %d: use 75, 150, 300, 600, 1200 "
                  "or 2400 (experimental); scan at 300 and downscale "
                  "in an editor if you need 200",
                  opts->dpi);
        return 1;
    }

    to_image = has_image_ext(opts->output);
    if (opts->mode != IMAGE_MODE_COLOR && !to_image) {
        LOG_ERROR("gray/lineart modes require .png or .jpg output");
        return 1;
    }

    if (to_image) {
        snprintf(temp_ppm, sizeof(temp_ppm), "output.ppm");
        ppm_path = temp_ppm;
    } else {
        ppm_path = opts->output;
    }

    memset(&params, 0, sizeof(params));
    params.iDpi = opts->dpi;
    params.iLpi = opts->dpi;
    params.iLeft = MM_TO_UNITS(opts->x_mm);
    params.iTop = MM_TO_UNITS(opts->y_mm);
    params.iWidth = MM_TO_UNITS(opts->w_mm);
    params.iHeight = MM_TO_UNITS(opts->h_mm);
    params.iColourOffset = opts->color_offset;

    LOG_WARN("scan will move the scanner carriage; keep the power switch reachable");
    if (opts->dpi >= 2400) {
        LOG_WARN("2400 dpi is experimental; colour channels may be misaligned");
    }
    LOG_INFO("scan: dpi=%d mode=%d area=%.1f,%.1f %.1fx%.1f mm -> %s",
             opts->dpi, (int)opts->mode, opts->x_mm, opts->y_mm,
             opts->w_mm, opts->h_mm, opts->output);

    apply_transform(opts);
    if (color_begin(opts->icc, opts->icc_intent) != 0) {
        return 4;
    }
    cancel_reset();
    hp5400_dbg_start();
    (void)InitHp5400_internal();

    if (HP5400Open(&scanner, NULL) < 0) {
        LOG_ERROR("HP5400Open failed");
        (void)FreeHp5400_internal();
        color_end();
        return 4;
    }

    rc = hp5400_scan(scanner.iXferHandle, &params, &scanner, ppm_path);
    HP5400Close(&scanner);
    (void)FreeHp5400_internal();

    if (rc < 0) {
        LOG_ERROR("hp5400_scan failed");
        color_end();
        return 4;
    }

    if (to_image) {
        if (image_convert_ppm(ppm_path, opts->output, opts->mode,
                              opts->sharpen, opts->brightness,
                              opts->contrast) != 0) {
            color_end();
            return 4;
        }
    }

    tag_output(opts, opts->dpi);
    color_end();
    LOG_INFO("scan written to %s", opts->output);
    return 0;
}
