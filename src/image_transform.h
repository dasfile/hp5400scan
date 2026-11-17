/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#ifndef HP5400_IMAGE_TRANSFORM_H
#define HP5400_IMAGE_TRANSFORM_H

void image_transform_reset(void);
void image_transform_set(double gamma, int invert, int swap_rb);
void image_transform_apply(unsigned char *data, int len);

/* Fill out[c][0..255] with the built-in per-channel curves (no invert/swap). */
void image_transform_default_lut(unsigned char out[3][256]);

#endif /* HP5400_IMAGE_TRANSFORM_H */
