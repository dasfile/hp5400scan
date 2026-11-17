/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 *
 * Default tone curves were fitted against the Win2000/HP driver golden scan
 * (golden/papyrus_vm_150.dpi.png). They compensate for the scanner's dark
 * raw output and per-channel sensitivity. --raw disables this correction.
 */
#include "image_transform.h"

#include <math.h>

typedef struct {
    double gamma;
    double scale;
    double offset;
} channel_curve_t;

static const channel_curve_t g_default_curves[3] = {
    { 0.260, 375.54, -93.96 },  /* R: slightly brighter highlights */
    { 0.290, 343.22, -73.39 },  /* G */
    { 0.375, 323.00, -48.66 }   /* B: less blue in midtones */
};

static double g_gamma;  /* 0 = default curves, 1 = identity, other = custom */
static int g_invert;
static int g_swap_rb;
static unsigned char g_lut[3][256];
static int g_lut_ready;

static unsigned char clamp_byte(double v)
{
    if (v <= 0.0) {
        return 0;
    }
    if (v >= 255.0) {
        return 255;
    }
    return (unsigned char)(v + 0.5);
}

static void build_lut(void)
{
    for (int c = 0; c < 3; ++c) {
        for (int i = 0; i < 256; ++i) {
            double v = g_invert ? (255.0 - i) : (double)i;
            double out;

            if (g_gamma == 0.0) {
                out = g_default_curves[c].scale *
                          pow(v / 255.0, g_default_curves[c].gamma) +
                      g_default_curves[c].offset;
            } else {
                out = 255.0 * pow(v / 255.0, g_gamma);
            }
            g_lut[c][i] = clamp_byte(out);
        }
    }
    g_lut_ready = 1;
}

void image_transform_reset(void)
{
    g_gamma = 0.0;
    g_invert = 0;
    g_swap_rb = 0;
    g_lut_ready = 0;
}

void image_transform_set(double gamma, int invert, int swap_rb)
{
    g_gamma = (gamma > 0.0) ? gamma : 0.0;
    g_invert = invert ? 1 : 0;
    g_swap_rb = swap_rb ? 1 : 0;
    g_lut_ready = 0;
}

void image_transform_apply(unsigned char *data, int len)
{
    if (!g_lut_ready) {
        build_lut();
    }

    if (g_swap_rb) {
        for (int i = 0; i + 2 < len; i += 3) {
            unsigned char r = data[i + 0];
            data[i + 0] = data[i + 2];
            data[i + 2] = r;
        }
    }

    for (int i = 0; i < len; ++i) {
        data[i] = g_lut[i % 3][data[i]];
    }
}

void image_transform_default_lut(unsigned char out[3][256])
{
    for (int c = 0; c < 3; ++c) {
        for (int i = 0; i < 256; ++i) {
            double out_v = g_default_curves[c].scale *
                               pow((double)i / 255.0,
                                   g_default_curves[c].gamma) +
                           g_default_curves[c].offset;
            out[c][i] = clamp_byte(out_v);
        }
    }
}
