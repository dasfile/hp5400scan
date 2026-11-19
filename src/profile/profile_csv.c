/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 */
#include "profile.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int is_header(char **fields, int n);
static int find_col(char **fields, int n, const char *name);

static char *trim(char *s)
{
    char *end;

    while (*s && isspace((unsigned char)*s)) {
        ++s;
    }
    end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) {
        *--end = '\0';
    }
    return s;
}

void code_normalize(const char *in, char *out, size_t outsz)
{
    size_t o = 0;

    if (!outsz) {
        return;
    }
    for (const char *p = in; p && *p && o + 1 < outsz; ++p) {
        unsigned char c = (unsigned char)*p;
        if (isalnum(c)) {
            out[o++] = (char)toupper(c);
        }
    }
    out[o] = '\0';
}

int hlc_parse_stem(const char *stem, char *code, size_t code_sz,
                   double *L, double *a, double *b)
{
    double h = 0.0;
    double c = 0.0;
    double l = 0.0;

    if (!stem || !*stem) {
        return -1;
    }

    if (_strnicmp(stem, "RAL", 3) == 0) {
        const char *p = stem + 3;
        double vals[3];
        int n = 0;

        while (n < 3) {
            while (*p && !isdigit((unsigned char)*p)) {
                ++p;
            }
            if (!*p) {
                break;
            }
            vals[n++] = strtod(p, (char **)&p);
        }
        if (n != 3 || vals[0] < 0.0 || vals[0] > 360.0 ||
            vals[1] < 0.0 || vals[1] > 100.0 ||
            vals[2] < 0.0 || vals[2] > 150.0) {
            return -1;
        }
        h = vals[0];
        l = vals[1];
        c = vals[2];
        snprintf(code, code_sz, "RAL %03.0f %02.0f %02.0f", h, l, c);
    } else {
        char tmp[PROFILE_CODE_MAX];
        int have_l = 0;
        int have_c = 0;
        int have_h = 0;

        snprintf(tmp, sizeof(tmp), "%s", stem);
        for (size_t i = 0; stem[i] && i < sizeof(tmp) - 1; ++i) {
            char tag = (char)toupper((unsigned char)stem[i]);
            size_t j;
            char *end = NULL;
            double v;

            if (tag != 'L' && tag != 'C' && tag != 'H') {
                continue;
            }
            if (i > 0 && isalpha((unsigned char)stem[i - 1])) {
                continue;
            }
            j = i + 1;
            while (stem[j] == ' ' || stem[j] == '\t' || stem[j] == '_' ||
                   stem[j] == '-' || stem[j] == '=' || stem[j] == ':') {
                ++j;
            }
            if (!isdigit((unsigned char)stem[j])) {
                continue;
            }
            v = strtod(stem + j, &end);
            if (!end || end == stem + j) {
                continue;
            }
            if (tag == 'L') {
                l = v;
                have_l = 1;
            } else if (tag == 'C') {
                c = v;
                have_c = 1;
            } else {
                h = v;
                have_h = 1;
            }
            while (j < (size_t)(end - stem)) {
                tmp[j] = ' ';
                ++j;
            }
            tmp[i] = ' ';
        }

        if (!have_l || !have_c || !have_h ||
            h < 0.0 || h > 360.0 || l < 0.0 || l > 100.0 ||
            c < 0.0 || c > 150.0) {
            return -1;
        }

        {
            size_t o = 0;
            int space = 0;
            for (size_t i = 0; tmp[i] && o + 1 < code_sz; ++i) {
                char ch = tmp[i];
                if (ch == '_' || ch == '-' || isspace((unsigned char)ch)) {
                    space = 1;
                    continue;
                }
                if (space && o > 0) {
                    code[o++] = ' ';
                }
                space = 0;
                code[o++] = ch;
            }
            code[o] = '\0';
            if (!code[0]) {
                snprintf(code, code_sz, "PATCH");
            }
        }
    }

    *L = l;
    *a = c * cos(h * 3.14159265358979323846 / 180.0);
    *b = c * sin(h * 3.14159265358979323846 / 180.0);
    return 0;
}

static int parse_double(const char *s, double *out)
{
    char buf[64];
    size_t n = 0;
    char *end;

    while (*s && isspace((unsigned char)*s)) {
        ++s;
    }
    while (*s && !isspace((unsigned char)*s) && n + 1 < sizeof(buf)) {
        buf[n++] = (*s == ',') ? '.' : *s;
        ++s;
    }
    buf[n] = '\0';
    if (!n) {
        return -1;
    }
    *out = strtod(buf, &end);
    return (*end == '\0') ? 0 : -1;
}

static int split_fields(char *line, char delim, char **fields, int max)
{
    int n = 0;
    char *p = line;

    while (n < max) {
        fields[n++] = p;
        p = strchr(p, delim);
        if (!p) {
            break;
        }
        *p++ = '\0';
    }
    for (int i = 0; i < n; ++i) {
        fields[i] = trim(fields[i]);
    }
    return n;
}

static void set_meta(ref_table_t *t, const char *key, const char *value)
{
    if (_stricmp(key, "illuminant") == 0) {
        t->illuminant = (_stricmp(value, "d50") == 0) ? 1 : 0;
    } else if (_stricmp(key, "observer") == 0) {
        t->observer = (atoi(value) == 10) ? 10 : 2;
    } else if (_stricmp(key, "source") == 0) {
        snprintf(t->source, sizeof(t->source), "%s", value);
    } else if (_stricmp(key, "date") == 0) {
        snprintf(t->date, sizeof(t->date), "%s", value);
    }
}

static void parse_comment(char *line, ref_table_t *t)
{
    char *body = trim(line + 1);
    char *fields[8];
    int n = split_fields(body, ';', fields, 8);

    for (int i = 0; i < n; ++i) {
        char *eq = strchr(fields[i], '=');
        if (!eq) {
            continue;
        }
        *eq = '\0';
        set_meta(t, trim(fields[i]), trim(eq + 1));
    }
}

static int is_header(char **fields, int n)
{
    if (n < 2) {
        return 0;
    }
    return _stricmp(fields[0], "code") == 0 ||
           _stricmp(fields[0], "name") == 0;
}

int ref_load_csv(const char *path, ref_table_t *table, char *err, size_t errsz)
{
    FILE *f;
    char line[2048];
    int line_no = 0;
    int space = 0; /* 0 Lab, 1 sRGB */
    int have_header = 0;
    int col_code = 0;
    int col_L = 1, col_a = 2, col_b = 3;
    int col_r = 1, col_g = 2, col_bb = 3;
    int col_file = -1;
    int col_x = -1, col_y = -1, col_w = -1, col_h = -1;

    memset(table, 0, sizeof(*table));
    table->illuminant = 0;
    table->observer = 2;

    f = fopen(path, "r");
    if (!f) {
        snprintf(err, errsz, "cannot open CSV: %s", path);
        return -1;
    }
    table->rows = (ref_row_t *)calloc(PROFILE_MAX_PATCHES,
                                      sizeof(ref_row_t));
    if (!table->rows) {
        fclose(f);
        snprintf(err, errsz, "out of memory");
        return -1;
    }

    while (fgets(line, sizeof(line), f)) {
        char *s;
        char *fields[16];
        int n;
        ref_row_t *row;

        ++line_no;
        s = trim(line);
        if (s[0] == '\0') {
            continue;
        }
        if (s[0] == '#') {
            parse_comment(s, table);
            continue;
        }

        n = split_fields(s, strchr(s, ';') ? ';' : ',', fields, 16);

        if (!have_header && is_header(fields, n)) {
            have_header = 1;
            col_code = find_col(fields, n, "code");
            if (col_code < 0) {
                col_code = find_col(fields, n, "name");
            }
            col_L = find_col(fields, n, "L");
            col_a = find_col(fields, n, "a");
            col_b = find_col(fields, n, "b");
            col_r = find_col(fields, n, "R");
            col_g = find_col(fields, n, "G");
            col_bb = find_col(fields, n, "B");
            col_file = find_col(fields, n, "file");
            col_x = find_col(fields, n, "x_mm");
            col_y = find_col(fields, n, "y_mm");
            col_w = find_col(fields, n, "w_mm");
            col_h = find_col(fields, n, "h_mm");
            if (col_L >= 0 && col_a >= 0 && col_b >= 0) {
                space = 0;
            } else if (col_r >= 0 && col_g >= 0 && col_bb >= 0) {
                space = 1;
            } else {
                snprintf(err, errsz, "%s:%d: header needs L,a,b or R,G,B",
                         path, line_no);
                goto fail;
            }
            continue;
        }

        if (table->count >= PROFILE_MAX_PATCHES) {
            snprintf(err, errsz, "%s:%d: too many rows", path, line_no);
            goto fail;
        }
        if (n < 4 || col_code < 0 || col_code >= n) {
            snprintf(err, errsz, "%s:%d: expected code + 3 values",
                     path, line_no);
            goto fail;
        }

        row = &table->rows[table->count];
        memset(row, 0, sizeof(*row));
        snprintf(row->code, sizeof(row->code), "%s", fields[col_code]);
        if (col_file >= 0 && col_file < n) {
            snprintf(row->file, sizeof(row->file), "%s",
                     fields[col_file]);
        }
        row->has_area = (col_x >= 0 && col_y >= 0 &&
                         col_w >= 0 && col_h >= 0);
        if (row->has_area) {
            if (col_x >= n || col_y >= n || col_w >= n || col_h >= n ||
                parse_double(fields[col_x], &row->x_mm) != 0 ||
                parse_double(fields[col_y], &row->y_mm) != 0 ||
                parse_double(fields[col_w], &row->w_mm) != 0 ||
                parse_double(fields[col_h], &row->h_mm) != 0) {
                snprintf(err, errsz, "%s:%d: bad area", path, line_no);
                goto fail;
            }
        }

        if (!space) {
            if (col_L >= n || col_a >= n || col_b >= n ||
                parse_double(fields[col_L], &row->L) != 0 ||
                parse_double(fields[col_a], &row->a) != 0 ||
                parse_double(fields[col_b], &row->b) != 0) {
                snprintf(err, errsz, "%s:%d: bad Lab values", path,
                         line_no);
                goto fail;
            }
        } else {
            if (col_r >= n || col_g >= n || col_bb >= n ||
                parse_double(fields[col_r], &row->r) != 0 ||
                parse_double(fields[col_g], &row->g) != 0 ||
                parse_double(fields[col_bb], &row->bb) != 0) {
                snprintf(err, errsz, "%s:%d: bad RGB values", path,
                         line_no);
                goto fail;
            }
        }
        row->has_ref = 1;
        row->ref_space = space;
        ++table->count;
    }

    fclose(f);
    if (!table->count) {
        snprintf(err, errsz, "%s: no data rows", path);
        ref_free(table);
        return -1;
    }
    return 0;

fail:
    fclose(f);
    ref_free(table);
    return -1;
}

void ref_free(ref_table_t *table)
{
    free(table->rows);
    table->rows = NULL;
    table->count = 0;
}

ref_row_t *ref_find_row(ref_table_t *table, const char *code)
{
    char want[PROFILE_CODE_MAX];
    char have[PROFILE_CODE_MAX];

    code_normalize(code, want, sizeof(want));
    for (int i = 0; i < table->count; ++i) {
        code_normalize(table->rows[i].code, have, sizeof(have));
        if (strcmp(want, have) == 0) {
            return &table->rows[i];
        }
    }
    return NULL;
}


static int find_col(char **fields, int n, const char *name)
{
    for (int i = 0; i < n; ++i) {
        if (_stricmp(fields[i], name) == 0) {
            return i;
        }
    }
    return -1;
}
