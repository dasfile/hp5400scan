/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#ifndef HP5400_SCAN_API_H
#define HP5400_SCAN_API_H

#include "image.h"

typedef struct {
    int dpi;
    image_mode_t mode;
    double x_mm;
    double y_mm;
    double w_mm;
    double h_mm;
    const char *output;

    double gamma;
    int invert;
    int swap_rb;
    int no_color;
    int sharpen;
    int brightness;
    int contrast;
    int color_offset;
    const char *icc;
    int icc_intent;
    int no_srgb_tag;
} scan_options_t;

void scan_options_init(scan_options_t *opts);

/* True for the scanner's native resolution grid. */
int scan_dpi_supported(int dpi);

int scan_api_preview(const scan_options_t *opts);
int scan_api_scan(const scan_options_t *opts);

#endif /* HP5400_SCAN_API_H */
