/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#include "profile.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <lcms2.h>
#include <windows.h>

static const double kD65[3] = { 0.95047, 1.00000, 1.08883 };
static const double kD50[3] = { 0.96422, 1.00000, 0.82521 };

static const double kBradford[3][3] = {
    {  0.8951,  0.2664, -0.1614 },
    { -0.7502,  1.7135,  0.0367 },
    {  0.0389, -0.0685,  1.0296 }
};
static const double kBradfordInv[3][3] = {
    {  0.9869929, -0.1470543,  0.1599627 },
    {  0.4323053,  0.5183603,  0.0492912 },
    { -0.0085287,  0.0400428,  0.9684867 }
};

static void mat_vec(const double m[3][3], const double v[3], double out[3])
{
    for (int i = 0; i < 3; ++i) {
        out[i] = m[i][0] * v[0] + m[i][1] * v[1] + m[i][2] * v[2];
    }
}

static void mat_mul(const double a[3][3], const double b[3][3],
                    double out[3][3])
{
    double tmp[3][3];

    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            tmp[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] +
                        a[r][2] * b[2][c];
        }
    }
    memcpy(out, tmp, sizeof(tmp));
}

static int solve3(double a[3][3], double out[3][3])
{
    double aug[3][6];

    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            aug[i][j] = a[i][j];
            aug[i][j + 3] = (i == j) ? 1.0 : 0.0;
        }
    }
    for (int col = 0; col < 3; ++col) {
        int pivot = col;
        double maxv = fabs(aug[col][col]);

        for (int r = col + 1; r < 3; ++r) {
            if (fabs(aug[r][col]) > maxv) {
                maxv = fabs(aug[r][col]);
                pivot = r;
            }
        }
        if (maxv < 1e-12) {
            return -1;
        }
        if (pivot != col) {
            for (int j = 0; j < 6; ++j) {
                double t = aug[col][j];
                aug[col][j] = aug[pivot][j];
                aug[pivot][j] = t;
            }
        }
        {
            double d = aug[col][col];
            for (int j = 0; j < 6; ++j) {
                aug[col][j] /= d;
            }
        }
        for (int r = 0; r < 3; ++r) {
            if (r != col) {
                double f = aug[r][col];
                for (int j = 0; j < 6; ++j) {
                    aug[r][j] -= f * aug[col][j];
                }
            }
        }
    }
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            out[i][j] = aug[i][j + 3];
        }
    }
    return 0;
}

static void adapt_bradford(const double src[3], const double dst[3],
                           double xyz[3])
{
    double csrc[3];
    double cdst[3];
    double scale[3];
    double tmp[3];

    mat_vec(kBradford, src, csrc);
    mat_vec(kBradford, dst, cdst);
    for (int i = 0; i < 3; ++i) {
        scale[i] = (fabs(csrc[i]) > 1e-12) ? cdst[i] / csrc[i] : 1.0;
    }
    mat_vec(kBradford, xyz, tmp);
    for (int i = 0; i < 3; ++i) {
        tmp[i] *= scale[i];
    }
    mat_vec(kBradfordInv, tmp, xyz);
}

static double lab_f(double t)
{
    return (t > 216.0 / 24389.0)
        ? cbrt(t)
        : (841.0 / 108.0) * t + 4.0 / 29.0;
}

static double lab_finv(double t)
{
    return (t > 6.0 / 29.0) ? t * t * t
                            : (108.0 / 841.0) * (t - 4.0 / 29.0);
}

static void xyz_to_lab(const double white[3], const double xyz[3],
                       double lab[3])
{
    double fx = lab_f(xyz[0] / white[0]);
    double fy = lab_f(xyz[1] / white[1]);
    double fz = lab_f(xyz[2] / white[2]);

    lab[0] = 116.0 * fy - 16.0;
    lab[1] = 500.0 * (fx - fy);
    lab[2] = 200.0 * (fy - fz);
}

static void lab_to_xyz(const double white[3], const double lab[3],
                       double xyz[3])
{
    double fy = (lab[0] + 16.0) / 116.0;
    double fx = fy + lab[1] / 500.0;
    double fz = fy - lab[2] / 200.0;

    xyz[0] = white[0] * lab_finv(fx);
    xyz[1] = white[1] * lab_finv(fy);
    xyz[2] = white[2] * lab_finv(fz);
}

static double srgb_decode(double v)
{
    return (v <= 0.04045) ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4);
}

static void srgb_to_xyz_d65(const double rgb[3], double xyz[3])
{
    static const double m[3][3] = {
        { 0.4124564, 0.3575761, 0.1804375 },
        { 0.2126729, 0.7151522, 0.0721750 },
        { 0.0193339, 0.1191920, 0.9503041 }
    };
    double lin[3];

    for (int i = 0; i < 3; ++i) {
        lin[i] = srgb_decode(rgb[i] / 255.0);
    }
    mat_vec(m, lin, xyz);
}

static int ref_to_lab_d50(const patch_t *p, int illuminant, double lab[3])
{
    double xyz[3];

    if (p->ref_space == 1) {
        double rgb[3] = { p->r, p->g, p->bb };
        srgb_to_xyz_d65(rgb, xyz);
        adapt_bradford(kD65, kD50, xyz);
        xyz_to_lab(kD50, xyz, lab);
        return 0;
    }

    {
        double white[3];
        double lab_in[3] = { p->L, p->a, p->b };
        memcpy(white, illuminant ? kD50 : kD65, sizeof(white));
        lab_to_xyz(white, lab_in, xyz);
        if (!illuminant) {
            adapt_bradford(kD65, kD50, xyz);
        }
        xyz_to_lab(kD50, xyz, lab);
    }
    return 0;
}

static double de00(const double lab1[3], const double lab2[3])
{
    cmsCIELab a = { lab1[0], lab1[1], lab1[2] };
    cmsCIELab b = { lab2[0], lab2[1], lab2[2] };

    return (double)cmsCIE2000DeltaE(&a, &b, 1.0, 1.0, 1.0);
}

void profile_rough_lab(const double rgb[3], double lab[3])
{
    double xyz[3];

    srgb_to_xyz_d65(rgb, xyz);
    adapt_bradford(kD65, kD50, xyz);
    xyz_to_lab(kD50, xyz, lab);
}

double profile_name_de(const double rgb[3], const double lab_ref_d65[3])
{
    double xyz[3];
    double lab_meas[3];
    double lab_ref_d50[3];
    double ref[3];

    profile_rough_lab(rgb, lab_meas);

    ref[0] = lab_ref_d65[0];
    ref[1] = lab_ref_d65[1];
    ref[2] = lab_ref_d65[2];
    lab_to_xyz(kD65, ref, xyz);
    adapt_bradford(kD65, kD50, xyz);
    xyz_to_lab(kD50, xyz, lab_ref_d50);

    return de00(lab_ref_d50, lab_meas);
}


static int fit_matrix(const patch_t *patches, int count, int illuminant,
                      const double gamma[3], double ref_lab[][3],
                      double m[3][3], double *mean_de)
{
    double ata[3][3] = { { 0 } };
    double atb[3][3] = { { 0 } };
    double inv[3][3];
    double mat[3][3];
    double err = 0.0;

    for (int i = 0; i < count; ++i) {
        double lin[3];
        double xyz[3];

        for (int c = 0; c < 3; ++c) {
            double v = patches[i].mean[c] / 255.0;
            if (v < 0.0) v = 0.0;
            if (v > 1.0) v = 1.0;
            lin[c] = pow(v, gamma[c]);
        }
        ref_to_lab_d50(&patches[i], illuminant, ref_lab[i]);
        lab_to_xyz(kD50, ref_lab[i], xyz);
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c) {
                ata[r][c] += lin[r] * lin[c];
                atb[r][c] += lin[r] * xyz[c];
            }
        }
    }
    if (solve3(ata, inv) != 0) {
        return -1;
    }
    mat_mul(inv, atb, mat);
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            m[r][c] = mat[c][r];
        }
    }

    for (int i = 0; i < count; ++i) {
        double lin[3];
        double xyz[3];
        double lab[3];

        for (int c = 0; c < 3; ++c) {
            double v = patches[i].mean[c] / 255.0;
            if (v < 0.0) v = 0.0;
            if (v > 1.0) v = 1.0;
            lin[c] = pow(v, gamma[c]);
        }
        mat_vec(m, lin, xyz);
        xyz_to_lab(kD50, xyz, lab);
        err += de00(lab, ref_lab[i]);
    }
    *mean_de = err / (double)count;
    return 0;
}

static void normalize_model(profile_model_t *model)
{
    double white[3] = { 0.0, 0.0, 0.0 };
    double sum;

    for (int c = 0; c < 3; ++c) {
        for (int r = 0; r < 3; ++r) {
            white[r] += model->m[r][c];
        }
    }
    if (white[1] > 1e-9) {
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c) {
                model->m[r][c] /= white[1];
            }
        }
        for (int r = 0; r < 3; ++r) {
            white[r] /= white[1];
        }
    }
    sum = white[0] + white[1] + white[2];
    if (sum > 1e-9) {
        model->white_xy[0] = white[0] / sum;
        model->white_xy[1] = white[1] / sum;
    }
    for (int c = 0; c < 3; ++c) {
        double x = model->m[0][c];
        double y = model->m[1][c];
        double z = model->m[2][c];
        double s = x + y + z;
        if (s > 1e-9) {
            model->primaries[c][0] = x / s;
            model->primaries[c][1] = y / s;
        }
    }
}

int fit_model(patch_t *patches, int count, ref_table_t *refs,
              double forced_gamma, profile_model_t *model,
              double *mean_de, char *err, size_t errsz)
{
    double ref_lab[PROFILE_MAX_PATCHES][3];
    double gamma[3] = { 1.0, 1.0, 1.0 };
    double best = 1e9;
    double m[3][3] = { { 0 } };

    memset(model, 0, sizeof(*model));
    if (count < 6) {
        snprintf(err, errsz, "need at least 6 patches, got %d", count);
        return -1;
    }

    if (forced_gamma > 0.0) {
        gamma[0] = gamma[1] = gamma[2] = forced_gamma;
        if (fit_matrix(patches, count, refs ? refs->illuminant : 0, gamma, ref_lab, m, &best) != 0) {
            snprintf(err, errsz, "matrix fit failed");
            return -1;
        }
    } else {
        for (int iter = 0; iter < 6; ++iter) {
            double iter_start = best;
            for (int c = 0; c < 3; ++c) {
                double best_g = gamma[c];
                double local_best = best;
                double local_m[3][3];

                for (double g = 0.50; g <= 2.501; g += 0.05) {
                    double trial[3] = { gamma[0], gamma[1], gamma[2] };
                    double tm[3][3];
                    double te = 0.0;

                    trial[c] = g;
                    if (fit_matrix(patches, count, refs ? refs->illuminant : 0, trial, ref_lab, tm,
                                   &te) == 0 && te < local_best) {
                        local_best = te;
                        best_g = g;
                        memcpy(local_m, tm, sizeof(local_m));
                    }
                }
                if (best_g != gamma[c]) {
                    gamma[c] = best_g;
                    best = local_best;
                    memcpy(m, local_m, sizeof(m));
                }
            }
            if (iter > 0 && iter_start - best < 0.0005) {
                break;
            }
        }
        if (fit_matrix(patches, count, refs ? refs->illuminant : 0, gamma, ref_lab, m, &best) != 0) {
            snprintf(err, errsz, "matrix fit failed");
            return -1;
        }
    }

    memcpy(model->m, m, sizeof(m));
    model->gamma[0] = gamma[0];
    model->gamma[1] = gamma[1];
    model->gamma[2] = gamma[2];
    normalize_model(model);
    *mean_de = best;
    return 0;
}

int write_icc(const profile_model_t *model, const char *path,
              const char *description, char *err, size_t errsz)
{
    cmsCIExyY white;
    cmsCIExyYTRIPLE prim;
    cmsToneCurve *curves[3];
    cmsHPROFILE profile;
    cmsMLU *mlu;
    int ok;

    white.x = model->white_xy[0];
    white.y = model->white_xy[1];
    white.Y = 1.0;
    if (white.x <= 0.0 || white.y <= 0.0) {
        snprintf(err, errsz, "invalid fitted white point");
        return -1;
    }

    prim.Red.x = model->primaries[0][0];
    prim.Red.y = model->primaries[0][1];
    prim.Red.Y = 1.0;
    prim.Green.x = model->primaries[1][0];
    prim.Green.y = model->primaries[1][1];
    prim.Green.Y = 1.0;
    prim.Blue.x = model->primaries[2][0];
    prim.Blue.y = model->primaries[2][1];
    prim.Blue.Y = 1.0;

    for (int c = 0; c < 3; ++c) {
        if (model->gamma[c] <= 0.0 || model->gamma[c] > 5.0) {
            snprintf(err, errsz, "invalid fitted gamma");
            return -1;
        }
        curves[c] = cmsBuildGamma(NULL, model->gamma[c]);
        if (!curves[c]) {
            snprintf(err, errsz, "cannot build gamma curve");
            while (c-- > 0) {
                cmsFreeToneCurve(curves[c]);
            }
            return -1;
        }
    }

    profile = cmsCreateRGBProfile(&white, &prim, curves);
    for (int c = 0; c < 3; ++c) {
        cmsFreeToneCurve(curves[c]);
    }
    if (!profile) {
        snprintf(err, errsz, "cmsCreateRGBProfile failed");
        return -1;
    }

    mlu = cmsMLUalloc(NULL, 1);
    if (mlu) {
        cmsMLUsetASCII(mlu, "en", "US",
                       description ? description : "hp5400scan profile");
        cmsWriteTag(profile, cmsSigProfileDescriptionTag, mlu);
        cmsMLUfree(mlu);
    }
    ok = cmsSaveProfileToFile(profile, path);
    cmsCloseProfile(profile);
    if (!ok) {
        snprintf(err, errsz, "cannot write ICC: %s", path);
        return -1;
    }
    return 0;
}



int check_profile(const char *icc_path, patch_t *patches, int count,
                  ref_table_t *refs, double *mean_de, double *p95_de,
                  double *max_de, int *worst_index, double *de_out,
                  char *err, size_t errsz)
{
    cmsHPROFILE in;
    cmsHPROFILE lab_profile;
    cmsHTRANSFORM tr;
    double des[PROFILE_MAX_PATCHES];
    double sum = 0.0;

    in = cmsOpenProfileFromFile(icc_path, "r");
    if (!in) {
        snprintf(err, errsz, "cannot open ICC: %s", icc_path);
        return -1;
    }
    lab_profile = cmsCreateLab4Profile(NULL);
    tr = cmsCreateTransform(in, TYPE_RGB_8, lab_profile, TYPE_Lab_DBL,
                            INTENT_RELATIVE_COLORIMETRIC, 0);
    if (!tr) {
        cmsCloseProfile(lab_profile);
        cmsCloseProfile(in);
        snprintf(err, errsz, "cannot create ICC transform");
        return -1;
    }

    *max_de = 0.0;
    *worst_index = 0;
    for (int i = 0; i < count; ++i) {
        unsigned char rgb[3];
        cmsCIELab lab;
        double ref_lab[3];
        double de;

        for (int c = 0; c < 3; ++c) {
            double v = patches[i].mean[c];
            if (v < 0.0) v = 0.0;
            if (v > 255.0) v = 255.0;
            rgb[c] = (unsigned char)(v + 0.5);
        }
        cmsDoTransform(tr, rgb, &lab, 1);
        ref_to_lab_d50(&patches[i], refs ? refs->illuminant : 0,
                       ref_lab);
        double lab_arr[3] = { lab.L, lab.a, lab.b };
        de = de00(lab_arr, ref_lab);
        des[i] = de;
        if (de_out) {
            de_out[i] = de;
        }
        sum += de;
        if (de > *max_de) {
            *max_de = de;
            *worst_index = i;
        }
    }

    for (int i = 0; i < count; ++i) {
        for (int j = i + 1; j < count; ++j) {
            if (des[j] < des[i]) {
                double t = des[i];
                des[i] = des[j];
                des[j] = t;
            }
        }
    }
    *mean_de = sum / (double)count;
    *p95_de = des[(int)(0.95 * (count - 1))];

    cmsDeleteTransform(tr);
    cmsCloseProfile(lab_profile);
    cmsCloseProfile(in);
    return 0;
}

int profile_selftest(char *err, size_t errsz)
{
    patch_t patches[12];
    ref_table_t refs;
    profile_model_t model;
    char temp_path[MAX_PATH];
    char temp_file[MAX_PATH];
    double mean_de = 0.0;
    double check_mean = 0.0;
    double check_p95 = 0.0;
    double check_max = 0.0;
    int worst = 0;
    static const double m[3][3] = {
        { 0.4124564, 0.3575761, 0.1804375 },
        { 0.2126729, 0.7151522, 0.0721750 },
        { 0.0193339, 0.1191920, 0.9503041 }
    };
    const double gamma = 1.8;

    memset(patches, 0, sizeof(patches));
    memset(&refs, 0, sizeof(refs));
    refs.illuminant = 1;
    refs.observer = 2;

    for (int i = 0; i < 12; ++i) {
        double lin[3];
        double xyz[3];
        double lab[3];

        lin[0] = fmin(1.0, fmax(0.0, 0.05 + 0.07 * i));
        lin[1] = fmin(1.0, fmax(0.0, 0.90 - 0.06 * i));
        lin[2] = fmin(1.0, fmax(0.0, 0.20 + 0.05 * ((i * 5) % 11)));

        mat_vec(m, lin, xyz);
        adapt_bradford(kD65, kD50, xyz);
        xyz_to_lab(kD50, xyz, lab);
        patches[i].L = lab[0];
        patches[i].a = lab[1];
        patches[i].b = lab[2];
        patches[i].has_ref = 1;
        patches[i].ref_space = 0;
        snprintf(patches[i].code, sizeof(patches[i].code), "T%02d", i);
        for (int c = 0; c < 3; ++c) {
            patches[i].mean[c] = pow(lin[c], 1.0 / gamma) * 255.0;
        }
        patches[i].stats.roi_w = 64;
        patches[i].stats.roi_h = 64;
    }

    if (fit_model(patches, 12, &refs, gamma, &model, &mean_de,
                  err, errsz) != 0) {
        return -1;
    }
    if (mean_de > 0.5) {
        snprintf(err, errsz, "selftest fit error too high: %.3f", mean_de);
        return -1;
    }

    if (!GetTempPathA(sizeof(temp_path), temp_path) ||
        !GetTempFileNameA(temp_path, "hpp", 0, temp_file)) {
        snprintf(err, errsz, "cannot create temp file");
        return -1;
    }
    {
        char icc_path[MAX_PATH + 8];
        snprintf(icc_path, sizeof(icc_path), "%s.icc", temp_file);
        if (write_icc(&model, icc_path, "hp5400scan selftest", err,
                      errsz) != 0) {
            DeleteFileA(temp_file);
            return -1;
        }
        if (check_profile(icc_path, patches, 12, &refs, &check_mean,
                          &check_p95, &check_max, &worst, NULL, err,
                          errsz) != 0) {
            DeleteFileA(icc_path);
            DeleteFileA(temp_file);
            return -1;
        }
        DeleteFileA(icc_path);
    }
    DeleteFileA(temp_file);

    if (check_mean > 1.0 || check_p95 > 2.0) {
        snprintf(err, errsz,
                 "selftest ICC check too high: mean %.3f p95 %.3f",
                 check_mean, check_p95);
        return -1;
    }

    {
        char code[64];
        double l, a, b;

        if (hlc_parse_stem("RAL_250_60_40", code, sizeof(code), &l, &a,
                           &b) != 0 ||
            fabs(l - 60.0) > 0.01 || fabs(a + 13.68) > 0.05 ||
            fabs(b + 37.59) > 0.05) {
            snprintf(err, errsz, "selftest RAL Design HLC failed");
            return -1;
        }
        if (hlc_parse_stem("Ginster_140_L84_C52_H85", code, sizeof(code),
                           &l, &a, &b) != 0 ||
            fabs(l - 84.0) > 0.01 || fabs(a - 4.53) > 0.05 ||
            fabs(b - 51.80) > 0.05) {
            snprintf(err, errsz, "selftest Caparol HLC failed");
            return -1;
        }
    }
    return 0;
}
