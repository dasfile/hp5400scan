/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#include "image.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "log.h"

static void unsharp_rgb(unsigned char *rgb, int width, int height, int amount)
{
    unsigned char *blur;
    int x, y, c;

    if (amount <= 0) {
        return;
    }
    if (amount > 200) {
        amount = 200;
    }

    blur = (unsigned char *)malloc((size_t)width * (size_t)height * 3u);
    if (!blur) {
        return;
    }

    for (y = 0; y < height; ++y) {
        for (x = 0; x < width; ++x) {
            int sx, sy, n = 0;
            int sum[3] = { 0, 0, 0 };
            for (sy = y - 1; sy <= y + 1; ++sy) {
                if (sy < 0 || sy >= height) {
                    continue;
                }
                for (sx = x - 1; sx <= x + 1; ++sx) {
                    if (sx < 0 || sx >= width) {
                        continue;
                    }
                    for (c = 0; c < 3; ++c) {
                        sum[c] += rgb[((size_t)sy * width + sx) * 3u + c];
                    }
                    ++n;
                }
            }
            for (c = 0; c < 3; ++c) {
                blur[((size_t)y * width + x) * 3u + c] =
                    (unsigned char)(sum[c] / n);
            }
        }
    }

    for (size_t i = 0; i < (size_t)width * (size_t)height * 3u; ++i) {
        int v = (int)rgb[i] + ((int)rgb[i] - (int)blur[i]) * amount / 100;
        if (v < 0) {
            v = 0;
        } else if (v > 255) {
            v = 255;
        }
        rgb[i] = (unsigned char)v;
    }
    free(blur);
}

int image_convert_ppm(const char *in_path, const char *out_path,
                      image_mode_t mode, int sharpen)
{
    FILE *f;
    char magic[3] = {0};
    int width, height, maxval;
    unsigned char *rgb;
    size_t bytes;

    f = fopen(in_path, "rb");
    if (!f) {
        LOG_ERROR("cannot open %s", in_path);
        return -1;
    }

    if (fscanf(f, "%2s", magic) != 1 || strcmp(magic, "P6") != 0) {
        LOG_ERROR("%s is not a P6 PPM", in_path);
        fclose(f);
        return -1;
    }
    if (fscanf(f, "%d %d %d", &width, &height, &maxval) != 3 ||
        width <= 0 || height <= 0 || maxval != 255) {
        LOG_ERROR("unsupported PPM header in %s", in_path);
        fclose(f);
        return -1;
    }
    /* Exactly one whitespace byte follows maxval in a P6 file. */
    (void)fgetc(f);

    bytes = (size_t)width * (size_t)height * 3u;
    rgb = malloc(bytes);
    if (!rgb) {
        LOG_ERROR("out of memory for %dx%d image", width, height);
        fclose(f);
        return -1;
    }
    if (fread(rgb, 1, bytes, f) != bytes) {
        LOG_ERROR("short read from %s", in_path);
        free(rgb);
        fclose(f);
        return -1;
    }
    fclose(f);

    if (sharpen > 0) {
        unsharp_rgb(rgb, width, height, sharpen);
    }

    if (mode == IMAGE_MODE_COLOR) {
        if (!stbi_write_png(out_path, width, height, 3, rgb, width * 3)) {
            LOG_ERROR("stbi_write_png failed: %s", out_path);
            free(rgb);
            return -1;
        }
    } else {
        unsigned char *gray = malloc((size_t)width * (size_t)height);
        if (!gray) {
            LOG_ERROR("out of memory for grayscale conversion");
            free(rgb);
            return -1;
        }
        for (int i = 0; i < width * height; ++i) {
            unsigned int r = rgb[3 * i + 0];
            unsigned int g = rgb[3 * i + 1];
            unsigned int b = rgb[3 * i + 2];
            unsigned int y = (299u * r + 587u * g + 114u * b) / 1000u;
            if (mode == IMAGE_MODE_LINEART) {
                y = (y < 128u) ? 0u : 255u;
            }
            gray[i] = (unsigned char)y;
        }
        if (!stbi_write_png(out_path, width, height, 1, gray, width)) {
            LOG_ERROR("stbi_write_png failed: %s", out_path);
            free(gray);
            free(rgb);
            return -1;
        }
        free(gray);
    }

    free(rgb);
    LOG_INFO("wrote %s (%dx%d, mode=%d)", out_path, width, height, (int)mode);
    return 0;
}
