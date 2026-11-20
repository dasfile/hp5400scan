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

/* Dust/speckle removal: a pixel that differs from the local median by more
 * than 15 codes is replaced by that median. Flat areas and textures are left
 * alone (the threshold is well above scanner noise), only isolated dust and
 * hair specks are removed. Works on a copy of the ROI, the input image is
 * never modified. */
static unsigned char *despeckle_roi(const image_t *img, int x0, int y0,
                                    int rw, int rh, int radius)
{
    unsigned char *out = (unsigned char *)malloc((size_t)rw * (size_t)rh * 3u);
    int vals[81];
    int k = 2 * radius + 1;

    if (!out) {
        return NULL;
    }
    if (k * k > (int)(sizeof(vals) / sizeof(vals[0]))) {
        free(out);
        return NULL;
    }
    for (int yy = y0; yy < y0 + rh; ++yy) {
        for (int xx = x0; xx < x0 + rw; ++xx) {
            const unsigned char *src = img->rgb +
                ((size_t)yy * img->w + (size_t)xx) * 3u;
            unsigned char *dst = out +
                ((size_t)(yy - y0) * (size_t)rw + (size_t)(xx - x0)) * 3u;

            for (int c = 0; c < 3; ++c) {
                int n = 0;
                int med;

                for (int dy = -radius; dy <= radius; ++dy) {
                    int sy = yy + dy;
                    if (sy < y0 || sy >= y0 + rh) {
                        continue;
                    }
                    for (int dx = -radius; dx <= radius; ++dx) {
                        int sx = xx + dx;
                        const unsigned char *p;

                        if (sx < x0 || sx >= x0 + rw) {
                            continue;
                        }
                        p = img->rgb + ((size_t)sy * img->w + (size_t)sx) * 3u;
                        vals[n++] = p[c];
                    }
                }
                /* insertion sort: n <= 49 */
                for (int i = 1; i < n; ++i) {
                    int v = vals[i];
                    int j = i - 1;

                    while (j >= 0 && vals[j] > v) {
                        vals[j + 1] = vals[j];
                        --j;
                    }
                    vals[j + 1] = v;
                }
                med = vals[n / 2];
                dst[c] = (abs((int)src[c] - med) > 15)
                             ? (unsigned char)med
                             : src[c];
            }
        }
    }
    return out;
}

int patch_stats(const image_t *img, double trim, int despeckle,
                patch_stats_t *st, char *err, size_t errsz)
{
    int x0, x1, y0, y1;
    int rw, rh;
    unsigned char *work = NULL;
    const unsigned char *base;
    size_t stride;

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
    rw = st->roi_w;
    rh = st->roi_h;
    if (despeckle > 0) {
        work = despeckle_roi(img, x0, y0, rw, rh, despeckle);
        if (!work) {
            snprintf(err, errsz, "out of memory (despeckle)");
            return -1;
        }
        base = work;
        stride = (size_t)rw * 3u;
    } else {
        base = img->rgb + ((size_t)y0 * img->w + (size_t)x0) * 3u;
        stride = (size_t)img->w * 3u;
    }

#define PIX(x, y, ch) \
    base[(size_t)((y) - y0) * stride + (size_t)((x) - x0) * 3u + (size_t)(ch)]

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
            for (int x = x0; x < x1; ++x) {
                int v = PIX(x, y, c);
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
                for (int x = x0; x < x1; ++x) {
                    int d = abs((int)PIX(x, y, c) - median);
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
                for (int x = x0; x < x1; ++x) {
                    int v = PIX(x, y, c);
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

#undef PIX
    free(work);
    return 0;
}
