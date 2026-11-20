/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#include "profile.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNM
#include "stb_image.h"

int image_load(const char *path, image_t *img, char *err, size_t errsz)
{
    int n = 0;

    memset(img, 0, sizeof(*img));
    img->rgb = stbi_load(path, &img->w, &img->h, &n, 3);
    if (!img->rgb || img->w <= 0 || img->h <= 0) {
        snprintf(err, errsz, "cannot read image: %s (%s)", path,
                 stbi_failure_reason() ? stbi_failure_reason() : "?");
        return -1;
    }
    return 0;
}

void image_free(image_t *img)
{
    stbi_image_free(img->rgb);
    img->rgb = NULL;
    img->w = 0;
    img->h = 0;
}

int image_write_ppm(const char *path, int w, int h, const unsigned char *rgb)
{
    FILE *f = fopen(path, "wb");

    if (!f) {
        return -1;
    }
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    if (fwrite(rgb, 1, (size_t)w * (size_t)h * 3u, f) !=
        (size_t)w * (size_t)h * 3u) {
        fclose(f);
        return -1;
    }
    fclose(f);
    return 0;
}

int patch_stats(const image_t *img, double trim, patch_stats_t *st,
                char *err, size_t errsz)
{
    int x0, x1, y0, y1;

    memset(st, 0, sizeof(*st));
    if (trim < 0.0) {
        trim = 0.0;
    }
    if (trim > 0.45) {
        trim = 0.45;
    }
    x0 = (int)lround(trim * img->w);
    y0 = (int)lround(trim * img->h);
    x1 = img->w - x0;
    y1 = img->h - y0;
    st->roi_w = x1 - x0;
    st->roi_h = y1 - y0;
    if (st->roi_w < 16 || st->roi_h < 16) {
        snprintf(err, errsz, "ROI too small (%dx%d); increase dpi or area",
                 st->roi_w, st->roi_h);
        return -1;
    }

    for (int c = 0; c < 3; ++c) {
        double sum = 0.0;
        double sum2 = 0.0;
        int hist[256] = { 0 };
        int hist_mad[256] = { 0 };
        long long n = 0;
        int median = 0;
        int mad = 0;
        double robust_sum = 0.0;
        long long robust_n = 0;
        double limit;

        for (int y = y0; y < y1; ++y) {
            const unsigned char *row = img->rgb +
                ((size_t)y * img->w + x0) * 3u;
            for (int x = x0; x < x1; ++x) {
                int v = row[(size_t)x * 3u + c];
                sum += v;
                sum2 += (double)v * v;
                ++hist[v];
                ++n;
            }
        }
        st->mean[c] = sum / (double)n;
        st->std[c] = (n > 1)
            ? sqrt((sum2 - sum * sum / (double)n) / (double)(n - 1))
            : 0.0;

        {
            long long acc = 0;
            long long target = n / 2;
            for (int v = 0; v < 256; ++v) {
                acc += hist[v];
                if (acc > target) {
                    median = v;
                    break;
                }
            }
        }
        {
            long long acc = 0;
            for (int y = y0; y < y1; ++y) {
                const unsigned char *row = img->rgb +
                    ((size_t)y * img->w + x0) * 3u;
                for (int x = x0; x < x1; ++x) {
                    int d = abs((int)row[(size_t)x * 3u + c] - median);
                    ++hist_mad[d];
                }
            }
            for (int d = 0; d < 256; ++d) {
                acc += hist_mad[d];
                if (acc > n / 2) {
                    mad = d;
                    break;
                }
            }
        }
        st->median[c] = median;
        st->mad[c] = mad;

        limit = 3.0 * 1.4826 * (double)mad;
        {
            double top_sum = 0.0, bot_sum = 0.0;
            long long top_n = 0, bot_n = 0;
            int ymid = (y0 + y1) / 2;

            for (int y = y0; y < y1; ++y) {
                const unsigned char *row = img->rgb +
                    ((size_t)y * img->w + x0) * 3u;
                for (int x = x0; x < x1; ++x) {
                    int v = row[(size_t)x * 3u + c];
                    if (fabs((double)(v - median)) <= limit) {
                        robust_sum += v;
                        ++robust_n;
                        if (y < ymid) {
                            top_sum += v;
                            ++top_n;
                        } else {
                            bot_sum += v;
                            ++bot_n;
                        }
                    }
                }
            }
            if (top_n > 0 && bot_n > 0) {
                st->grad[c] = top_sum / (double)top_n -
                              bot_sum / (double)bot_n;
            }
        }
        if (robust_n > 0) {
            st->mean[c] = robust_sum / (double)robust_n;
        }

        {
            long long acc = 0;
            long long n1 = (long long)((double)n * 0.01);
            long long n99 = (long long)((double)n * 0.99);
            int v01 = 0;
            int v99 = 255;

            for (int v = 0; v < 256; ++v) {
                acc += hist[v];
                if (acc >= n1) {
                    v01 = v;
                    break;
                }
            }
            acc = 0;
            for (int v = 0; v < 256; ++v) {
                acc += hist[v];
                if (acc >= n99) {
                    v99 = v;
                    break;
                }
            }
            st->p01[c] = v01;
            st->p99[c] = v99;
            st->clip0[c] = (double)hist[0] * 100.0 / (double)n;
            st->clip255[c] = (double)hist[255] * 100.0 / (double)n;
        }
    }

    return 0;
}
