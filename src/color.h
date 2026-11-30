/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#ifndef HP5400_COLOR_H
#define HP5400_COLOR_H

/* 1 when the build has lcms2 (ICC input profiles and --export-icc). */
int color_available(void);

/*
 * Start an ICC input transform (scanner RGB -> sRGB). intent: 0 perceptual,
 * 1 relative colorimetric, 2 saturation, 3 absolute colorimetric.
 * An empty path disables the transform. Returns 0 on success, -1 on error.
 */
int color_begin(const char *icc_path, int intent);

/* Transform one packed RGB8 line in place; no-op when not active. */
void color_apply_line(unsigned char *rgb, int len);

void color_end(void);

/* Basename of the active profile, or "" when inactive. */
const char *color_active_profile(void);

/*
 * Add resolution metadata to a written PNG/JPEG (PPM is left untouched).
 * PNG gets pHYs, JPEG gets JFIF density. When tag_srgb is non-zero, sRGB
 * chunks/ICC are added as well.
 */
int color_tag_output(const char *path, int dpi, int tag_srgb);

/* Write the built-in tone curves as a matrix-shaper ICC profile. */
int color_export_default_icc(const char *path);

#endif /* HP5400_COLOR_H */
