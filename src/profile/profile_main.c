/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#include "profile.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

typedef struct {
    char code[PROFILE_CODE_MAX];
    char file[PROFILE_PATH_MAX];
    unsigned char r, g, b;
    int has_rgb;
    int has_lab;
    double L, a, b_val;
} file_ref_t;

static void usage(void)
{
    printf("Usage:\n");
    printf("  hp5400profile build   [INPUT...] [--ref FILE.csv] [--out FILE.icc]\n");
    printf("                        [--report FILE.md] [--holdout CODE,...]\n");
    printf("                        [--trim 0.20] [--gamma G]\n");
    printf("  hp5400profile check   [INPUT...] [--profile FILE.icc]\n");
    printf("                        [--ref FILE.csv] [--holdout CODE,...]\n");
    printf("                        [--report FILE.md] [--trim 0.20]\n");
    printf("  hp5400profile stats   [INPUT...] [--lint]\n");
    printf("                        [--trim 0.20] [--despeckle N]\n");
    printf("  hp5400profile template --codes RAL1003,RAL3020 --out FILE.csv\n");
    printf("  hp5400profile selftest | --version | --help\n");
    printf("\n");
    printf("INPUT: a directory ('.'), a mask ('*.png') or image files.\n");
    printf("  Wildcards are expanded by the tool, so '*.png' works in cmd.exe too.\n");
    printf("  '--patches DIR' is accepted as well.\n");
    printf("  Without a command the first INPUT implies 'build':\n");
    printf("      hp5400profile *.png --out profile.icc\n");
    printf("\n");
    printf("Defaults: --out   -> profile-YYYY-MM-DD.icc next to the images\n");
    printf("          --report-> none (summary goes to the console)\n");
    printf("          --profile-> the only .icc in the input directory\n");
    printf("\n");
    printf("--despeckle N  remove isolated dust inside the ROI (N = 1..3, off\n");
    printf("               by default); images on disk are not modified\n");
    printf("\n");
    printf("CSV: code;L;a;b  or  code;R;G;B, delimiter ';' or ',',\n");
    printf("     optional # illuminant=D65|D50, # observer=2|10, # source=...\n");
    printf("Files: RAL_250_60_40.png (RAL Design) or Ginster_140_L84_C52_H85.png\n");
    printf("       (Caparol); repeats are RAL_250_60_40_1.png, _2.png.\n");
    printf("Images: .png and .ppm.\n");
}

static void path_join(char *out, size_t outsz, const char *dir,
                      const char *name)
{
    size_t n = strlen(dir);
    size_t m = strlen(name);
    int sep = (n > 0 && (dir[n - 1] == '\\' || dir[n - 1] == '/')) ? 0 : 1;
    size_t pos = 0;

    if (n + m + (size_t)sep + 1 > outsz) {
        if (outsz) {
            out[0] = '\0';
        }
        return;
    }
    memcpy(out + pos, dir, n);
    pos += n;
    if (sep) {
        out[pos++] = '\\';
    }
    memcpy(out + pos, name, m);
    out[pos + m] = '\0';
}

static const char *base_name(const char *path)
{
    const char *slash = strrchr(path, '\\');
    const char *slash2 = strrchr(path, '/');
    if (slash2 > slash) {
        slash = slash2;
    }
    return slash ? slash + 1 : path;
}

static int has_image_ext(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (!dot) {
        return 0;
    }
    return _stricmp(dot, ".png") == 0 || _stricmp(dot, ".jpg") == 0 ||
           _stricmp(dot, ".jpeg") == 0 || _stricmp(dot, ".ppm") == 0;
}

static int cmp_str(const void *a, const void *b)
{
    return _stricmp((const char *)a, (const char *)b);
}

static int list_images(const char *dir, char files[][PROFILE_PATH_MAX],
                       int max, char *err, size_t errsz)
{
    WIN32_FIND_DATAA fd;
    HANDLE h;
    char pattern[PROFILE_PATH_MAX];
    int count = 0;

    path_join(pattern, sizeof(pattern), dir, "*");
    h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) {
        snprintf(err, errsz, "cannot list directory: %s", dir);
        return -1;
    }
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            continue;
        }
        if (!has_image_ext(fd.cFileName) || count >= max) {
            continue;
        }
        path_join(files[count], PROFILE_PATH_MAX, dir, fd.cFileName);
        ++count;
    } while (FindNextFileA(h, &fd));
    FindClose(h);

    qsort(files, (size_t)count, sizeof(files[0]), cmp_str);
    if (!count) {
        snprintf(err, errsz, "no images found in %s", dir);
        return -1;
    }
    return count;
}

static void stem_of(const char *file, char *stem, size_t stem_sz)
{
    const char *name = base_name(file);
    const char *dot = strrchr(name, '.');
    size_t n = dot ? (size_t)(dot - name) : strlen(name);
    if (n >= stem_sz) {
        n = stem_sz - 1;
    }
    memcpy(stem, name, n);
    stem[n] = '\0';
}

static int parse_rgb_suffix(const char *stem, char *code, size_t code_sz,
                            unsigned char *r, unsigned char *g,
                            unsigned char *b)
{
    char tmp[PROFILE_CODE_MAX];
    char *last;
    char *mid;
    char *first;
    int vals[3];

    snprintf(tmp, sizeof(tmp), "%s", stem);

    last = strrchr(tmp, '-');
    if (!last) {

        return -1;
    }
    *last = '\0';
    vals[2] = atoi(last + 1);
    mid = strrchr(tmp, '-');
    if (!mid) {

        return -1;
    }
    *mid = '\0';
    vals[1] = atoi(mid + 1);
    first = strrchr(tmp, '_');
    if (!first) {
        first = strrchr(tmp, '-');
    }
    if (!first) {

        return -1;
    }
    *first = '\0';
    vals[0] = atoi(first + 1);

    if (tmp[0] == '\0') {
        return -1;
    }
    for (int i = 0; i < 3; ++i) {
        if (vals[i] < 0 || vals[i] > 255) {
            return -1;
        }
    }
    snprintf(code, code_sz, "%s", tmp);
    *r = (unsigned char)vals[0];
    *g = (unsigned char)vals[1];
    *b = (unsigned char)vals[2];
    return 0;
}

static ref_row_t *match_csv(ref_table_t *refs, const char *stem,
                            const char *file, file_ref_t *out)
{
    char code[PROFILE_CODE_MAX];
    ref_row_t *row;

    if (!refs) {
        return NULL;
    }
    for (int i = 0; i < refs->count; ++i) {
        if (refs->rows[i].file[0] &&
            _stricmp(base_name(refs->rows[i].file), base_name(file)) == 0) {
            snprintf(out->code, sizeof(out->code), "%s",
                     refs->rows[i].code);
            return &refs->rows[i];
        }
    }

    row = ref_find_row(refs, stem);
    if (row) {
        snprintf(out->code, sizeof(out->code), "%s", row->code);
        return row;
    }

    snprintf(code, sizeof(code), "%s", stem);
    for (;;) {
        char *us = strrchr(code, '_');
        if (!us || !isdigit((unsigned char)us[1])) {
            break;
        }
        *us = '\0';
        row = ref_find_row(refs, code);
        if (row) {
            snprintf(out->code, sizeof(out->code), "%s", row->code);
            return row;
        }
    }
    return NULL;
}

static void strip_repeat_suffix(char *stem)
{
    char *sep = strrchr(stem, '_');
    char *sep2 = strrchr(stem, '-');

    if (sep2 > sep) {
        sep = sep2;
    }
    if (!sep || sep == stem) {
        return;
    }
    if (strlen(sep + 1) == 1 && isdigit((unsigned char)sep[1])) {
        int has_alpha = 0;
        for (char *p = stem; p < sep; ++p) {
            if (isalpha((unsigned char)*p)) {
                has_alpha = 1;
                break;
            }
        }
        if (has_alpha) {
            *sep = '\0';
        }
    }
}

static int file_has_repeat_suffix(const char *file)
{
    char stem[PROFILE_CODE_MAX];
    char *us;

    stem_of(file, stem, sizeof(stem));
    us = strrchr(stem, '_');
    if (!us || !us[1]) {
        return 0;
    }
    for (char *p = us + 1; *p; ++p) {
        if (!isdigit((unsigned char)*p)) {
            return 0;
        }
    }
    return 1;
}

static int resolve_file_ref(ref_table_t *refs, const char *file,
                            file_ref_t *out)
{
    char stem[PROFILE_CODE_MAX];
    ref_row_t *row;

    memset(out, 0, sizeof(*out));
    stem_of(file, stem, sizeof(stem));
    row = match_csv(refs, stem, file, out);
    if (row) {
        return 0;
    }
    if (refs) {
        return -1;
    }
    {
        char clean[PROFILE_CODE_MAX];
        snprintf(clean, sizeof(clean), "%s", stem);
        strip_repeat_suffix(clean);
        if (hlc_parse_stem(clean, out->code, sizeof(out->code),
                           &out->L, &out->a, &out->b_val) == 0) {
            out->has_lab = 1;
            return 0;
        }
        if (parse_rgb_suffix(clean, out->code, sizeof(out->code),
                             &out->r, &out->g, &out->b) == 0) {
            out->has_rgb = 1;
            return 0;
        }
    }

    return -1;
}

static int find_patch(patch_set_t *set, const char *code)
{
    char want[PROFILE_CODE_MAX];
    char have[PROFILE_CODE_MAX];

    code_normalize(code, want, sizeof(want));
    for (int i = 0; i < set->count; ++i) {
        code_normalize(set->items[i].code, have, sizeof(have));
        if (strcmp(want, have) == 0) {
            return i;
        }
    }
    return -1;
}

static void fill_ref(patch_t *patch, const file_ref_t *fref,
                     ref_row_t *row)
{
    patch->has_ref = 0;
    if (row) {
        patch->has_ref = 1;
        patch->ref_space = row->ref_space;
        patch->L = row->L;
        patch->a = row->a;
        patch->b = row->b;
        patch->r = row->r;
        patch->g = row->g;
        patch->bb = row->bb;
    } else if (fref->has_lab) {
        patch->has_ref = 1;
        patch->ref_space = 0;
        patch->L = fref->L;
        patch->a = fref->a;
        patch->b = fref->b_val;
    } else if (fref->has_rgb) {
        patch->has_ref = 1;
        patch->ref_space = 1;
        patch->r = fref->r;
        patch->g = fref->g;
        patch->bb = fref->b;
    }
}

static int build_set(char (*files)[PROFILE_PATH_MAX], int nfiles,
                     ref_table_t *refs, int require_refs, patch_set_t *set,
                     int *warnings, char *err, size_t errsz)
{
    int unmatched = 0;

    memset(set, 0, sizeof(*set));
    *warnings = 0;

    for (int i = 0; i < nfiles; ++i) {
        file_ref_t fref;
        ref_row_t *row;
        int idx;
        patch_t *p;

        if (resolve_file_ref(refs, files[i], &fref) != 0) {
            if (require_refs) {
                ++unmatched;
                continue;
            }
            memset(&fref, 0, sizeof(fref));
            stem_of(files[i], fref.code, sizeof(fref.code));
            strip_repeat_suffix(fref.code);
        }
        row = refs ? ref_find_row(refs, fref.code) : NULL;
        idx = find_patch(set, fref.code);
        if (idx < 0) {
            if (set->count >= PROFILE_MAX_PATCHES) {
                snprintf(err, errsz, "too many patches");
                return -1;
            }
            idx = set->count++;
            p = &set->items[idx];
            memset(p, 0, sizeof(*p));
            snprintf(p->code, sizeof(p->code), "%s", fref.code);
            fill_ref(p, &fref, row);
        }
        p = &set->items[idx];
        if (p->file_count >= PROFILE_MAX_REPEATS) {
            ++(*warnings);
            continue;
        }
        if (p->file_count > 0 && !file_has_repeat_suffix(files[i]) &&
            !p->name_warned) {
            printf("warning: %s: multiple files without _N repeat suffix "
                   "(e.g. %s); check HLC names\n",
                   p->code, base_name(files[i]));
            ++(*warnings);
            p->name_warned = 1;
        }
        memcpy(p->files[p->file_count], files[i], PROFILE_PATH_MAX);
        ++p->file_count;
    }

    if (unmatched) {
        snprintf(err, errsz,
                 "%d image(s) have no reference (CSV/name); first: %.400s",
                 unmatched, base_name(files[0]));
        return -1;
    }
    if (!set->count) {
        snprintf(err, errsz, "no patches found");
        return -1;
    }
    if (refs) {
        for (int i = 0; i < refs->count; ++i) {
            if (find_patch(set, refs->rows[i].code) < 0) {
                ++(*warnings);
                printf("warning: CSV row without image: %s\n",
                       refs->rows[i].code);
            }
        }
    }
    return 0;
}

static int append_unique(char (*files)[PROFILE_PATH_MAX], int *count, int max,
                         const char *path)
{
    for (int i = 0; i < *count; ++i) {
        if (_stricmp(files[i], path) == 0) {
            return 0;
        }
    }
    if (*count >= max) {
        return -1;
    }
    snprintf(files[*count], PROFILE_PATH_MAX, "%s", path);
    ++(*count);
    return 0;
}

static void pattern_dir(const char *pattern, char *dir, size_t dirsz)
{
    const char *s1 = strrchr(pattern, '\\');
    const char *s2 = strrchr(pattern, '/');
    const char *sep = (s2 > s1) ? s2 : s1;
    size_t n;

    if (!sep) {
        snprintf(dir, dirsz, ".");
        return;
    }
    n = (size_t)(sep - pattern);
    if (n == 0) {
        n = 1;              /* "D:\*.png" */
    }
    if (n >= dirsz) {
        n = dirsz - 1;
    }
    memcpy(dir, pattern, n);
    dir[n] = '\0';
}

/* Expand paths: a directory, a wildcard pattern ("*.png") or explicit files.
 * Wildcards are expanded here, so the same command works in cmd.exe and in
 * PowerShell (which does not expand masks for native programs). */
static int gather_files(const char **paths, int npaths,
                        char (*files)[PROFILE_PATH_MAX], int max,
                        char *err, size_t errsz)
{
    char (*tmp)[PROFILE_PATH_MAX] =
        (char (*)[PROFILE_PATH_MAX])calloc((size_t)max, PROFILE_PATH_MAX);
    int count = 0;

    if (!tmp) {
        snprintf(err, errsz, "out of memory");
        return -1;
    }

    for (int i = 0; i < npaths; ++i) {
        const char *p = paths[i];
        DWORD attr = GetFileAttributesA(p);
        int wildcard = (strchr(p, '*') != NULL || strchr(p, '?') != NULL);

        if (!wildcard && attr != INVALID_FILE_ATTRIBUTES &&
            (attr & FILE_ATTRIBUTE_DIRECTORY)) {
            int n = list_images(p, tmp, max, err, errsz);
            if (n < 0) {
                free(tmp);
                return -1;
            }
            for (int k = 0; k < n; ++k) {
                if (append_unique(files, &count, max, tmp[k]) != 0) {
                    snprintf(err, errsz, "too many files");
                    free(tmp);
                    return -1;
                }
            }
        } else if (wildcard) {
            WIN32_FIND_DATAA fd;
            HANDLE h = FindFirstFileA(p, &fd);
            char dir[PROFILE_PATH_MAX];
            char full[PROFILE_PATH_MAX];
            int matched = 0;

            if (h == INVALID_HANDLE_VALUE) {
                snprintf(err, errsz, "no files match: %s", p);
                free(tmp);
                return -1;
            }
            pattern_dir(p, dir, sizeof(dir));
            do {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                    continue;
                }
                if (!has_image_ext(fd.cFileName)) {
                    continue;
                }
                path_join(full, sizeof(full), dir, fd.cFileName);
                if (append_unique(files, &count, max, full) != 0) {
                    snprintf(err, errsz, "too many files");
                    FindClose(h);
                    free(tmp);
                    return -1;
                }
                ++matched;
            } while (FindNextFileA(h, &fd));
            FindClose(h);
            if (!matched) {
                snprintf(err, errsz, "no images match: %s", p);
                free(tmp);
                return -1;
            }
        } else if (has_image_ext(p)) {
            if (append_unique(files, &count, max, p) != 0) {
                snprintf(err, errsz, "too many files");
                free(tmp);
                return -1;
            }
        } else {
            snprintf(err, errsz, "not an image or directory: %s", p);
            free(tmp);
            return -1;
        }
    }

    free(tmp);
    if (!count) {
        snprintf(err, errsz, "no patches found");
        return -1;
    }
    qsort(files, (size_t)count, sizeof(files[0]), cmp_str);
    return count;
}

static int collect_patches_paths(const char **paths, int npaths,
                                 ref_table_t *refs, int require_refs,
                                 patch_set_t *set, int *warnings,
                                 char *err, size_t errsz)
{
    char (*files)[PROFILE_PATH_MAX] = (char (*)[PROFILE_PATH_MAX])calloc(
        (size_t)PROFILE_MAX_PATCHES * PROFILE_MAX_REPEATS, PROFILE_PATH_MAX);
    int max = PROFILE_MAX_PATCHES * PROFILE_MAX_REPEATS;
    int nfiles;
    int rc;

    if (!files) {
        snprintf(err, errsz, "out of memory");
        return -1;
    }
    nfiles = gather_files(paths, npaths, files, max, err, errsz);
    if (nfiles < 0) {
        free(files);
        return -1;
    }
    rc = build_set(files, nfiles, refs, require_refs, set, warnings, err,
                   errsz);
    free(files);
    return rc;
}

/* Default profile name for a run without --out: profile-YYYY-MM-DD.icc in the
 * directory of the first input (or the current directory). */
static void default_out_path(const char **paths, int npaths, char *buf,
                             size_t size)
{
    SYSTEMTIME st;
    char dir[PROFILE_PATH_MAX];
    char name[64];

    if (npaths > 0) {
        pattern_dir(paths[0], dir, sizeof(dir));
    } else {
        snprintf(dir, sizeof(dir), ".");
    }
    if (strcmp(dir, ".") == 0) {
        dir[0] = '\0';
    }
    GetLocalTime(&st);
    snprintf(name, sizeof(name), "profile-%04d-%02d-%02d.icc", st.wYear,
             st.wMonth, st.wDay);
    if (dir[0]) {
        path_join(buf, size, dir, name);
    } else {
        snprintf(buf, size, "%s", name);
    }
}

static int measure_patches(patch_set_t *set, double trim, int despeckle,
                           int *warnings,
                           char *err, size_t errsz)
{
    for (int i = 0; i < set->count; ++i) {
        patch_t *p = &set->items[i];
        image_t first;
        patch_stats_t st;
        double means[PROFILE_MAX_REPEATS][3];
        double diff_hist[3][256];
        double sum[3] = { 0.0, 0.0, 0.0 };
        int pairs = 0;
        int used = 1;

        memset(diff_hist, 0, sizeof(diff_hist));
        if (image_load(p->files[0], &first, err, errsz) != 0) {
            return -1;
        }
        if (patch_stats(&first, trim, despeckle, &st, err, errsz) != 0) {
            image_free(&first);
            return -1;
        }
        if (st.roi_w < 32 || st.roi_h < 32) {
            printf("warning: %s ROI is only %dx%d px\n", p->code,
                   st.roi_w, st.roi_h);
            ++(*warnings);
        }
        p->stats = st;
        for (int c = 0; c < 3; ++c) {
            means[0][c] = st.mean[c];
            sum[c] += st.mean[c];
        }

        for (int f = 1; f < p->file_count; ++f) {
            image_t img;
            patch_stats_t st2;

            if (image_load(p->files[f], &img, err, errsz) != 0) {
                image_free(&first);
                return -1;
            }
            if (img.w != first.w || img.h != first.h) {
                printf("warning: %s repeat %d has different size; skipped\n",
                       p->code, f);
                image_free(&img);
                ++(*warnings);
                continue;
            }
            if (patch_stats(&img, trim, despeckle, &st2, err, errsz) != 0) {
                image_free(&img);
                image_free(&first);
                return -1;
            }
            for (int c = 0; c < 3; ++c) {
                means[used][c] = st2.mean[c];
                sum[c] += st2.mean[c];
            }
            ++used;

            {
                int x0 = (int)lround(trim * first.w);
                int y0 = (int)lround(trim * first.h);
                int x1 = first.w - x0;
                int y1 = first.h - y0;
                for (int y = y0; y < y1; ++y) {
                    const unsigned char *a = first.rgb +
                        ((size_t)y * first.w + x0) * 3u;
                    const unsigned char *b = img.rgb +
                        ((size_t)y * img.w + x0) * 3u;
                    for (int x = x0; x < x1; ++x) {
                        for (int c = 0; c < 3; ++c) {
                            int d = abs((int)a[(size_t)x * 3u + c] -
                                        (int)b[(size_t)x * 3u + c]);
                            ++diff_hist[c][d];
                        }
                    }
                }
            }
            ++pairs;
            image_free(&img);
        }

        for (int c = 0; c < 3; ++c) {
            p->mean[c] = sum[c] / (double)used;
        }
        for (int c = 0; c < 3; ++c) {
            double v = 0.0;
            for (int f = 0; f < used; ++f) {
                double d = means[f][c] - p->mean[c];
                v += d * d;
            }
            p->temporal_sigma[c] = (used > 1)
                ? sqrt(v / (double)(used - 1)) : 0.0;
        }
        if (pairs > 0) {
            int x0 = (int)lround(trim * first.w);
            int y0 = (int)lround(trim * first.h);
            int x1 = first.w - x0;
            int y1 = first.h - y0;
            double npx = (double)(x1 - x0) * (y1 - y0) * pairs;
            for (int c = 0; c < 3; ++c) {
                double acc = 0.0;
                double median = 0.0;
                for (int d = 0; d < 256; ++d) {
                    acc += diff_hist[c][d];
                    if (acc > npx / 2.0) {
                        median = d;
                        break;
                    }
                }
                p->temporal_pixel[c] = median / sqrt(2.0);
            }
        }
        image_free(&first);

        if (st.clip0[0] > 0.5 || st.clip0[1] > 0.5 || st.clip0[2] > 0.5 ||
            st.clip255[0] > 0.5 || st.clip255[1] > 0.5 ||
            st.clip255[2] > 0.5) {
            printf("warning: %s has clipping (0: %.2f/%.2f/%.2f%%, "
                   "255: %.2f/%.2f/%.2f%%)\n", p->code,
                   st.clip0[0], st.clip0[1], st.clip0[2],
                   st.clip255[0], st.clip255[1], st.clip255[2]);
            ++(*warnings);
        }
        if (st.std[0] > 2.0 || st.std[1] > 2.0 || st.std[2] > 2.0) {
            printf("warning: %s spatial sigma is high (%.1f/%.1f/%.1f)\n",
                   p->code, st.std[0], st.std[1], st.std[2]);
            ++(*warnings);
        }
    }
    return 0;
}

static void print_patch_table(const patch_set_t *set, const double *de)
{
    printf("%-14s %7s %7s %7s  %5s  %5s  %5s  %6s\n",
           "patch", "R", "G", "B", "sigR", "sigG", "sigB", "dE00");
    for (int i = 0; i < set->count; ++i) {
        const patch_t *p = &set->items[i];
        printf("%-14s %7.1f %7.1f %7.1f  %5.1f  %5.1f  %5.1f  %6.2f\n",
               p->code, p->mean[0], p->mean[1], p->mean[2],
               p->stats.std[0], p->stats.std[1], p->stats.std[2],
               de ? de[i] : 0.0);
    }
}

static int write_report(const char *path, const patch_set_t *set,
                        const ref_table_t *refs,
                        const profile_model_t *model, const double *de,
                        double mean_de, double p95_de, double max_de,
                        int warnings)
{
    FILE *f = fopen(path, "w");
    if (!f) {
        return -1;
    }
    fprintf(f, "# hp5400scan colour profile report\n\n");
    if (refs) {
        fprintf(f, "- source: %s\n", refs->source[0] ? refs->source : "?");
        fprintf(f, "- illuminant: %s, observer: %d\n",
                refs->illuminant ? "D50" : "D65", refs->observer);
    }
    fprintf(f, "- patches: %d, warnings: %d\n", set->count, warnings);
    if (model) {
        fprintf(f, "- gamma: %.3f %.3f %.3f\n", model->gamma[0],
                model->gamma[1], model->gamma[2]);
        fprintf(f, "- white xy: %.5f %.5f\n", model->white_xy[0],
                model->white_xy[1]);
        fprintf(f, "- mean dE00: %.2f, p95: %.2f, max: %.2f\n\n",
                mean_de, p95_de, max_de);
    }
    fprintf(f, "| patch | R | G | B | sigma R/G/B | clip0 %% | clip255 %% | "
               "temporal | dE00 |\n");
    fprintf(f, "|---|---|---|---|---|---|---|---|---|\n");
    for (int i = 0; i < set->count; ++i) {
        const patch_t *p = &set->items[i];
        double clip0 = p->stats.clip0[0];
        double clip255 = p->stats.clip255[0];
        double temp = p->temporal_sigma[0];
        if (p->stats.clip0[1] > clip0) clip0 = p->stats.clip0[1];
        if (p->stats.clip0[2] > clip0) clip0 = p->stats.clip0[2];
        if (p->stats.clip255[1] > clip255) clip255 = p->stats.clip255[1];
        if (p->stats.clip255[2] > clip255) clip255 = p->stats.clip255[2];
        if (p->temporal_sigma[1] > temp) temp = p->temporal_sigma[1];
        if (p->temporal_sigma[2] > temp) temp = p->temporal_sigma[2];
        fprintf(f, "| %s | %.1f | %.1f | %.1f | %.2f/%.2f/%.2f | %.2f | "
                   "%.2f | %.2f | %.2f |\n",
                p->code, p->mean[0], p->mean[1], p->mean[2],
                p->stats.std[0], p->stats.std[1], p->stats.std[2],
                clip0, clip255, temp, de ? de[i] : 0.0);
    }
    fclose(f);
    return 0;
}

/* Count .icc files next to the given input; 1 means "use it automatically". */
static int find_icc(const char *path, char *found, size_t size)
{
    char dir[PROFILE_PATH_MAX];
    char pattern[PROFILE_PATH_MAX];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    DWORD attr = GetFileAttributesA(path);
    int hits = 0;

    if (attr != INVALID_FILE_ATTRIBUTES &&
        !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        pattern_dir(path, dir, sizeof(dir));
    } else {
        snprintf(dir, sizeof(dir), "%s", path);
    }
    path_join(pattern, sizeof(pattern), dir, "*.icc");
    h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) {
        return 0;
    }
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            continue;
        }
        ++hits;
        path_join(found, size, dir, fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return hits;
}

/* --holdout accepts substring tokens separated by commas or spaces; matching is
 * case-insensitive, so "Lachs_100,Viola_110" works with codes like
 * "CAPAROL Lachs 100". */
static int holdout_matches(const char *code, const char *tokens)
{
    const char *p = tokens;
    char token[64];

    while (p && *p) {
        size_t n = 0;

        while (*p == ',' || *p == ' ' || *p == ';') {
            ++p;
        }
        while (*p && *p != ',' && *p != ' ' && *p != ';' &&
               n + 1 < sizeof(token)) {
            char c = *p++;
            if (c == '_') {
                c = ' ';
            }
            token[n++] = (char)tolower((unsigned char)c);
        }
        token[n] = '\0';
        if (n > 0) {
            char lc[PROFILE_CODE_MAX];
            size_t k = 0;

            for (const char *q = code; *q && k + 1 < sizeof(lc); ++q) {
                lc[k++] = (char)tolower((unsigned char)*q);
            }
            lc[k] = '\0';
            if (strstr(lc, token) != NULL) {
                return 1;
            }
        }
        while (*p && *p != ',' && *p != ' ' && *p != ';') {
            ++p;
        }
    }
    return 0;
}

/* keep_matching = 1: leave only held-out patches (for check);
 * keep_matching = 0: drop them (for build). */
static int apply_holdout(patch_set_t *set, const char *tokens, int keep_matching)
{
    int out = 0;

    if (!tokens || !tokens[0]) {
        return 0;
    }
    for (int i = 0; i < set->count; ++i) {
        int match = holdout_matches(set->items[i].code, tokens);

        if ((keep_matching && match) || (!keep_matching && !match)) {
            if (out != i) {
                set->items[out] = set->items[i];
            }
            ++out;
        }
    }
    set->count = out;
    return 0;
}

static int cmd_build(const char **paths, int npaths, const char *ref_path,
                     const char *out_icc, const char *report_path,
                     double trim, double forced_gamma, const char *holdout,
                     int despeckle)
{
    ref_table_t refs;
    ref_table_t *refs_ptr = NULL;
    patch_set_t *set = (patch_set_t *)calloc(1, sizeof(*set));
    if (!set) {
        fprintf(stderr, "error: out of memory\n");
        if (refs_ptr) {
            ref_free(&refs);
        }
        return 1;
    }
    profile_model_t model;
    double de[PROFILE_MAX_PATCHES];
    double mean_de = 0.0;
    double p95 = 0.0;
    double max_de = 0.0;
    int worst = 0;
    int warnings = 0;
    char err[512];
    char desc[256];

    if (ref_path) {
        if (ref_load_csv(ref_path, &refs, err, sizeof(err)) != 0) {
            fprintf(stderr, "error: %s\n", err);
            return 1;
        }
        refs_ptr = &refs;
    }
    if (collect_patches_paths(paths, npaths, refs_ptr, 1, set, &warnings,
                        err, sizeof(err)) != 0) {
        fprintf(stderr, "error: %s\n", err);
        if (refs_ptr) {
            ref_free(&refs);
        }
        return 1;
    }
    if (measure_patches(set, trim, despeckle, &warnings, err, sizeof(err)) != 0) {
        fprintf(stderr, "error: %s\n", err);
        if (refs_ptr) {
            ref_free(&refs);
        }
        return 1;
    }
    if (holdout && holdout[0]) {
        int before = set->count;

        apply_holdout(set, holdout, 0);
        printf("holdout: %d patch(es) kept out of the fit (%d remain)\n",
               before - set->count, set->count);
        if (set->count < 3) {
            fprintf(stderr, "error: too few patches left after --holdout\n");
            if (refs_ptr) {
                ref_free(&refs);
            }
            return 1;
        }
    }
    if (fit_model(set->items, set->count, refs_ptr, forced_gamma, &model,
                  &mean_de, err, sizeof(err)) != 0) {
        fprintf(stderr, "error: %s\n", err);
        if (refs_ptr) {
            ref_free(&refs);
        }
        return 1;
    }
    snprintf(desc, sizeof(desc), "hp5400scan profile (%s, gamma %.2f/%.2f/%.2f)",
             refs_ptr && refs_ptr->date[0] ? refs_ptr->date : "no date",
             model.gamma[0], model.gamma[1], model.gamma[2]);
    if (write_icc(&model, out_icc, desc, err, sizeof(err)) != 0) {
        fprintf(stderr, "error: %s\n", err);
        if (refs_ptr) {
            ref_free(&refs);
        }
        return 1;
    }
    if (check_profile(out_icc, set->items, set->count, refs_ptr, &mean_de,
                      &p95, &max_de, &worst, de, err, sizeof(err)) != 0) {
        fprintf(stderr, "error: %s\n", err);
        if (refs_ptr) {
            ref_free(&refs);
        }
        return 1;
    }

    printf("profile: %s\n", out_icc);
    printf("patches: %d (%d warnings), gamma %.2f/%.2f/%.2f\n",
           set->count, warnings, model.gamma[0], model.gamma[1],
           model.gamma[2]);
    printf("dE00: mean %.2f, p95 %.2f, max %.2f (worst: %s)\n",
           mean_de, p95, max_de, set->items[worst].code);
    print_patch_table(set, de);
    if (report_path) {
        if (write_report(report_path, set, refs_ptr, &model, de, mean_de,
                         p95, max_de, warnings) != 0) {
            fprintf(stderr, "warning: cannot write report %s\n", report_path);
        }
    }
    if (refs_ptr) {
        ref_free(&refs);
    }
    return 0;
}

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a;
    double y = *(const double *)b;
    return (x < y) ? -1 : (x > y) ? 1 : 0;
}

static double median_double(const double *v, int n)
{
    double tmp[PROFILE_MAX_PATCHES];

    if (n <= 0) {
        return 0.0;
    }
    memcpy(tmp, v, sizeof(double) * (size_t)n);
    qsort(tmp, (size_t)n, sizeof(double), cmp_double);
    if (n & 1) {
        return tmp[n / 2];
    }
    return 0.5 * (tmp[n / 2 - 1] + tmp[n / 2]);
}

static void lab_to_lch(const double lab[3], double lch[3])
{
    lch[0] = lab[0];
    lch[1] = sqrt(lab[1] * lab[1] + lab[2] * lab[2]);
    lch[2] = atan2(lab[2], lab[1]) * 180.0 / 3.14159265358979323846;
    if (lch[2] < 0.0) {
        lch[2] += 360.0;
    }
}

static double hue_diff(double h1, double h2)
{
    double d = fabs(h1 - h2);

    if (d > 180.0) {
        d = 360.0 - d;
    }
    return d;
}

/* Compare the measured patches with the HLC written in their file names.
 * The device RGB is not sRGB, so the absolute error is large; we only look at
 * deviations from the robust median and at per-family ordering, which reveal
 * typos in the names. */
static void lint_patches(const patch_set_t *set, int *warnings)
{
    double de[PROFILE_MAX_PATCHES];
    double dev[PROFILE_MAX_PATCHES];
    double lch_decl[PROFILE_MAX_PATCHES][3];
    double lch_meas[PROFILE_MAX_PATCHES][3];
    double luma[PROFILE_MAX_PATCHES];
    int idx[PROFILE_MAX_PATCHES];
    char flag[PROFILE_MAX_PATCHES][96];
    int n = 0;
    double med;
    double mad;
    double scale;

    for (int i = 0; i < set->count; ++i) {
        const patch_t *p = &set->items[i];
        double lab[3];

        if (!p->has_ref) {
            continue;
        }
        lab[0] = p->L;
        lab[1] = p->a;
        lab[2] = p->b;
        idx[n] = i;
        de[n] = profile_name_de(p->mean, lab);
        lab_to_lch(lab, lch_decl[n]);
        profile_rough_lab(p->mean, lab);
        lab_to_lch(lab, lch_meas[n]);
        luma[n] = 0.299 * p->mean[0] + 0.587 * p->mean[1] +
                  0.114 * p->mean[2];
        flag[n][0] = '\0';
        ++n;
    }

    if (n < 4) {
        printf("\nlint: need at least 4 patches with HLC names (have %d)\n",
               n);
        return;
    }

    med = median_double(de, n);
    for (int i = 0; i < n; ++i) {
        dev[i] = fabs(de[i] - med);
    }
    mad = 1.4826 * median_double(dev, n);
    scale = (mad > 1e-6) ? mad : 1.0;

    for (int i = 0; i < n; ++i) {
        double z = (de[i] - med) / scale;

        if (z > 3.0) {
            snprintf(flag[i], sizeof(flag[i]), "outlier dE (z=%.1f)", z);
        }
    }

    /* Same hue family: L must follow the measured brightness, and patches that
     * declare nearly the same L/C/H must not be very different on the scanner. */
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            double dL = lch_decl[j][0] - lch_decl[i][0];
            double dC = lch_decl[j][1] - lch_decl[i][1];
            double dH = hue_diff(lch_decl[i][2], lch_decl[j][2]);
            double dY = (luma[j] - luma[i]) /
                        (0.5 * (luma[i] + luma[j]) + 1e-9);

            if (dH <= 6.0 && fabs(dC) <= 6.0 && fabs(dL) >= 3.0) {
                if ((dL > 0.0) != (dY > 0.0) && fabs(dY) > 0.05) {
                    if (!flag[i][0]) {
                        snprintf(flag[i], sizeof(flag[i]),
                                 "L order inverted vs %s",
                                 set->items[idx[j]].code);
                    }
                    if (!flag[j][0]) {
                        snprintf(flag[j], sizeof(flag[j]),
                                 "L order inverted vs %s",
                                 set->items[idx[i]].code);
                    }
                }
            }

            if (fabs(dL) <= 2.0 && fabs(dC) <= 2.0 && dH <= 4.0 &&
                fabs(dY) > 0.08) {
                if (!flag[i][0]) {
                    snprintf(flag[i], sizeof(flag[i]),
                             "same LCH as %s but %.0f%% brighter",
                             set->items[idx[j]].code, 100.0 * fabs(dY));
                }
                if (!flag[j][0]) {
                    snprintf(flag[j], sizeof(flag[j]),
                             "same LCH as %s but %.0f%% darker",
                             set->items[idx[i]].code, 100.0 * fabs(dY));
                }
            }
        }
    }

    printf("\nlint: %d patches with HLC names, median dE00=%.2f "
           "(spread MAD=%.2f)\n", n, med, mad);
    printf("%-26s %-16s %-16s %6s %6s  %s\n", "patch", "declared L C H",
           "measured L C H", "dE00", "z", "flag");
    for (int i = 0; i < n; ++i) {
        printf("%-26s %5.1f %4.0f %4.0f  %5.1f %4.0f %4.0f  %6.2f %6.1f  %s\n",
               set->items[idx[i]].code,
               lch_decl[i][0], lch_decl[i][1], lch_decl[i][2],
               lch_meas[i][0], lch_meas[i][1], lch_meas[i][2],
               de[i], (de[i] - med) / scale, flag[i]);
        if (flag[i][0]) {
            ++(*warnings);
        }
    }
    printf("note: \"measured\" is a rough sRGB assumption for this scanner; "
           "compare it with the declared column, not with absolute values\n");
}

static double patch_grad_max(const patch_t *p)
{
    double grad = fabs(p->stats.grad[0]);

    if (fabs(p->stats.grad[1]) > grad) {
        grad = fabs(p->stats.grad[1]);
    }
    if (fabs(p->stats.grad[2]) > grad) {
        grad = fabs(p->stats.grad[2]);
    }
    return grad;
}

static int cmd_stats(const char **paths, int npaths, double trim, int lint,
                     int despeckle)
{
    patch_set_t *set = (patch_set_t *)calloc(1, sizeof(*set));
    int warnings = 0;
    char err[512];

    if (!set) {
        fprintf(stderr, "error: out of memory\n");
        return 1;
    }
    if (collect_patches_paths(paths, npaths, NULL, 0, set, &warnings,
                        err, sizeof(err)) != 0) {
        fprintf(stderr, "error: %s\n", err);
        free(set);
        return 1;
    }
    if (measure_patches(set, trim, despeckle, &warnings, err, sizeof(err)) != 0) {
        fprintf(stderr, "error: %s\n", err);
        free(set);
        return 1;
    }

    printf("%-18s %7s %7s %7s  %5s %5s %5s  %5s %5s %5s  %4s %5s %4s\n",
           "patch", "R", "G", "B", "sR", "sG", "sB", "mR", "mG", "mB",
           "clip", "grad", "ROI");
    {
        double gvals[PROFILE_MAX_PATCHES];
        double gmed;

        for (int i = 0; i < set->count; ++i) {
            gvals[i] = patch_grad_max(&set->items[i]);
        }
        gmed = median_double(gvals, set->count);
        for (int i = 0; i < set->count; ++i) {
            const patch_t *p = &set->items[i];
            double clip = p->stats.clip0[0];
            double grad = gvals[i];

            if (p->stats.clip0[1] > clip) clip = p->stats.clip0[1];
            if (p->stats.clip0[2] > clip) clip = p->stats.clip0[2];
            if (p->stats.clip255[0] > clip) clip = p->stats.clip255[0];
            if (p->stats.clip255[1] > clip) clip = p->stats.clip255[1];
            if (p->stats.clip255[2] > clip) clip = p->stats.clip255[2];
            if (grad > 8.0) {
                printf("warning: %s: strong top-bottom gradient %.1f codes; "
                       "the patch is probably not flat against the glass\n",
                       p->code, grad);
                ++warnings;
            } else if (fabs(grad - gmed) > 3.0) {
                printf("warning: %s: gradient %.1f codes, unlike the rest "
                       "(median %.1f); re-seat the patch\n",
                       p->code, grad, gmed);
                ++warnings;
            }
            printf("%-18s %7.1f %7.1f %7.1f  %5.1f %5.1f %5.1f  %5.1f %5.1f "
                   "%5.1f  %4.1f %5.1f %4dx%-4d\n",
                   p->code, p->mean[0], p->mean[1], p->mean[2],
                   p->stats.std[0], p->stats.std[1], p->stats.std[2],
                   p->stats.mad[0], p->stats.mad[1], p->stats.mad[2],
                   clip, grad, p->stats.roi_w, p->stats.roi_h);
        }
        printf("gradient: median %.1f codes across %d patches\n", gmed,
               set->count);
    }
    if (lint) {
        lint_patches(set, &warnings);
    }
    printf("files:\n");
    for (int i = 0; i < set->count; ++i) {
        const patch_t *p = &set->items[i];
        printf("  %s:\n", p->code);
        for (int f = 0; f < p->file_count; ++f) {
            printf("    %s\n", base_name(p->files[f]));
        }
    }
    if (warnings) {
        printf("%d warning(s)\n", warnings);
    }
    free(set);
    return 0;
}

static int cmd_check(const char **paths, int npaths, const char *ref_path,
                     const char *icc_path, const char *report_path,
                     double trim, const char *holdout, int despeckle)
{
    ref_table_t refs;
    ref_table_t *refs_ptr = NULL;
    patch_set_t *set = (patch_set_t *)calloc(1, sizeof(*set));
    if (!set) {
        fprintf(stderr, "error: out of memory\n");
        if (refs_ptr) {
            ref_free(&refs);
        }
        return 1;
    }
    double de[PROFILE_MAX_PATCHES];
    double mean_de = 0.0;
    double p95 = 0.0;
    double max_de = 0.0;
    int worst = 0;
    int warnings = 0;
    char err[512];

    if (ref_path) {
        if (ref_load_csv(ref_path, &refs, err, sizeof(err)) != 0) {
            fprintf(stderr, "error: %s\n", err);
            return 1;
        }
        refs_ptr = &refs;
    }
    if (collect_patches_paths(paths, npaths, refs_ptr, 1, set, &warnings,
                        err, sizeof(err)) != 0) {
        fprintf(stderr, "error: %s\n", err);
        if (refs_ptr) {
            ref_free(&refs);
        }
        return 1;
    }
    if (measure_patches(set, trim, despeckle, &warnings, err, sizeof(err)) != 0) {
        fprintf(stderr, "error: %s\n", err);
        if (refs_ptr) {
            ref_free(&refs);
        }
        return 1;
    }
    if (holdout && holdout[0]) {
        apply_holdout(set, holdout, 1);
        printf("holdout: checking %d held-out patch(es)\n", set->count);
        if (set->count < 1) {
            fprintf(stderr, "error: --holdout matched nothing\n");
            if (refs_ptr) {
                ref_free(&refs);
            }
            return 1;
        }
    }
    if (check_profile(icc_path, set->items, set->count, refs_ptr, &mean_de,
                      &p95, &max_de, &worst, de, err, sizeof(err)) != 0) {
        fprintf(stderr, "error: %s\n", err);
        if (refs_ptr) {
            ref_free(&refs);
        }
        return 1;
    }

    printf("profile: %s\n", icc_path);
    printf("patches: %d (%d warnings)\n", set->count, warnings);
    printf("dE00: mean %.2f, p95 %.2f, max %.2f (worst: %s)\n",
           mean_de, p95, max_de, set->items[worst].code);
    print_patch_table(set, de);
    if (report_path) {
        if (write_report(report_path, set, refs_ptr, NULL, de, mean_de,
                         p95, max_de, warnings) != 0) {
            fprintf(stderr, "warning: cannot write report %s\n", report_path);
        }
    }
    if (refs_ptr) {
        ref_free(&refs);
    }
    return 0;
}

static int cmd_template(const char *codes, const char *out_path)
{
    FILE *f;
    char *copy;
    char *p;

    if (!codes || !out_path) {
        fprintf(stderr, "error: --codes and --out are required\n");
        return 1;
    }
    copy = _strdup(codes);
    if (!copy) {
        return 1;
    }
    f = fopen(out_path, "w");
    if (!f) {
        fprintf(stderr, "error: cannot write %s\n", out_path);
        free(copy);
        return 1;
    }
    fprintf(f, "# source=; date=\n");
    fprintf(f, "# illuminant=D65; observer=2\n");
    fprintf(f, "code;L;a;b\n");
    p = copy;
    while (p && *p) {
        char *comma = strchr(p, ',');
        if (comma) {
            *comma = '\0';
        }
        while (*p && isspace((unsigned char)*p)) {
            ++p;
        }
        if (*p) {
            fprintf(f, "%s;;;\n", p);
        }
        p = comma ? comma + 1 : NULL;
    }
    fclose(f);
    free(copy);
    printf("template: %s\n", out_path);
    return 0;
}

static int looks_like_input(const char *arg)
{
    DWORD attr;

    if (!arg || !arg[0]) {
        return 0;
    }
    if (strcmp(arg, ".") == 0 || strcmp(arg, "..") == 0) {
        return 1;
    }
    if (strchr(arg, '*') || strchr(arg, '?')) {
        return 1;
    }
    attr = GetFileAttributesA(arg);
    return attr != INVALID_FILE_ATTRIBUTES;
}

int main(int argc, char **argv)
{
    const char *cmd;
    const char *inputs[64];
    int ninputs = 0;
    const char *ref = NULL;
    const char *out = NULL;
    const char *profile = NULL;
    const char *report = NULL;
    const char *codes = NULL;
    const char *holdout = NULL;
    char out_buf[PROFILE_PATH_MAX];
    char found_icc[PROFILE_PATH_MAX];
    double trim = 0.20;
    double gamma = 0.0;
    int lint = 0;
    int despeckle = 0;

    if (argc < 2) {
        usage();
        return 1;
    }
    cmd = argv[1];

    if (strcmp(cmd, "--help") == 0 || strcmp(cmd, "-h") == 0) {
        usage();
        return 0;
    }
    if (strcmp(cmd, "--version") == 0) {
        printf("hp5400profile %s\n", HP5400SCAN_VERSION);
        return 0;
    }

    if (strcmp(cmd, "selftest") == 0) {
        char err[512];
        if (profile_selftest(err, sizeof(err)) != 0) {
            fprintf(stderr, "selftest FAILED: %s\n", err);
            return 1;
        }
        printf("selftest OK\n");
        return 0;
    }

    /* Convenience: `hp5400profile *.png --out x.icc` (no sub-command) means
     * "build". Only when the first argument clearly looks like an input. */
    if (strcmp(cmd, "build") != 0 && strcmp(cmd, "check") != 0 &&
        strcmp(cmd, "stats") != 0 && strcmp(cmd, "template") != 0) {
        if (!looks_like_input(cmd)) {
            fprintf(stderr, "unknown command: %s\n", cmd);
            usage();
            return 1;
        }
        printf("(assuming \"build\")\n");
        inputs[ninputs++] = cmd;
        cmd = "build";
    }

    for (int i = 2; i < argc; ++i) {
        if (strcmp(argv[i], "--patches") == 0 && i + 1 < argc) {
            if (ninputs < 64) {
                inputs[ninputs++] = argv[++i];
            } else {
                ++i;
            }
        } else if (strcmp(argv[i], "--ref") == 0 && i + 1 < argc) {
            ref = argv[++i];
        } else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            out = argv[++i];
        } else if (strcmp(argv[i], "--profile") == 0 && i + 1 < argc) {
            profile = argv[++i];
        } else if (strcmp(argv[i], "--report") == 0 && i + 1 < argc) {
            report = argv[++i];
        } else if (strcmp(argv[i], "--codes") == 0 && i + 1 < argc) {
            codes = argv[++i];
        } else if (strcmp(argv[i], "--trim") == 0 && i + 1 < argc) {
            trim = atof(argv[++i]);
        } else if (strcmp(argv[i], "--lint") == 0) {
            lint = 1;
        } else if (strcmp(argv[i], "--holdout") == 0 && i + 1 < argc) {
            holdout = argv[++i];
        } else if (strcmp(argv[i], "--despeckle") == 0 && i + 1 < argc) {
            despeckle = atoi(argv[++i]);
            if (despeckle < 1) {
                despeckle = 1;
            }
            if (despeckle > 3) {
                despeckle = 3;
            }
        } else if (strcmp(argv[i], "--gamma") == 0 && i + 1 < argc) {
            gamma = atof(argv[++i]);
        } else if (argv[i][0] == '-' && argv[i][1] != '\0') {
            fprintf(stderr, "unknown argument: %s\n", argv[i]);
            usage();
            return 1;
        } else {
            /* Positional input: file, directory or wildcard pattern. */
            if (ninputs < 64) {
                inputs[ninputs++] = argv[i];
            } else {
                fprintf(stderr, "error: too many inputs\n");
                return 1;
            }
        }
    }

    if (lint && strcmp(cmd, "stats") != 0) {
        fprintf(stderr, "note: --lint is only used by stats\n");
    }

    if (strcmp(cmd, "stats") == 0) {
        if (!ninputs) {
            fprintf(stderr, "error: give a directory, a mask or image files\n");
            return 1;
        }
        return cmd_stats(inputs, ninputs, trim, lint, despeckle);
    }
    if (strcmp(cmd, "build") == 0) {
        if (!ninputs) {
            fprintf(stderr, "error: give a directory, a mask or image files\n");
            return 1;
        }
        if (!out) {
            default_out_path(inputs, ninputs, out_buf, sizeof(out_buf));
            out = out_buf;
        }
        printf("profile will be written to %s\n", out);
        return cmd_build(inputs, ninputs, ref, out, report, trim, gamma,
                         holdout, despeckle);
    }
    if (strcmp(cmd, "check") == 0) {
        if (!ninputs) {
            fprintf(stderr, "error: give a directory, a mask or image files\n");
            return 1;
        }
        if (!profile) {
            int hits = find_icc(inputs[0], found_icc, sizeof(found_icc));

            if (hits == 1) {
                profile = found_icc;
                printf("using profile %s\n", profile);
            } else if (hits == 0) {
                fprintf(stderr, "error: --profile is required (no .icc in %s)\n",
                        inputs[0]);
                return 1;
            } else {
                fprintf(stderr,
                        "error: several .icc in %s; pass --profile explicitly\n",
                        inputs[0]);
                return 1;
            }
        }
        return cmd_check(inputs, ninputs, ref, profile, report, trim, holdout,
                         despeckle);
    }
    if (strcmp(cmd, "template") == 0) {
        return cmd_template(codes, out);
    }

    fprintf(stderr, "unknown command: %s\n", cmd);
    usage();
    return 1;
}

