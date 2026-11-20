/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#ifndef HP5400_PROFILE_H
#define HP5400_PROFILE_H

#include <stddef.h>

#define PROFILE_CODE_MAX 128
#define PROFILE_PATH_MAX 1024
#define PROFILE_MAX_REPEATS 8
#define PROFILE_MAX_PATCHES 256

typedef struct {
    char code[PROFILE_CODE_MAX];
    char file[PROFILE_PATH_MAX];
    int has_ref;
    int ref_space;          /* 0 = Lab, 1 = sRGB */
    double L;
    double a;
    double b;
    double r;
    double g;
    double bb;
    int has_area;
    double x_mm;
    double y_mm;
    double w_mm;
    double h_mm;
} ref_row_t;

typedef struct {
    ref_row_t *rows;
    int count;
    int illuminant;         /* 0 = D65, 1 = D50 */
    int observer;           /* 2 or 10 */
    char source[128];
    char date[64];
} ref_table_t;

typedef struct {
    int w;
    int h;
    unsigned char *rgb;
} image_t;

typedef struct {
    double mean[3];
    double std[3];
    double median[3];
    double mad[3];
    double p01[3];
    double p99[3];
    double clip0[3];
    double clip255[3];
    double grad[3];             /* mean(top half) - mean(bottom half) */
    int roi_w;
    int roi_h;
} patch_stats_t;

typedef struct {
    char code[PROFILE_CODE_MAX];
    int file_count;
    char files[PROFILE_MAX_REPEATS][PROFILE_PATH_MAX];
    int has_ref;
    int ref_space;
    double L;
    double a;
    double b;
    double r;
    double g;
    double bb;
    double mean[3];              /* robust mean per channel, 0..255 */
    double temporal_sigma[3];    /* std of mean across repeats */
    double temporal_pixel[3];    /* median per-pixel std across repeats */
    patch_stats_t stats;
    int name_warned;
} patch_t;

typedef struct {
    patch_t items[PROFILE_MAX_PATCHES];
    int count;
} patch_set_t;

typedef struct {
    double m[3][3];              /* linear RGB -> XYZ D50 */
    double gamma[3];
    double white_xy[2];
    double primaries[3][2];
} profile_model_t;

/* --- profile_csv.c --- */
int ref_load_csv(const char *path, ref_table_t *table, char *err, size_t errsz);
void ref_free(ref_table_t *table);
void code_normalize(const char *in, char *out, size_t outsz);

/*
 * Parse an HLC colour code from a file stem.
 * RAL Design:  RAL_250_60_40  -> H=250, L=60, C=40.
 * Caparol:     Ginster_140_L84_C52_H85 (labels may appear in any order).
 * Returns 0 and fills Lab (D65) on success, -1 if no HLC code is found.
 */
int hlc_parse_stem(const char *stem, char *code, size_t code_sz,
                   double *L, double *a, double *b);
ref_row_t *ref_find_row(ref_table_t *table, const char *code);

/* --- profile_image.c --- */
int image_load(const char *path, image_t *img, char *err, size_t errsz);
void image_free(image_t *img);
int image_write_ppm(const char *path, int w, int h, const unsigned char *rgb);
int patch_stats(const image_t *img, double trim, int despeckle,
                patch_stats_t *st, char *err, size_t errsz);

/* --- profile_fit.c --- */
int fit_model(patch_t *patches, int count, ref_table_t *refs,
              double forced_gamma, profile_model_t *model,
              double *mean_de, char *err, size_t errsz);
int write_icc(const profile_model_t *model, const char *path,
              const char *description, char *err, size_t errsz);
int check_profile(const char *icc_path, patch_t *patches, int count,
                  ref_table_t *refs, double *mean_de, double *p95_de,
                  double *max_de, int *worst_index, double *de_out,
                  char *err, size_t errsz);
int profile_selftest(char *err, size_t errsz);

/* Rough colour maths for the file-name lint: an approximate Lab obtained by
 * pretending the device RGB is sRGB. Absolute error is large (the scanner is
 * not sRGB), but it is systematic, so the lint compares patches against the
 * robust median instead of trusting the absolute value. */
double profile_name_de(const double rgb[3], const double lab_ref_d65[3]);
void profile_rough_lab(const double rgb[3], double lab[3]);

#endif /* HP5400_PROFILE_H */
