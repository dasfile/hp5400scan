/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#ifndef HP5400_IMAGE_H
#define HP5400_IMAGE_H

typedef enum {
    IMAGE_MODE_COLOR = 0,
    IMAGE_MODE_GRAY = 1,
    IMAGE_MODE_LINEART = 2
} image_mode_t;

int image_convert_ppm(const char *in_path, const char *out_path,
                      image_mode_t mode, int sharpen,
                      int brightness, int contrast);

#endif /* HP5400_IMAGE_H */
