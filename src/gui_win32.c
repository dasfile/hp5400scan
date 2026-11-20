/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 *
 * Minimal native WinAPI GUI front-end for hp5400scan.exe.
 * No C++, no Qt/GTK, no Python/Tk.
 */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IDC_DPI        1001
#define IDC_MODE       1002
#define IDC_AREA       1003
#define IDC_OUTPUT     1004
#define IDC_BROWSE     1005
#define IDC_PREVIEW    1006
#define IDC_SCAN       1007
#define IDC_CANCEL     1008
#define IDC_GIMP       1009
#define IDC_FOLDER     1010
#define IDC_LOG        1011
#define IDC_STATUS     1012
#define IDC_PROFILE    1013
#define IDC_SMOKE      1014
#define IDC_SHARPEN    1015
#define IDC_FULLPAGE   1016
#define IDC_CLEAR      1017
#define IDC_NOCOLOR    1018
#define IDC_SHARPAMT   1019
#define IDC_FORMAT     1020
#define IDC_RESET      1021
#define IDC_UNITS      1022
#define IDC_AREAAPPLY  1023
#define IDC_PRESET     1024
#define IDC_NEXTPATCH  1025
#define IDC_LOCKSIZE   1026
#define IDC_X          1027
#define IDC_Y          1028
#define IDC_COLOR      1029
#define IDC_ICCBROWSE  1030
#define IDC_GAMMA      1031
#define IDC_AREASPLIT  1032
#define IDC_OUTSPLIT   1033

#define PREVIEW_RULER  32

#define AREA_W_DEF     180
#define AREA_W_MIN     120
#define AREA_W_MAX     420
#define OUT_W_DEF      420
#define OUT_W_MIN      180
#define SPLIT_W        6

#define PAGE_W_MM      216.0
#define PAGE_H_MM      297.0
#define PATCH_GAP_MM   5.0
#define MIN_SEL_MM     0.34
#define SEL_EDGE_PX    6

#define SEL_HIT_NONE   0
#define SEL_HIT_LEFT   1
#define SEL_HIT_RIGHT  2
#define SEL_HIT_TOP    4
#define SEL_HIT_BOTTOM 8
#define SEL_HIT_INSIDE 16

#define WM_APP_LOG      (WM_APP + 1)
#define WM_APP_DONE     (WM_APP + 2)
#define WM_APP_STARTUP  (WM_APP + 3)

#ifndef HP5400SCAN_VERSION
#define HP5400SCAN_VERSION "0.0.0-dev"
#endif

static HWND g_hwnd;
static HWND g_dpi;
static HWND g_mode;
static HWND g_area;
static HWND g_x;
static HWND g_y;
static HWND g_output;
static HWND g_profile;
static HWND g_sharpen;
static HWND g_sharpamt;
static HWND g_gamma_edit;
static HWND g_color;
static HWND g_icc_browse;
static HWND g_format;
static HWND g_units;
static HWND g_preset;
static HWND g_lock;
static HWND g_next;
static HWND g_lbl_x;
static HWND g_lbl_y;
static HWND g_apply;
static HWND g_browse;
static HWND g_lbl_format;
static HWND g_area_split;
static HWND g_out_split;
static int g_area_w = AREA_W_DEF;
static int g_out_w = OUT_W_DEF;
static int g_split_drag;     /* 1 = area splitter, 2 = output splitter */
static int g_split_x0;
static int g_split_w0;
static HWND g_preview;
static HWND g_log;
static HWND g_status;
static HWND g_btn_preview;
static HWND g_btn_scan;
static HWND g_btn_cancel;

static HFONT g_font;
static char g_exe[MAX_PATH + 32];
static char g_exe_dir[MAX_PATH];
static char g_log_path[MAX_PATH + 32];
static char g_preview_path[MAX_PATH + 32];
static DWORD g_log_offset;
static int g_last_kind;
static int g_startup_checked;
static int g_sync_edits;   /* suppress EN_CHANGE preset reset while syncing */

#define MAX_ICC_PROFILES 32
#define ICC_PATH_MAX (MAX_PATH * 2)
static char g_icc_paths[MAX_ICC_PROFILES][ICC_PATH_MAX];
static int g_icc_count;
static int g_color_mode;   /* 0 built-in curves, 1 raw, 2 ICC profile */
static char g_icc_path[ICC_PATH_MAX];

static unsigned char *g_prev_rgb;
static int g_prev_w;
static int g_prev_h;
static int g_sel_active;
static int g_sel_valid;
static double g_area_mm[4] = { 0.0, 0.0, PAGE_W_MM, PAGE_H_MM };
static int g_drag_mode;          /* 0 none, 1 new, 2 move, 3 resize */
static int g_drag_edges;
static double g_drag_mm[4];      /* area at drag start */
static double g_drag_anchor_mm[2];
static volatile LONG g_busy;
static HANDLE g_process;
static HANDLE g_cancel_event;

static void set_status(const char *text)
{
    SetWindowTextA(g_status, text);
}

static void append_log(const char *text)
{
    int old_len;
    int add_len;
    char *buf;

    if (!g_log || !text) {
        return;
    }

    old_len = GetWindowTextLengthA(g_log);
    add_len = (int)strlen(text);
    buf = (char *)malloc((size_t)old_len + (size_t)add_len + 1);
    if (!buf) {
        return;
    }
    if (old_len > 0) {
        GetWindowTextA(g_log, buf, old_len + 1);
    }
    memcpy(buf + old_len, text, (size_t)add_len + 1);
    SetWindowTextA(g_log, buf);
    free(buf);
}

static void set_busy(int busy)
{
    InterlockedExchange(&g_busy, busy ? 1 : 0);
    EnableWindow(g_btn_preview, !busy);
    EnableWindow(g_btn_scan, !busy);
    EnableWindow(g_btn_cancel, busy);
    set_status(busy ? "Scanning..." : "Ready");
}

static void get_text(HWND h, char *buf, int size)
{
    if (size <= 0) {
        return;
    }
    GetWindowTextA(h, buf, size);
    buf[size - 1] = '\0';
}

static int file_exists(const char *path)
{
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

static const char *find_exe(void)
{
    const char *env = getenv("HP5400SCAN_EXE");
    if (env && file_exists(env)) {
        return env;
    }
    return g_exe;
}

static void split_dir(const char *path, char *dir, int dir_size)
{
    const char *slash = strrchr(path, '\\');
    const char *slash2 = strrchr(path, '/');
    if (slash2 > slash) {
        slash = slash2;
    }
    if (!slash) {
        snprintf(dir, dir_size, ".");
        return;
    }
    snprintf(dir, dir_size, "%.*s", (int)(slash - path), path);
}

static HWND make_control(const char *cls, const char *text, DWORD style,
                         int x, int y, int w, int h, int id)
{
    HWND c = CreateWindowExA(
        0, cls, text,
        WS_CHILD | WS_VISIBLE | style,
        x, y, w, h, g_hwnd, (HMENU)(INT_PTR)id, GetModuleHandleA(NULL), NULL);
    if (c && g_font) {
        SendMessageA(c, WM_SETFONT, (WPARAM)g_font, TRUE);
    }
    return c;
}

static void preview_free(void)
{
    free(g_prev_rgb);
    g_prev_rgb = NULL;
    g_prev_w = 0;
    g_prev_h = 0;
    g_sel_active = 0;
    g_sel_valid = 0;
}

static int preview_load(const char *path)
{
    FILE *f;
    char magic[3] = {0};
    int w, h, maxval;
    unsigned char *rgb;
    size_t bytes;

    f = fopen(path, "rb");
    if (!f) {
        return -1;
    }
    if (fscanf(f, "%2s", magic) != 1 || strcmp(magic, "P6") != 0) {
        fclose(f);
        return -1;
    }
    if (fscanf(f, "%d %d %d", &w, &h, &maxval) != 3 ||
        w <= 0 || h <= 0 || maxval != 255) {
        fclose(f);
        return -1;
    }
    (void)fgetc(f);
    bytes = (size_t)w * (size_t)h * 3u;
    rgb = (unsigned char *)malloc(bytes);
    if (!rgb) {
        fclose(f);
        return -1;
    }
    if (fread(rgb, 1, bytes, f) != bytes) {
        free(rgb);
        fclose(f);
        return -1;
    }
    fclose(f);

    /* PPM is RGB; 24-bit Windows DIB is BGR. */
    for (size_t i = 0; i < bytes; i += 3) {
        unsigned char t = rgb[i];
        rgb[i] = rgb[i + 2];
        rgb[i + 2] = t;
    }

    preview_free();
    g_prev_rgb = rgb;
    g_prev_w = w;
    g_prev_h = h;
    if (g_preview) {
        InvalidateRect(g_preview, NULL, TRUE);
    }
    return 0;
}

static void preview_dest(HWND hwnd, RECT *r)
{
    RECT client;
    int cw, ch;
    double scale;

    GetClientRect(hwnd, &client);
    cw = client.right - client.left;
    ch = client.bottom - client.top;
    if (!g_prev_rgb || g_prev_w <= 0 || g_prev_h <= 0 ||
        cw <= 0 || ch <= 0) {
        SetRectEmpty(r);
        return;
    }
    /* Keep the physical page aspect (216 x 297 mm), with margins for
     * the rulers on the top and left. */
    cw -= PREVIEW_RULER;
    ch -= PREVIEW_RULER;
    if (cw <= 0 || ch <= 0) {
        SetRectEmpty(r);
        return;
    }
    scale = (double)cw / 216.0;
    if ((double)ch / 297.0 < scale) {
        scale = (double)ch / 297.0;
    }
    {
        int img_w = (int)(216.0 * scale);
        int img_h = (int)(297.0 * scale);
        r->left = PREVIEW_RULER + (cw - img_w) / 2;
        r->top = PREVIEW_RULER + (ch - img_h) / 2;
        r->right = r->left + img_w;
        r->bottom = r->top + img_h;
    }
}

static int current_dpi(void)
{
    char text[32];
    int dpi;

    get_text(g_dpi, text, sizeof(text));
    dpi = atoi(text);
    return dpi > 0 ? dpi : 300;
}

static int current_unit(void)
{
    int unit = (int)SendMessageA(g_units, CB_GETCURSEL, 0, 0);
    if (unit < 0 || unit > 3) {
        unit = 0;
    }
    return unit;
}

static const char *unit_name(int unit)
{
    static const char *names[] = { "mm", "cm", "in", "px" };
    if (unit < 0 || unit > 3) {
        unit = 0;
    }
    return names[unit];
}

/* Millimetres in one display unit. */
static double unit_mm(int unit, int dpi)
{
    switch (unit) {
    case 1: return 10.0;
    case 2: return 25.4;
    case 3: return dpi > 0 ? 25.4 / (double)dpi : 25.4 / 300.0;
    default: return 1.0;
    }
}

static void clamp_area(double a[4])
{
    if (a[2] < MIN_SEL_MM) a[2] = MIN_SEL_MM;
    if (a[3] < MIN_SEL_MM) a[3] = MIN_SEL_MM;
    if (a[2] > PAGE_W_MM) a[2] = PAGE_W_MM;
    if (a[3] > PAGE_H_MM) a[3] = PAGE_H_MM;
    if (a[0] < 0.0) a[0] = 0.0;
    if (a[1] < 0.0) a[1] = 0.0;
    if (a[0] + a[2] > PAGE_W_MM) {
        a[0] = PAGE_W_MM - a[2];
        if (a[0] < 0.0) {
            a[0] = 0.0;
            a[2] = PAGE_W_MM;
        }
    }
    if (a[1] + a[3] > PAGE_H_MM) {
        a[1] = PAGE_H_MM - a[3];
        if (a[1] < 0.0) {
            a[1] = 0.0;
            a[3] = PAGE_H_MM;
        }
    }
}

static void area_to_text(char *buf, size_t size)
{
    int unit = current_unit();
    int dpi = current_dpi();
    double k = unit_mm(unit, dpi);
    double v0 = g_area_mm[0] / k;
    double v1 = g_area_mm[1] / k;
    double v2 = g_area_mm[2] / k;
    double v3 = g_area_mm[3] / k;

    switch (unit) {
    case 1:  /* cm */
        snprintf(buf, size, "%.2f,%.2f,%.2f,%.2f", v0, v1, v2, v3);
        break;
    case 2:  /* inch */
        snprintf(buf, size, "%.3f,%.3f,%.3f,%.3f", v0, v1, v2, v3);
        break;
    case 3:  /* output pixels at the current dpi */
        snprintf(buf, size, "%.0f,%.0f,%.0f,%.0f", v0, v1, v2, v3);
        break;
    default:
        snprintf(buf, size, "%.1f,%.1f,%.1f,%.1f", v0, v1, v2, v3);
        break;
    }
}

static void format_unit_value(int unit, int dpi, double mm,
                              char *buf, size_t size)
{
    double v = mm / unit_mm(unit, dpi);

    switch (unit) {
    case 1:
        snprintf(buf, size, "%.2f", v);
        break;
    case 2:
        snprintf(buf, size, "%.3f", v);
        break;
    case 3:
        snprintf(buf, size, "%.0f", v);
        break;
    default:
        snprintf(buf, size, "%.1f", v);
        break;
    }
}

/* Rewrite Area and X/Y fields from g_area_mm without triggering EN_CHANGE
 * side effects. */
static void sync_area_fields(void)
{
    char text[128];
    char x[32];
    char y[32];
    int unit = current_unit();
    int dpi = current_dpi();

    area_to_text(text, sizeof(text));
    format_unit_value(unit, dpi, g_area_mm[0], x, sizeof(x));
    format_unit_value(unit, dpi, g_area_mm[1], y, sizeof(y));

    g_sync_edits = 1;
    SetWindowTextA(g_area, text);
    if (g_x) {
        SetWindowTextA(g_x, x);
    }
    if (g_y) {
        SetWindowTextA(g_y, y);
    }
    g_sync_edits = 0;
}

static int text_to_area_mm(const char *text, double out[4])
{
    double v[4];
    double k = unit_mm(current_unit(), current_dpi());

    if (sscanf(text, "%lf,%lf,%lf,%lf", &v[0], &v[1], &v[2], &v[3]) != 4) {
        return -1;
    }
    for (int i = 0; i < 4; ++i) {
        out[i] = v[i] * k;
    }
    if (out[2] <= 0.0 || out[3] <= 0.0) {
        return -1;
    }
    return 0;
}

static void update_area_status(void)
{
    char text[192];
    int dpi = current_dpi();
    double px_w = g_area_mm[2] * dpi / 25.4;
    double px_h = g_area_mm[3] * dpi / 25.4;

    snprintf(text, sizeof(text),
             "Area: %.1f,%.1f,%.1f,%.1f mm | %.0fx%.0f px @ %d dpi",
             g_area_mm[0], g_area_mm[1], g_area_mm[2], g_area_mm[3],
             px_w, px_h, dpi);
    set_status(text);
}

static void set_area_mm(const double a[4])
{
    memcpy(g_area_mm, a, sizeof(g_area_mm));
    clamp_area(g_area_mm);
    g_sel_valid = 1;
    sync_area_fields();
    update_area_status();
    if (g_preview) {
        InvalidateRect(g_preview, NULL, FALSE);
    }
}

static void preview_sel_rect(RECT *r)
{
    RECT dest;

    r->left = r->top = r->right = r->bottom = 0;
    if (!g_preview || !g_prev_rgb) {
        return;
    }
    preview_dest(g_preview, &dest);
    if (IsRectEmpty(&dest)) {
        return;
    }
    r->left = dest.left + (int)lround(g_area_mm[0] / PAGE_W_MM *
                                     (dest.right - dest.left));
    r->top = dest.top + (int)lround(g_area_mm[1] / PAGE_H_MM *
                                    (dest.bottom - dest.top));
    r->right = dest.left + (int)lround((g_area_mm[0] + g_area_mm[2]) /
                                       PAGE_W_MM * (dest.right - dest.left));
    r->bottom = dest.top + (int)lround((g_area_mm[1] + g_area_mm[3]) /
                                       PAGE_H_MM * (dest.bottom - dest.top));
}

static void apply_area_text(void)
{
    char text[128];
    double mm[4];

    get_text(g_area, text, sizeof(text));
    if (text_to_area_mm(text, mm) != 0) {
        MessageBoxA(g_hwnd, "Area must be x,y,w,h with positive w and h.",
                    "hp5400scan", MB_ICONWARNING);
        return;
    }
    set_area_mm(mm);
}

static void apply_xy_text(void)
{
    char x[64];
    char y[64];
    double xv;
    double yv;
    double k = unit_mm(current_unit(), current_dpi());
    double a[4];

    get_text(g_x, x, sizeof(x));
    get_text(g_y, y, sizeof(y));
    if (sscanf(x, "%lf", &xv) != 1 || sscanf(y, "%lf", &yv) != 1) {
        MessageBoxA(g_hwnd, "X and Y must be numbers.", "hp5400scan",
                    MB_ICONWARNING);
        return;
    }

    memcpy(a, g_area_mm, sizeof(a));
    a[0] = xv * k;
    a[1] = yv * k;
    set_area_mm(a);
}

static WNDPROC g_area_old_proc;
static WNDPROC g_x_old_proc;
static WNDPROC g_y_old_proc;
static WNDPROC g_output_old_proc;

static LRESULT CALLBACK edit_subclass_proc(HWND hwnd, UINT msg, WPARAM wparam,
                                           LPARAM lparam)
{
    int id = GetDlgCtrlID(hwnd);
    WNDPROC old = g_area_old_proc;

    if (id == IDC_X) {
        old = g_x_old_proc;
    } else if (id == IDC_Y) {
        old = g_y_old_proc;
    } else if (id == IDC_OUTPUT) {
        old = g_output_old_proc;
    }

    if (msg == WM_KEYDOWN && wparam == VK_RETURN) {
        if (id == IDC_X || id == IDC_Y) {
            apply_xy_text();
        } else if (id == IDC_OUTPUT) {
            PostMessageA(GetParent(hwnd), WM_COMMAND,
                         MAKEWPARAM(IDC_SCAN, BN_CLICKED), 0);
        } else {
            apply_area_text();
        }
        return 0;
    }

    if ((msg == WM_KEYDOWN && wparam == 'A' &&
         (GetKeyState(VK_CONTROL) & 0x8000)) ||
        (msg == WM_CHAR && wparam == 1)) {
        SendMessageA(hwnd, EM_SETSEL, 0, (LPARAM)-1);
        return 0;
    }

    return CallWindowProcA(old, hwnd, msg, wparam, lparam);
}

static void install_edit_subclass(HWND edit, WNDPROC *old)
{
    *old = (WNDPROC)SetWindowLongPtrA(edit, GWLP_WNDPROC,
                                      (LONG_PTR)edit_subclass_proc);
}

static void draw_rulers(HDC hdc, const RECT *client, const RECT *dest)
{
    int unit;
    double page_w = 216.0;
    double page_h = 297.0;
    double step = 10.0;
    double label_step = 50.0;
    int label_every;
    int i;
    char text[32];
    RECT top_band = { 0, 0, client->right, PREVIEW_RULER };
    RECT left_band = { 0, 0, PREVIEW_RULER, client->bottom };
    HBRUSH band = GetSysColorBrush(COLOR_BTNFACE);
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(100, 100, 100));
    HPEN old_pen;
    int old_bk;
    COLORREF old_color;

    if (!g_prev_rgb || IsRectEmpty(dest)) {
        return;
    }

    unit = (int)SendMessageA(g_units, CB_GETCURSEL, 0, 0);
    if (unit == 2) { /* inches */
        step = 25.4;
        label_step = 25.4;
    } else if (unit == 3) { /* image pixels */
        page_w = g_prev_w;
        page_h = g_prev_h;
        step = 100.0;
        label_step = 500.0;
    }

    FillRect(hdc, &top_band, band);
    FillRect(hdc, &left_band, band);
    old_pen = (HPEN)SelectObject(hdc, pen);
    old_bk = SetBkMode(hdc, TRANSPARENT);
    old_color = SetTextColor(hdc, RGB(40, 40, 40));

    label_every = (int)(label_step / step + 0.5);
    if (label_every < 1) {
        label_every = 1;
    }

    for (i = 0; i * step <= page_w + 0.01; ++i) {
        double v = i * step;
        int x = dest->left + (int)(v / page_w *
                                   (dest->right - dest->left));
        MoveToEx(hdc, x, PREVIEW_RULER - 1, NULL);
        LineTo(hdc, x, PREVIEW_RULER - 6);
        if (i % label_every == 0) {
            if (unit == 1) {
                snprintf(text, sizeof(text), "%.1f", v / 10.0);
            } else if (unit == 2) {
                snprintf(text, sizeof(text), "%d", i + 1);
            } else {
                snprintf(text, sizeof(text), "%d", (int)(v + 0.5));
            }
            TextOutA(hdc, x + 2, 2, text, (int)strlen(text));
        }
    }

    for (i = 0; i * step <= page_h + 0.01; ++i) {
        double v = i * step;
        int y = dest->top + (int)(v / page_h *
                                  (dest->bottom - dest->top));
        MoveToEx(hdc, PREVIEW_RULER - 1, y, NULL);
        LineTo(hdc, PREVIEW_RULER - 6, y);
        if (i % label_every == 0) {
            if (unit == 1) {
                snprintf(text, sizeof(text), "%.1f", v / 10.0);
            } else if (unit == 2) {
                snprintf(text, sizeof(text), "%d", i + 1);
            } else {
                snprintf(text, sizeof(text), "%d", (int)(v + 0.5));
            }
            TextOutA(hdc, 2, y + 1, text, (int)strlen(text));
        }
    }

    MoveToEx(hdc, 0, PREVIEW_RULER - 1, NULL);
    LineTo(hdc, PREVIEW_RULER - 1, PREVIEW_RULER - 1);
    LineTo(hdc, PREVIEW_RULER - 1, 0);

    SetTextColor(hdc, old_color);
    SetBkMode(hdc, old_bk);
    SelectObject(hdc, old_pen);
    DeleteObject(pen);
}

static void point_to_mm(POINT pt, double *x, double *y)
{
    RECT dest;

    *x = 0.0;
    *y = 0.0;
    preview_dest(g_preview, &dest);
    if (IsRectEmpty(&dest)) {
        return;
    }
    *x = (double)(pt.x - dest.left) / (dest.right - dest.left) * PAGE_W_MM;
    *y = (double)(pt.y - dest.top) / (dest.bottom - dest.top) * PAGE_H_MM;
    if (*x < 0.0) *x = 0.0;
    if (*y < 0.0) *y = 0.0;
    if (*x > PAGE_W_MM) *x = PAGE_W_MM;
    if (*y > PAGE_H_MM) *y = PAGE_H_MM;
}

static int sel_hit_test(POINT pt)
{
    RECT r;
    int hit = 0;

    if (!g_sel_valid) {
        return SEL_HIT_NONE;
    }
    preview_sel_rect(&r);
    if (IsRectEmpty(&r)) {
        return SEL_HIT_NONE;
    }
    if (pt.x < r.left - SEL_EDGE_PX || pt.x > r.right + SEL_EDGE_PX ||
        pt.y < r.top - SEL_EDGE_PX || pt.y > r.bottom + SEL_EDGE_PX) {
        return SEL_HIT_NONE;
    }
    if (abs(pt.x - r.left) <= SEL_EDGE_PX) hit |= SEL_HIT_LEFT;
    if (abs(pt.x - r.right) <= SEL_EDGE_PX) hit |= SEL_HIT_RIGHT;
    if (abs(pt.y - r.top) <= SEL_EDGE_PX) hit |= SEL_HIT_TOP;
    if (abs(pt.y - r.bottom) <= SEL_EDGE_PX) hit |= SEL_HIT_BOTTOM;
    if (hit == 0 && pt.x > r.left && pt.x < r.right &&
        pt.y > r.top && pt.y < r.bottom) {
        hit = SEL_HIT_INSIDE;
    }
    return hit;
}

static int lock_size(void)
{
    return SendMessageA(g_lock, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

/* A full-page rectangle has nowhere to move; a drag inside it must start a new
 * selection instead of a no-op move. */
static int sel_can_move(void)
{
    return g_area_mm[0] > 0.01 || g_area_mm[1] > 0.01 ||
           g_area_mm[0] + g_area_mm[2] < PAGE_W_MM - 0.01 ||
           g_area_mm[1] + g_area_mm[3] < PAGE_H_MM - 0.01;
}

static void drag_update(POINT pt)
{
    double mx, my;
    double a[4];

    point_to_mm(pt, &mx, &my);
    memcpy(a, g_drag_mm, sizeof(a));

    if (g_drag_mode == 1) { /* new rectangle from anchor */
        a[0] = mx < g_drag_anchor_mm[0] ? mx : g_drag_anchor_mm[0];
        a[1] = my < g_drag_anchor_mm[1] ? my : g_drag_anchor_mm[1];
        a[2] = fabs(mx - g_drag_anchor_mm[0]);
        a[3] = fabs(my - g_drag_anchor_mm[1]);
    } else if (g_drag_mode == 2) { /* move */
        a[0] = g_drag_mm[0] + (mx - g_drag_anchor_mm[0]);
        a[1] = g_drag_mm[1] + (my - g_drag_anchor_mm[1]);
    } else if (g_drag_mode == 3) { /* resize */
        double right = g_drag_mm[0] + g_drag_mm[2];
        double bottom = g_drag_mm[1] + g_drag_mm[3];

        if (g_drag_edges & SEL_HIT_LEFT) {
            a[0] = mx;
            a[2] = right - mx;
        } else if (g_drag_edges & SEL_HIT_RIGHT) {
            a[2] = mx - g_drag_mm[0];
        }
        if (g_drag_edges & SEL_HIT_TOP) {
            a[1] = my;
            a[3] = bottom - my;
        } else if (g_drag_edges & SEL_HIT_BOTTOM) {
            a[3] = my - g_drag_mm[1];
        }
    }

    clamp_area(a);
    memcpy(g_area_mm, a, sizeof(g_area_mm));
    g_sel_valid = 1;
    update_area_status();
    if (g_preview) {
        InvalidateRect(g_preview, NULL, FALSE);
    }
}

static LRESULT CALLBACK preview_proc(HWND hwnd, UINT msg, WPARAM wparam,
                                     LPARAM lparam)
{
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT client;
        RECT dest;
        BITMAPINFO bmi;
        HDC mem;
        HBITMAP mem_bmp;
        HGDIOBJ old_bmp;
        int width;
        int height;

        GetClientRect(hwnd, &client);
        width = client.right - client.left;
        height = client.bottom - client.top;
        if (width <= 0 || height <= 0) {
            EndPaint(hwnd, &ps);
            return 0;
        }

        mem = CreateCompatibleDC(hdc);
        mem_bmp = CreateCompatibleBitmap(hdc, width, height);
        old_bmp = SelectObject(mem, mem_bmp);

        FillRect(mem, &client, (HBRUSH)(COLOR_BTNFACE + 1));
        preview_dest(hwnd, &dest);

        if (g_prev_rgb && !IsRectEmpty(&dest)) {
            memset(&bmi, 0, sizeof(bmi));
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = g_prev_w;
            bmi.bmiHeader.biHeight = -g_prev_h;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 24;
            bmi.bmiHeader.biCompression = BI_RGB;
            SetStretchBltMode(mem, COLORONCOLOR);
            StretchDIBits(mem, dest.left, dest.top,
                          dest.right - dest.left, dest.bottom - dest.top,
                          0, 0, g_prev_w, g_prev_h, g_prev_rgb, &bmi,
                          DIB_RGB_COLORS, SRCCOPY);
            FrameRect(mem, &dest, (HBRUSH)GetStockObject(GRAY_BRUSH));
        } else {
            DrawTextA(mem, "Press Preview to load a page image.\r\n"
                           "Then drag a rectangle to select the scan area.",
                     -1, &client, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
        }

        draw_rulers(mem, &client, &dest);

        if ((g_sel_active || g_sel_valid) && g_prev_rgb) {
            RECT sel;
            HPEN pen;
            HPEN old_pen;
            HBRUSH old_brush;

            preview_sel_rect(&sel);
            pen = CreatePen(PS_DOT, 1, RGB(220, 0, 0));
            old_pen = (HPEN)SelectObject(mem, pen);
            old_brush = (HBRUSH)SelectObject(mem, GetStockObject(NULL_BRUSH));
            Rectangle(mem, sel.left, sel.top, sel.right, sel.bottom);
            SelectObject(mem, old_brush);
            SelectObject(mem, old_pen);
            DeleteObject(pen);
        }

        BitBlt(hdc, ps.rcPaint.left, ps.rcPaint.top,
               ps.rcPaint.right - ps.rcPaint.left,
               ps.rcPaint.bottom - ps.rcPaint.top,
               mem, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);

        SelectObject(mem, old_bmp);
        DeleteObject(mem_bmp);
        DeleteDC(mem);

        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;

    case WM_LBUTTONDOWN: {
        RECT dest;
        POINT pt = { GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) };
        int hit;
        int can_move;
        double mx, my;

        SetFocus(hwnd);
        preview_dest(hwnd, &dest);
        if (!g_prev_rgb || !PtInRect(&dest, pt)) {
            return 0;
        }

        point_to_mm(pt, &mx, &my);
        hit = sel_hit_test(pt);
        can_move = sel_can_move();
        memcpy(g_drag_mm, g_area_mm, sizeof(g_drag_mm));
        g_drag_anchor_mm[0] = mx;
        g_drag_anchor_mm[1] = my;
        g_drag_edges = hit;

        if (hit != SEL_HIT_NONE && hit != SEL_HIT_INSIDE && !lock_size()) {
            g_drag_mode = 3;              /* resize */
        } else if (hit == SEL_HIT_INSIDE && can_move) {
            g_drag_mode = 2;              /* move */
        } else if (hit != SEL_HIT_NONE && lock_size() && can_move) {
            g_drag_mode = 2;              /* move by grabbing an edge */
        } else if (lock_size()) {
            double a[4];
            a[0] = mx - g_area_mm[2] / 2.0;
            a[1] = my - g_area_mm[3] / 2.0;
            a[2] = g_area_mm[2];
            a[3] = g_area_mm[3];
            clamp_area(a);
            memcpy(g_drag_mm, a, sizeof(g_drag_mm));
            memcpy(g_area_mm, a, sizeof(g_area_mm));
            g_drag_mode = 2;              /* move the fixed-size rectangle */
        } else {
            g_drag_mode = 1;              /* new rectangle */
            g_drag_mm[0] = mx;
            g_drag_mm[1] = my;
            g_drag_mm[2] = 0.0;
            g_drag_mm[3] = 0.0;
        }

        g_sel_valid = 1;
        g_sel_active = 1;
        SetCapture(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_MOUSEMOVE:
        if (g_sel_active) {
            POINT pt = { GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) };
            drag_update(pt);
        }
        return 0;

    case WM_LBUTTONUP:
        if (g_sel_active) {
            POINT pt = { GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) };

            drag_update(pt);
            g_sel_active = 0;
            ReleaseCapture();
            sync_area_fields();
            update_area_status();
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;

    case WM_KEYDOWN: {
        double step;
        double a[4];
        int dpi = current_dpi();

        if (!g_sel_valid) {
            return 0;
        }
        step = unit_mm(current_unit(), dpi) *
               ((GetKeyState(VK_SHIFT) & 0x8000) ? 10.0 : 1.0);
        memcpy(a, g_area_mm, sizeof(a));

        if (wparam == VK_ESCAPE) {
            g_sel_valid = 0;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (wparam == VK_RETURN) {
            apply_area_text();
            return 0;
        }
        if (wparam == VK_HOME) {
            a[0] = 0.0;
            a[1] = 0.0;
        } else if (wparam == VK_LEFT) {
            a[0] -= step;
        } else if (wparam == VK_RIGHT) {
            a[0] += step;
        } else if (wparam == VK_UP) {
            a[1] -= step;
        } else if (wparam == VK_DOWN) {
            a[1] += step;
        } else {
            return 0;
        }

        clamp_area(a);
        set_area_mm(a);
        return 0;
    }

    case WM_SETCURSOR: {
        POINT pt;
        int hit;
        int can_move;

        GetCursorPos(&pt);
        ScreenToClient(hwnd, &pt);
        hit = sel_hit_test(pt);
        can_move = sel_can_move();

        if (hit == SEL_HIT_INSIDE && can_move) {
            SetCursor(LoadCursorA(NULL, IDC_SIZEALL));
        } else if (hit != SEL_HIT_NONE && hit != SEL_HIT_INSIDE &&
                   !lock_size()) {
            if ((hit & (SEL_HIT_LEFT | SEL_HIT_RIGHT)) &&
                (hit & (SEL_HIT_TOP | SEL_HIT_BOTTOM))) {
                int nwse = ((hit & SEL_HIT_LEFT) && (hit & SEL_HIT_TOP)) ||
                           ((hit & SEL_HIT_RIGHT) && (hit & SEL_HIT_BOTTOM));
                SetCursor(LoadCursorA(NULL, nwse ? IDC_SIZENWSE
                                                 : IDC_SIZENESW));
            } else if (hit & (SEL_HIT_LEFT | SEL_HIT_RIGHT)) {
                SetCursor(LoadCursorA(NULL, IDC_SIZEWE));
            } else {
                SetCursor(LoadCursorA(NULL, IDC_SIZENS));
            }
        } else if (hit != SEL_HIT_NONE && lock_size() && can_move) {
            SetCursor(LoadCursorA(NULL, IDC_SIZEALL));
        } else {
            SetCursor(LoadCursorA(NULL, IDC_CROSS));
        }
        return TRUE;
    }

    default:
        return DefWindowProcA(hwnd, msg, wparam, lparam);
    }
}

static void make_default_output(char *buf, int size);
static void refresh_color_list(void);
static void load_gui_settings(void);
static void layout_controls(HWND hwnd);

static void create_controls(void)
{
    char out_path[MAX_PATH + 32];

    make_control("STATIC", "DPI:", SS_LEFT, 12, 16, 70, 20, 0);
    g_dpi = make_control("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL,
                         90, 12, 100, 200, IDC_DPI);
    SendMessageA(g_dpi, CB_ADDSTRING, 0, (LPARAM)"75");
    SendMessageA(g_dpi, CB_ADDSTRING, 0, (LPARAM)"150");
    SendMessageA(g_dpi, CB_ADDSTRING, 0, (LPARAM)"300");
    SendMessageA(g_dpi, CB_ADDSTRING, 0, (LPARAM)"600");
    SendMessageA(g_dpi, CB_ADDSTRING, 0, (LPARAM)"1200");
    SendMessageA(g_dpi, CB_SETCURSEL, 2, 0);

    make_control("STATIC", "Mode:", SS_LEFT, 210, 16, 50, 20, 0);
    g_mode = make_control("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL,
                          270, 12, 110, 200, IDC_MODE);
    SendMessageA(g_mode, CB_ADDSTRING, 0, (LPARAM)"color");
    SendMessageA(g_mode, CB_ADDSTRING, 0, (LPARAM)"gray");
    SendMessageA(g_mode, CB_ADDSTRING, 0, (LPARAM)"lineart");
    SendMessageA(g_mode, CB_SETCURSEL, 0, 0);

    make_control("STATIC", "Area:", SS_LEFT, 390, 16, 40, 20, 0);
    g_area = make_control("EDIT", "0,0,216,297",
                          ES_AUTOHSCROLL | WS_BORDER,
                          432, 13, g_area_w, 24, IDC_AREA);
    install_edit_subclass(g_area, &g_area_old_proc);
    g_area_split = CreateWindowExA(0, "HpSplitter", "",
                                   WS_CHILD | WS_VISIBLE,
                                   620, 13, SPLIT_W, 24, g_hwnd,
                                   (HMENU)(INT_PTR)IDC_AREASPLIT,
                                   GetModuleHandleA(NULL), NULL);
    g_lbl_x = make_control("STATIC", "X:", SS_LEFT, 558, 16, 16, 20, 0);
    g_x = make_control("EDIT", "0.0", ES_AUTOHSCROLL | WS_BORDER,
                       574, 13, 54, 24, IDC_X);
    install_edit_subclass(g_x, &g_x_old_proc);
    g_lbl_y = make_control("STATIC", "Y:", SS_LEFT, 632, 16, 16, 20, 0);
    g_y = make_control("EDIT", "0.0", ES_AUTOHSCROLL | WS_BORDER,
                       648, 13, 54, 24, IDC_Y);
    install_edit_subclass(g_y, &g_y_old_proc);
    g_apply = make_control("BUTTON", "Apply", BS_PUSHBUTTON,
                           708, 13, 52, 24, IDC_AREAAPPLY);
    g_lock = make_control("BUTTON", "Lock size", BS_AUTOCHECKBOX,
                          766, 13, 90, 24, IDC_LOCKSIZE);
    g_preset = make_control("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL,
                            864, 12, 130, 220, IDC_PRESET);
    SendMessageA(g_preset, CB_ADDSTRING, 0, (LPARAM)"Custom");
    SendMessageA(g_preset, CB_ADDSTRING, 0, (LPARAM)"20x20 mm");
    SendMessageA(g_preset, CB_ADDSTRING, 0, (LPARAM)"50x50 mm");
    SendMessageA(g_preset, CB_ADDSTRING, 0, (LPARAM)"100x150 mm");
    SendMessageA(g_preset, CB_ADDSTRING, 0, (LPARAM)"A4");
    SendMessageA(g_preset, CB_SETCURSEL, 0, 0);
    g_next = make_control("BUTTON", "Next patch", BS_PUSHBUTTON,
                          1002, 13, 104, 24, IDC_NEXTPATCH);

    make_control("STATIC", "Profile:", SS_LEFT, 12, 52, 70, 20, 0);
    g_profile = make_control("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL,
                             90, 49, 180, 200, IDC_PROFILE);
    SendMessageA(g_profile, CB_ADDSTRING, 0, (LPARAM)"Custom");
    SendMessageA(g_profile, CB_ADDSTRING, 0, (LPARAM)"A4 document");
    SendMessageA(g_profile, CB_ADDSTRING, 0, (LPARAM)"Photo 10x15");
    SendMessageA(g_profile, CB_ADDSTRING, 0, (LPARAM)"Preview");
    SendMessageA(g_profile, CB_SETCURSEL, 1, 0);

    make_control("STATIC", "Output:", SS_LEFT, 290, 52, 55, 20, 0);
    make_default_output(out_path, sizeof(out_path));
    g_output = make_control("EDIT", out_path,
                            ES_AUTOHSCROLL | WS_BORDER,
                            350, 49, g_out_w, 24, IDC_OUTPUT);
    install_edit_subclass(g_output, &g_output_old_proc);
    g_out_split = CreateWindowExA(0, "HpSplitter", "",
                                  WS_CHILD | WS_VISIBLE,
                                  776, 49, SPLIT_W, 24, g_hwnd,
                                  (HMENU)(INT_PTR)IDC_OUTSPLIT,
                                  GetModuleHandleA(NULL), NULL);
    g_browse = make_control("BUTTON", "Browse...", BS_PUSHBUTTON,
                            610, 48, 90, 26, IDC_BROWSE);

    g_lbl_format = make_control("STATIC", "Format:", SS_LEFT, 710, 52, 52, 20, 0);
    g_format = make_control("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL,
                            760, 49, 90, 200, IDC_FORMAT);
    SendMessageA(g_format, CB_ADDSTRING, 0, (LPARAM)"PNG");
    SendMessageA(g_format, CB_ADDSTRING, 0, (LPARAM)"JPEG");
    SendMessageA(g_format, CB_ADDSTRING, 0, (LPARAM)"PPM");
    SendMessageA(g_format, CB_SETCURSEL, 0, 0);

    make_control("BUTTON", "Smoke", BS_PUSHBUTTON,
                 12, 86, 70, 30, IDC_SMOKE);
    g_btn_preview = make_control("BUTTON", "Preview 75 dpi", BS_PUSHBUTTON,
                                 90, 86, 120, 30, IDC_PREVIEW);
    g_btn_scan = make_control("BUTTON", "Scan", BS_DEFPUSHBUTTON,
                              220, 86, 90, 30, IDC_SCAN);
    g_btn_cancel = make_control("BUTTON", "Cancel", BS_PUSHBUTTON,
                                320, 86, 90, 30, IDC_CANCEL);
    make_control("BUTTON", "Open in GIMP", BS_PUSHBUTTON,
                 420, 86, 120, 30, IDC_GIMP);
    make_control("BUTTON", "Open folder", BS_PUSHBUTTON,
                 550, 86, 120, 30, IDC_FOLDER);
    g_sharpen = make_control("BUTTON", "Sharpen", BS_AUTOCHECKBOX,
                             680, 88, 80, 24, IDC_SHARPEN);
    g_sharpamt = make_control("EDIT", "50", ES_NUMBER | WS_BORDER,
                              765, 88, 45, 24, IDC_SHARPAMT);
    make_control("STATIC", "Gamma:", SS_LEFT, 816, 88, 56, 20, 0);
    g_gamma_edit = make_control("EDIT", "0", ES_AUTOHSCROLL | WS_BORDER,
                                874, 88, 56, 24, IDC_GAMMA);
    make_control("STATIC", "Color:", SS_LEFT, 820, 124, 45, 20, 0);
    g_color = make_control("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL,
                           868, 120, 170, 260, IDC_COLOR);
    g_icc_browse = make_control("BUTTON", "...", BS_PUSHBUTTON,
                                1044, 120, 40, 24, IDC_ICCBROWSE);
#ifndef HP5400_HAVE_LCMS2
    EnableWindow(g_icc_browse, FALSE);
#endif
    make_control("BUTTON", "Reset", BS_PUSHBUTTON,
                 1000, 86, 90, 30, IDC_RESET);
    EnableWindow(g_btn_cancel, FALSE);

    g_status = make_control("STATIC", "Ready", SS_LEFT,
                            12, 124, 420, 20, IDC_STATUS);

    make_control("BUTTON", "Full page", BS_PUSHBUTTON,
                 450, 120, 100, 24, IDC_FULLPAGE);
    make_control("BUTTON", "Clear", BS_PUSHBUTTON,
                 560, 120, 90, 24, IDC_CLEAR);
    make_control("STATIC", "Units:", SS_LEFT, 680, 124, 50, 20, 0);
    g_units = make_control("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL,
                           735, 120, 80, 160, IDC_UNITS);
    SendMessageA(g_units, CB_ADDSTRING, 0, (LPARAM)"mm");
    SendMessageA(g_units, CB_ADDSTRING, 0, (LPARAM)"cm");
    SendMessageA(g_units, CB_ADDSTRING, 0, (LPARAM)"in");
    SendMessageA(g_units, CB_ADDSTRING, 0, (LPARAM)"px");
    SendMessageA(g_units, CB_SETCURSEL, 0, 0);

    g_log = make_control("EDIT", "",
                         ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL |
                             ES_READONLY | WS_BORDER,
                         12, 150, 420, 580, IDC_LOG);

    g_preview = CreateWindowExA(
        WS_EX_CLIENTEDGE, "HpPreview", "",
        WS_CHILD | WS_VISIBLE,
        450, 150, 650, 580, g_hwnd, NULL, GetModuleHandleA(NULL), NULL);
    if (g_preview && g_font) {
        SendMessageA(g_preview, WM_SETFONT, (WPARAM)g_font, TRUE);
    }

    refresh_color_list();
    load_gui_settings();

    append_log("hp5400scan GUI ready\r\n");
}

static void append_log_new(void)
{
    FILE *f;
    char buf[4096];
    size_t got;
    long len;

    if (!g_log_path[0]) {
        return;
    }

    f = fopen(g_log_path, "rb");
    if (!f) {
        return;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return;
    }
    len = ftell(f);
    if (len < 0 || (DWORD)len <= g_log_offset) {
        fclose(f);
        return;
    }
    if (fseek(f, (long)g_log_offset, SEEK_SET) != 0) {
        fclose(f);
        return;
    }
    while ((got = fread(buf, 1, sizeof(buf) - 1, f)) > 0) {
        buf[got] = '\0';
        append_log(buf);
        g_log_offset += (DWORD)got;
    }
    fclose(f);
}

static void make_default_output(char *buf, int size)
{
    SYSTEMTIME st;
    char dir[MAX_PATH + 32];
    int room;

    if (size < 96) {
        if (size > 0) {
            buf[0] = '\0';
        }
        return;
    }

    GetLocalTime(&st);
    snprintf(dir, sizeof(dir), "%s\\scans", g_exe_dir);
    CreateDirectoryA(dir, NULL);

    /* Reserve room for "\scan_YYYYMMDD_HHMMSS.png" (worst-case digits). */
    room = size - 56;
    snprintf(buf, size, "%.*s\\scan_%04d%02d%02d_%02d%02d%02d.png",
             room, dir, st.wYear, st.wMonth, st.wDay,
             st.wHour, st.wMinute, st.wSecond);
}

static DWORD WINAPI wait_thread(LPVOID param)
{
    DWORD exit_code = 0;
    (void)param;

    WaitForSingleObject(g_process, INFINITE);
    GetExitCodeProcess(g_process, &exit_code);
    CloseHandle(g_process);
    g_process = NULL;
    PostMessageA(g_hwnd, WM_APP_DONE, (WPARAM)exit_code, 0);
    return 0;
}

static void force_extension(char *path, int size, const char *ext)
{
    char *slash = strrchr(path, '\\');
    char *slash2 = strrchr(path, '/');
    char *dot;
    size_t base;

    if (slash2 > slash) {
        slash = slash2;
    }
    dot = strrchr(path, '.');
    if (dot && (!slash || dot > slash)) {
        *dot = '\0';
    }
    base = strlen(path);
    if (base + strlen(ext) + 1 < (size_t)size) {
        strcat(path, ext);
    }
}

static void make_preview_path(char *buf, size_t size)
{
    char tmp[MAX_PATH];
    DWORD len;

    len = GetTempPathA((DWORD)sizeof(tmp), tmp);
    if (len == 0 || len >= (DWORD)sizeof(tmp)) {
        snprintf(buf, size, "%s\\hp5400scan-preview.ppm", g_exe_dir);
        return;
    }
    /* GetTempPathA returns a trailing backslash. A fixed name keeps %TEMP%
     * clean: the file is deleted before every preview run. */
    snprintf(buf, size, "%shp5400scan-preview.ppm", tmp);
}

#ifdef HP5400_HAVE_LCMS2
#define GUI_ICC_AVAILABLE 1
#else
#define GUI_ICC_AVAILABLE 0
#endif

static void gui_ini_path(char *buf, size_t size)
{
    snprintf(buf, size, "%s\\hp5400gui.ini", g_exe_dir);
}

static void save_gui_settings(void)
{
    char path[MAX_PATH + 32];
    FILE *f;

    gui_ini_path(path, sizeof(path));
    f = fopen(path, "w");
    if (!f) {
        return;
    }
    fprintf(f, "[color]\n");
    fprintf(f, "mode=%s\n",
            g_color_mode == 1 ? "raw" :
            (g_color_mode == 2 ? "icc" : "builtin"));
    if (g_icc_path[0]) {
        fprintf(f, "icc=%s\n", g_icc_path);
    }
    if (g_gamma_edit) {
        char text[32];
        double gv;
        get_text(g_gamma_edit, text, sizeof(text));
        gv = atof(text);
        if (gv > 0.0) {
            fprintf(f, "gamma=%.3f\n", gv);
        }
    }
    fprintf(f, "[layout]\n");
    fprintf(f, "area_width=%d\n", g_area_w);
    fprintf(f, "output_width=%d\n", g_out_w);
    fclose(f);
}

static void refresh_color_list(void)
{
    WIN32_FIND_DATAA fd;
    HANDLE find;
    char pattern[MAX_PATH + 32];

    if (!g_color) {
        return;
    }
    g_icc_count = 0;
    SendMessageA(g_color, CB_RESETCONTENT, 0, 0);
    SendMessageA(g_color, CB_ADDSTRING, 0, (LPARAM)"Built-in curves");
    SendMessageA(g_color, CB_ADDSTRING, 0, (LPARAM)"No correction (raw)");

#if GUI_ICC_AVAILABLE
    snprintf(pattern, sizeof(pattern), "%s\\*.icc", g_exe_dir);
    find = FindFirstFileA(pattern, &fd);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
                g_icc_count >= MAX_ICC_PROFILES) {
                continue;
            }
            snprintf(g_icc_paths[g_icc_count], ICC_PATH_MAX, "%s\\%s",
                     g_exe_dir, fd.cFileName);
            SendMessageA(g_color, CB_ADDSTRING, 0, (LPARAM)fd.cFileName);
            ++g_icc_count;
        } while (FindNextFileA(find, &fd));
        FindClose(find);
    }
#else
    (void)pattern;
    (void)find;
    (void)fd;
#endif
}

static const char *gui_base_name(const char *path)
{
    const char *slash = strrchr(path, '\\');
    const char *slash2 = strrchr(path, '/');
    if (slash2 > slash) {
        slash = slash2;
    }
    return slash ? slash + 1 : path;
}

static void select_color_mode(int mode, const char *path)
{
    char log[360];
    int index = 0;

    if (mode == 2 && (!GUI_ICC_AVAILABLE || !path || !*path)) {
        mode = 0;
    }

    if (mode == 2) {
        int found = -1;
        for (int i = 0; i < g_icc_count; ++i) {
            if (_stricmp(g_icc_paths[i], path) == 0) {
                found = i;
                break;
            }
        }
        if (found < 0 && g_icc_count < MAX_ICC_PROFILES) {
            snprintf(g_icc_paths[g_icc_count], ICC_PATH_MAX, "%s", path);
            SendMessageA(g_color, CB_ADDSTRING, 0, (LPARAM)gui_base_name(path));
            found = g_icc_count;
            ++g_icc_count;
        }
        if (found < 0) {
            mode = 0;
        } else {
            snprintf(g_icc_path, ICC_PATH_MAX, "%s", path);
            index = 2 + found;
        }
    }

    if (mode != 2) {
        index = (mode == 1) ? 1 : 0;
        g_icc_path[0] = '\0';
    }
    g_color_mode = mode;
    if (g_color) {
        SendMessageA(g_color, CB_SETCURSEL, (WPARAM)index, 0);
    }
    if (g_gamma_edit) {
        EnableWindow(g_gamma_edit, mode == 0);
    }

    if (mode == 1) {
        snprintf(log, sizeof(log), "[COLOR] no correction (raw)\r\n");
    } else if (mode == 2) {
        snprintf(log, sizeof(log), "[COLOR] ICC: %s\r\n", gui_base_name(path));
    } else {
        snprintf(log, sizeof(log), "[COLOR] built-in curves\r\n");
    }
    append_log(log);
    save_gui_settings();
}

static void browse_icc(void)
{
    OPENFILENAMEA ofn;
    char file[ICC_PATH_MAX] = "";
    static const char filter[] =
        "ICC profiles\0*.icc\0All files\0*.*\0";

    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof(file);
    ofn.lpstrDefExt = "icc";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;

    if (GetOpenFileNameA(&ofn)) {
        select_color_mode(2, file);
    }
}

static void load_gui_settings(void)
{
    char path[MAX_PATH + 32];
    char line[1024];
    char mode[32] = "";
    char icc[ICC_PATH_MAX] = "";
    char gamma[32] = "";
    FILE *f;

    gui_ini_path(path, sizeof(path));
    f = fopen(path, "r");
    if (!f) {
        select_color_mode(0, NULL);
        return;
    }

    while (fgets(line, sizeof(line), f)) {
        char *nl = strchr(line, '\n');
        if (nl) {
            *nl = '\0';
        }
        if (strncmp(line, "mode=", 5) == 0) {
            snprintf(mode, sizeof(mode), "%.*s", (int)sizeof(mode) - 1, line + 5);
        } else if (strncmp(line, "icc=", 4) == 0) {
            snprintf(icc, sizeof(icc), "%.*s", (int)sizeof(icc) - 1, line + 4);
        } else if (strncmp(line, "gamma=", 6) == 0) {
            snprintf(gamma, sizeof(gamma), "%.*s", (int)sizeof(gamma) - 1,
                     line + 6);
        } else if (strncmp(line, "area_width=", 11) == 0) {
            g_area_w = atoi(line + 11);
        } else if (strncmp(line, "output_width=", 13) == 0) {
            g_out_w = atoi(line + 13);
        }
    }
    fclose(f);

    if (gamma[0] && g_gamma_edit) {
        SetWindowTextA(g_gamma_edit, gamma);
    }

    if (strcmp(mode, "raw") == 0) {
        select_color_mode(1, NULL);
    } else if (strcmp(mode, "icc") == 0 && icc[0] &&
               file_exists(icc) && GUI_ICC_AVAILABLE) {
        select_color_mode(2, icc);
    } else {
        if (strcmp(mode, "icc") == 0) {
            append_log("[COLOR] profile missing or ICC support disabled; "
                       "using built-in curves\r\n");
        }
        select_color_mode(0, NULL);
    }

    layout_controls(g_hwnd);
}


static void start_scan(int kind)
{
    char dpi[32];
    char area[128];
    char output[MAX_PATH + 32];
    char cmd[2048];
    char mode[32];
    const char *modes[] = { "color", "gray", "lineart" };
    int mode_index;
    SECURITY_ATTRIBUTES sa;
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    HANDLE log_file;
    HANDLE thread;

    if (InterlockedCompareExchange(&g_busy, 1, 0) != 0) {
        return;
    }

    get_text(g_dpi, dpi, sizeof(dpi));
    get_text(g_area, area, sizeof(area));
    get_text(g_output, output, sizeof(output));
    mode_index = (int)SendMessageA(g_mode, CB_GETCURSEL, 0, 0);
    if (mode_index < 0 || mode_index > 2) {
        mode_index = 0;
    }
    snprintf(mode, sizeof(mode), "%s", modes[mode_index]);

    if (kind == 1) {
        /* Preview must never write to the user's output file: a 75 dpi
         * preview would silently replace a full scan or a patch image. */
        make_preview_path(g_preview_path, sizeof(g_preview_path));
        DeleteFileA(g_preview_path);
        snprintf(output, sizeof(output), "%s", g_preview_path);
        append_log("[PREVIEW] temporary image: ");
        append_log(output);
        append_log("\r\n");
    }

    if (kind == 0 && output[0] != '\0') {
        static const char *exts[] = { ".png", ".jpg", ".ppm" };
        int fmt = (int)SendMessageA(g_format, CB_GETCURSEL, 0, 0);
        if (fmt < 0 || fmt > 2) {
            fmt = 0;
        }
        force_extension(output, sizeof(output), exts[fmt]);
        SetWindowTextA(g_output, output);
    }

    if (kind == 0 && output[0] == '\0') {
        MessageBoxA(g_hwnd, "Choose an output file first.", "hp5400scan",
                    MB_ICONWARNING);
        InterlockedExchange(&g_busy, 0);
        return;
    }

    if (kind == 0) {
        append_log("[SCAN] output: ");
        append_log(output);
        append_log("\r\n");
    }

    if (kind == 0 && GetFileAttributesA(output) != INVALID_FILE_ATTRIBUTES) {
        char question[MAX_PATH + 160];

        snprintf(question, sizeof(question),
                 "File already exists:\r\n%s\r\n\r\n"
                 "Overwrite it?\r\n\r\n"
                 "Enter or Space = Yes", output);
        append_log("[OVERWRITE] file exists: ");
        append_log(output);
        append_log("\r\n");
        if (MessageBoxA(g_hwnd, question, "hp5400scan",
                        MB_ICONWARNING | MB_YESNO) != IDYES) {
            append_log("[OVERWRITE] declined\r\n");
            set_status("Cancelled");
            InterlockedExchange(&g_busy, 0);
            return;
        }
    }

    if (kind == 0) {
        double check[4];
        if (text_to_area_mm(area, check) != 0) {
            MessageBoxA(g_hwnd, "Area must be x,y,w,h with positive w and h.",
                        "hp5400scan", MB_ICONWARNING);
            InterlockedExchange(&g_busy, 0);
            return;
        }
    }

    g_last_kind = kind;

    if (g_cancel_event) {
        ResetEvent(g_cancel_event);
    }

    SetWindowTextA(g_log, "");
    g_log_offset = 0;

    {
        char sharp[64] = "";
        char color_flags[1024] = "";
        if (SendMessageA(g_sharpen, BM_GETCHECK, 0, 0) == BST_CHECKED) {
            char amount[32];
            int n;
            get_text(g_sharpamt, amount, sizeof(amount));
            n = atoi(amount);
            if (n < 0) n = 0;
            if (n > 200) n = 200;
            snprintf(sharp, sizeof(sharp), " --sharpen %d", n);
        }
        if (g_color_mode == 0) {
            char gtext[32];
            double gv;
            get_text(g_gamma_edit, gtext, sizeof(gtext));
            gv = atof(gtext);
            if (gv > 0.0) {
                if (gv < 0.1 || gv > 3.0) {
                    MessageBoxA(g_hwnd,
                                "Gamma must be between 0.10 and 3.00 "
                                "(0 = built-in curves).",
                                "hp5400scan", MB_ICONWARNING);
                    InterlockedExchange(&g_busy, 0);
                    return;
                }
                snprintf(color_flags, sizeof(color_flags), " --gamma %.3f", gv);
            }
        } else if (g_color_mode == 1) {
            snprintf(color_flags, sizeof(color_flags), " --no-color");
        } else if (g_color_mode == 2 && g_icc_path[0]) {
            snprintf(color_flags, sizeof(color_flags), " --icc \"%s\"",
                     g_icc_path);
        }

        if (kind == 2) {
            snprintf(cmd, sizeof(cmd), "\"%s\" --smoke --verbose", find_exe());
        } else if (kind == 3) {
            snprintf(cmd, sizeof(cmd), "\"%s\" --doctor --verbose", find_exe());
        } else if (kind == 1) {
            snprintf(cmd, sizeof(cmd),
                     "\"%s\" --preview --output \"%s\" --verbose%s%s",
                     find_exe(), output, sharp, color_flags);
        } else {
            snprintf(cmd, sizeof(cmd),
                     "\"%s\" --scan --dpi %s --mode %s --area %s "
                     "--area-unit %s --output \"%s\" --verbose%s%s",
                     find_exe(), dpi, mode, area,
                     unit_name(current_unit()), output, sharp, color_flags);
        }
    }

    append_log(kind == 2 ? "\r\n--- smoke started ---\r\n" :
               (kind == 3 ? "\r\n--- doctor started ---\r\n" :
                            "\r\n--- scan started ---\r\n"));

    snprintf(g_log_path, sizeof(g_log_path), "%s\\hp5400gui.log", g_exe_dir);

    memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    log_file = CreateFileA(g_log_path, GENERIC_WRITE, FILE_SHARE_READ, &sa,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (log_file == INVALID_HANDLE_VALUE) {
        append_log("Cannot create GUI log file\r\n");
        set_busy(0);
        return;
    }

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.hStdOutput = log_file;
    si.hStdError = log_file;
    si.hStdInput = NULL;
    si.wShowWindow = SW_HIDE;

    memset(&pi, 0, sizeof(pi));
    if (!CreateProcessA(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW,
                        NULL, g_exe_dir, &si, &pi)) {
        char msg[320];
        snprintf(msg, sizeof(msg),
                 "Cannot start hp5400scan.exe (error %lu).\r\n"
                 "Make sure hp5400scan.exe is next to hp5400gui.exe.",
                 (unsigned long)GetLastError());
        append_log(msg);
        MessageBoxA(g_hwnd, msg, "hp5400scan", MB_ICONERROR);
        CloseHandle(log_file);
        set_busy(0);
        return;
    }

    CloseHandle(log_file);
    CloseHandle(pi.hThread);

    g_process = pi.hProcess;
    thread = CreateThread(NULL, 0, wait_thread, NULL, 0, NULL);
    if (thread) {
        CloseHandle(thread);
    }

    set_busy(1);
    set_status(kind == 2 ? "Smoke test..." :
               (kind == 3 ? "Checking scanner..." :
                (kind == 1 ? "Previewing..." : "Scanning...")));
}

static void apply_profile(int index)
{
    const char *dpi = NULL;
    const char *mode = NULL;
    double area_mm[4] = { 0.0, 0.0, PAGE_W_MM, PAGE_H_MM };
    int have_area = 0;
    int pos;

    switch (index) {
    case 1: /* A4 document */
        dpi = "300";
        mode = "color";
        area_mm[2] = 216.0;
        area_mm[3] = 297.0;
        have_area = 1;
        break;
    case 2: /* Photo 10x15 */
        dpi = "600";
        mode = "color";
        area_mm[2] = 100.0;
        area_mm[3] = 150.0;
        have_area = 1;
        break;
    case 3: /* Preview */
        dpi = "75";
        mode = "color";
        area_mm[2] = 216.0;
        area_mm[3] = 297.0;
        have_area = 1;
        break;
    default:
        return;
    }

    if (dpi) {
        pos = (int)SendMessageA(g_dpi, CB_FINDSTRINGEXACT, (WPARAM)-1,
                                (LPARAM)dpi);
        if (pos >= 0) {
            SendMessageA(g_dpi, CB_SETCURSEL, (WPARAM)pos, 0);
        }
    }
    if (mode) {
        pos = (int)SendMessageA(g_mode, CB_FINDSTRINGEXACT, (WPARAM)-1,
                                (LPARAM)mode);
        if (pos >= 0) {
            SendMessageA(g_mode, CB_SETCURSEL, (WPARAM)pos, 0);
        }
    }
    if (have_area) {
        set_area_mm(area_mm);
    }
}

static void choose_output(void)
{
    char file[MAX_PATH];
    OPENFILENAMEA ofn;
    static const char filter[] =
        "PNG image\0*.png\0PPM image\0*.ppm\0All files\0*.*\0";

    get_text(g_output, file, sizeof(file));
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof(file);
    ofn.lpstrDefExt = "png";
    ofn.Flags = OFN_PATHMUSTEXIST;

    if (GetSaveFileNameA(&ofn)) {
        SetWindowTextA(g_output, file);
        append_log("[BROWSE] output: ");
        append_log(file);
        append_log("\r\n");
        /* Save = choose the name and start scanning right away. */
        start_scan(0);
    }
}

static void open_output(int with_gimp)
{
    char output[MAX_PATH];
    char dir[MAX_PATH];
    const char *gimp = "C:\\Program Files\\GIMP 2\\bin\\gimp-2.10.exe";

    get_text(g_output, output, sizeof(output));
    if (!file_exists(output)) {
        MessageBoxA(g_hwnd, "Output file does not exist yet.", "hp5400scan",
                    MB_ICONINFORMATION);
        return;
    }

    if (with_gimp) {
        if (!file_exists(gimp)) {
            MessageBoxA(g_hwnd, "GIMP 2.10 not found.", "hp5400scan",
                        MB_ICONWARNING);
            return;
        }
        ShellExecuteA(g_hwnd, "open", gimp, output, NULL, SW_SHOWNORMAL);
    } else {
        split_dir(output, dir, sizeof(dir));
        ShellExecuteA(g_hwnd, "open", dir, NULL, NULL, SW_SHOWNORMAL);
    }
}

static void open_install_guide(void)
{
    char path[MAX_PATH + 32];

    snprintf(path, sizeof(path), "%s\\docs\\install.md", g_exe_dir);
    if (file_exists(path)) {
        ShellExecuteA(g_hwnd, "open", path, NULL, NULL, SW_SHOWNORMAL);
        return;
    }

    snprintf(path, sizeof(path), "%s\\docs", g_exe_dir);
    if (file_exists(path)) {
        ShellExecuteA(g_hwnd, "open", path, NULL, NULL, SW_SHOWNORMAL);
        return;
    }

    MessageBoxA(g_hwnd,
                "docs\\install.md was not found next to hp5400gui.exe.\n"
                "See README.md or the project page for installation steps.",
                "hp5400scan", MB_ICONINFORMATION);
}

static void show_not_ready_help(void)
{
    if (MessageBoxA(g_hwnd,
                    "The scanner is not ready.\n\n"
                    "The log below shows what Windows/libusb reported.\n"
                    "Typical fix: bind the scanner to WinUSB with Zadig.\n\n"
                    "Open docs\\install.md now?",
                    "hp5400scan", MB_ICONWARNING | MB_YESNO) == IDYES) {
        open_install_guide();
    }
}

static void layout_controls(HWND hwnd)
{
    RECT rc;
    int width;
    int height;
    int top = 150;
    int margin = 12;
    int log_width = 420;
    int right;
    int cluster_w;
    int cx;
    int area_x = 432;
    int area_w;
    int area_max;
    int fx;
    int flx;
    int bx;
    int out_x = 350;
    int out_w;
    int out_max;

    GetClientRect(hwnd, &rc);
    width = rc.right - rc.left;
    height = rc.bottom - rc.top;
    if (width <= 0 || height <= 0) {
        return;
    }
    right = width - margin;

    /* Row 1: the X/Y/Apply/Lock/preset/Next cluster follows the Area field
     * (left-packed), so the whole row stays one visual group with free space
     * to the right instead of being pushed to the window edge. */
    cluster_w = 16 + 8 + 54 + 8 + 16 + 8 + 54 + 8 + 52 + 8 + 90 + 8 + 130 +
                8 + 104;
    area_max = right - cluster_w - 8 - SPLIT_W - 4 - area_x;
    if (area_max < AREA_W_MIN) {
        area_max = AREA_W_MIN;
    }
    area_w = g_area_w;
    if (area_w < AREA_W_MIN) {
        area_w = AREA_W_MIN;
    }
    if (area_w > AREA_W_MAX) {
        area_w = AREA_W_MAX;
    }
    if (area_w > area_max) {
        area_w = area_max;
    }
    if (g_area) {
        MoveWindow(g_area, area_x, 13, area_w, 24, TRUE);
    }
    if (g_area_split) {
        MoveWindow(g_area_split, area_x + area_w + 4, 13, SPLIT_W, 24, TRUE);
    }
    cx = area_x + area_w + 4 + SPLIT_W + 8;
    if (g_lbl_x) {
        MoveWindow(g_lbl_x, cx, 16, 16, 20, TRUE);
    }
    cx += 16 + 8;
    if (g_x) {
        MoveWindow(g_x, cx, 13, 54, 24, TRUE);
    }
    cx += 54 + 8;
    if (g_lbl_y) {
        MoveWindow(g_lbl_y, cx, 16, 16, 20, TRUE);
    }
    cx += 16 + 8;
    if (g_y) {
        MoveWindow(g_y, cx, 13, 54, 24, TRUE);
    }
    cx += 54 + 8;
    if (g_apply) {
        MoveWindow(g_apply, cx, 13, 52, 24, TRUE);
    }
    cx += 52 + 8;
    if (g_lock) {
        MoveWindow(g_lock, cx, 13, 90, 24, TRUE);
    }
    cx += 90 + 8;
    if (g_preset) {
        MoveWindow(g_preset, cx, 12, 130, 220, TRUE);
    }
    cx += 130 + 8;
    if (g_next) {
        MoveWindow(g_next, cx, 13, 104, 24, TRUE);
    }

    /* Row 2: Browse/Format follow the Output field for the same reason. */
    out_max = right - (90 + 8 + 52 + 8 + 90) - 8 - SPLIT_W - 4 - out_x;
    if (out_max < OUT_W_MIN) {
        out_max = OUT_W_MIN;
    }
    out_w = g_out_w;
    if (out_w < OUT_W_MIN) {
        out_w = OUT_W_MIN;
    }
    if (out_w > out_max) {
        out_w = out_max;
    }
    if (g_output) {
        MoveWindow(g_output, out_x, 49, out_w, 24, TRUE);
    }
    if (g_out_split) {
        MoveWindow(g_out_split, out_x + out_w + 4, 49, SPLIT_W, 24, TRUE);
    }
    bx = out_x + out_w + 4 + SPLIT_W + 8;
    flx = bx + 90 + 8;
    fx = flx + 52 + 8;
    if (g_browse) {
        MoveWindow(g_browse, bx, 48, 90, 26, TRUE);
    }
    if (g_lbl_format) {
        MoveWindow(g_lbl_format, flx, 52, 52, 20, TRUE);
    }
    if (g_format) {
        MoveWindow(g_format, fx, 49, 90, 200, TRUE);
    }

    if (g_log) {
        MoveWindow(g_log, margin, top, log_width,
                   height - top - margin, TRUE);
    }
    if (g_preview) {
        int preview_x = margin + log_width + 18;
        MoveWindow(g_preview, preview_x, top,
                   width - preview_x - margin,
                   height - top - margin, TRUE);
    }
}

static int text_fit_width(HWND ctl)
{
    char text[ICC_PATH_MAX];
    HDC dc;
    HFONT old;
    SIZE sz;
    int n;

    get_text(ctl, text, sizeof(text));
    n = (int)strlen(text);
    if (n <= 0) {
        return 0;
    }
    dc = GetDC(ctl);
    if (!dc) {
        return 0;
    }
    old = (HFONT)SelectObject(dc, g_font ? g_font
                                         : GetStockObject(DEFAULT_GUI_FONT));
    sz.cx = 0;
    sz.cy = 0;
    GetTextExtentPoint32A(dc, text, n, &sz);
    SelectObject(dc, old);
    ReleaseDC(ctl, dc);
    return sz.cx + 12;
}

static void splitter_autofit(int which)
{
    int w;

    if (which == 1) {
        w = text_fit_width(g_area);
        if (w < AREA_W_MIN) {
            w = AREA_W_MIN;
        }
        if (w > AREA_W_MAX) {
            w = AREA_W_MAX;
        }
        g_area_w = w;
    } else {
        w = text_fit_width(g_output);
        if (w < OUT_W_MIN) {
            w = OUT_W_MIN;
        }
        g_out_w = w;
    }
    layout_controls(g_hwnd);
}

static void splitter_set_width(int which, int w)
{
    if (which == 1) {
        if (w < AREA_W_MIN) {
            w = AREA_W_MIN;
        }
        if (w > AREA_W_MAX) {
            w = AREA_W_MAX;
        }
        g_area_w = w;
    } else {
        if (w < OUT_W_MIN) {
            w = OUT_W_MIN;
        }
        g_out_w = w;
    }
    layout_controls(g_hwnd);
}

/* Thin vertical grip between a text field and the controls to its right:
 * drag to resize, double-click to fit the field to its content. */
static LRESULT CALLBACK splitter_proc(HWND hwnd, UINT msg, WPARAM wparam,
                                      LPARAM lparam)
{
    int which = (GetDlgCtrlID(hwnd) == IDC_AREASPLIT) ? 1 : 2;

    switch (msg) {
    case WM_SETCURSOR:
        SetCursor(LoadCursorA(NULL, IDC_SIZEWE));
        return TRUE;

    case WM_LBUTTONDOWN: {
        POINT pt;
        GetCursorPos(&pt);
        g_split_drag = which;
        g_split_x0 = pt.x;
        g_split_w0 = (which == 1) ? g_area_w : g_out_w;
        SetCapture(hwnd);
        return 0;
    }

    case WM_MOUSEMOVE:
        if (g_split_drag == which) {
            POINT pt;
            GetCursorPos(&pt);
            splitter_set_width(which, g_split_w0 + (pt.x - g_split_x0));
        }
        return 0;

    case WM_LBUTTONUP:
        if (g_split_drag == which) {
            g_split_drag = 0;
            ReleaseCapture();
            save_gui_settings();
        }
        return 0;

    case WM_LBUTTONDBLCLK:
        splitter_autofit(which);
        save_gui_settings();
        return 0;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        RECT line;

        GetClientRect(hwnd, &rc);
        FillRect(dc, &rc, GetSysColorBrush(COLOR_BTNFACE));
        line = rc;
        line.left = (rc.right - rc.left) / 2;
        line.right = line.left + 1;
        FillRect(dc, &line, GetSysColorBrush(COLOR_3DSHADOW));
        EndPaint(hwnd, &ps);
        return 0;
    }
    }
    return DefWindowProcA(hwnd, msg, wparam, lparam);
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    switch (msg) {
    case WM_CREATE:
        g_hwnd = hwnd;
        g_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        create_controls();
        g_cancel_event = CreateEventA(NULL, TRUE, FALSE,
                                      "Local\\hp5400scan_cancel");
        SetTimer(hwnd, 1, 500, NULL);
        layout_controls(hwnd);
        return 0;

    case WM_SIZE:
        if (wparam != SIZE_MINIMIZED) {
            layout_controls(hwnd);
            InvalidateRect(g_preview, NULL, TRUE);
        }
        return 0;

    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = (MINMAXINFO *)lparam;
        mmi->ptMinTrackSize.x = 1160;
        mmi->ptMinTrackSize.y = 600;
        return 0;
    }

    case WM_COMMAND:
        if (LOWORD(wparam) == IDC_PROFILE && HIWORD(wparam) == CBN_SELCHANGE) {
            apply_profile((int)SendMessageA(g_profile, CB_GETCURSEL, 0, 0));
            return 0;
        }
        if (LOWORD(wparam) == IDC_DPI && HIWORD(wparam) == CBN_SELCHANGE) {
            char text[128];
            double mm[4];

            /* In px mode the numbers mean output pixels at the new dpi. */
            get_text(g_area, text, sizeof(text));
            if (text_to_area_mm(text, mm) == 0) {
                set_area_mm(mm);
            } else {
                update_area_status();
            }
            return 0;
        }
        if (LOWORD(wparam) == IDC_UNITS && HIWORD(wparam) == CBN_SELCHANGE) {
            char text[128];
            double mm[4];

            /* Numbers stay as typed; only their unit changes. */
            get_text(g_area, text, sizeof(text));
            if (text_to_area_mm(text, mm) == 0) {
                set_area_mm(mm);
            } else {
                InvalidateRect(g_preview, NULL, TRUE);
            }
            return 0;
        }
        if (LOWORD(wparam) == IDC_PRESET && HIWORD(wparam) == CBN_SELCHANGE) {
            static const double sizes[5][2] = {
                { 0.0, 0.0 },
                { 20.0, 20.0 },
                { 50.0, 50.0 },
                { 100.0, 150.0 },
                { PAGE_W_MM, PAGE_H_MM }
            };
            int idx = (int)SendMessageA(g_preset, CB_GETCURSEL, 0, 0);
            if (idx == 0) {
                SetFocus(g_area);
                SendMessageA(g_area, EM_SETSEL, 0, (LPARAM)-1);
                set_status("Custom: enter x,y,w,h and press Apply");
                return 0;
            }
            if (idx > 0 && idx < 5) {
                double a[4];
                memcpy(a, g_area_mm, sizeof(a));
                a[2] = sizes[idx][0];
                a[3] = sizes[idx][1];
                set_area_mm(a);
            }
            return 0;
        }
        if (LOWORD(wparam) == IDC_COLOR && HIWORD(wparam) == CBN_SELCHANGE) {
            int idx = (int)SendMessageA(g_color, CB_GETCURSEL, 0, 0);
            if (idx == 0) {
                select_color_mode(0, NULL);
            } else if (idx == 1) {
                select_color_mode(1, NULL);
            } else if (idx >= 2 && idx - 2 < g_icc_count) {
                select_color_mode(2, g_icc_paths[idx - 2]);
            }
            return 0;
        }
        if (HIWORD(wparam) == EN_CHANGE && !g_sync_edits &&
            (LOWORD(wparam) == IDC_AREA || LOWORD(wparam) == IDC_X ||
             LOWORD(wparam) == IDC_Y)) {
            SendMessageA(g_preset, CB_SETCURSEL, 0, 0);
            return 0;
        }
        if (HIWORD(wparam) == BN_CLICKED) {
            switch (LOWORD(wparam)) {
            case IDC_SMOKE:
                start_scan(2);
                break;
            case IDC_PREVIEW:
                start_scan(1);
                break;
            case IDC_SCAN:
                start_scan(0);
                break;
            case IDC_CANCEL:
                append_log("\r\n[CANCEL] requested\r\n");
                if (g_cancel_event) {
                    if (!SetEvent(g_cancel_event)) {
                        append_log("[CANCEL] SetEvent failed\r\n");
                    }
                } else {
                    append_log("[CANCEL] event handle is NULL\r\n");
                }
                set_status("Cancelling...");
                break;
            case IDC_BROWSE:
                choose_output();
                break;
            case IDC_GIMP:
                open_output(1);
                break;
            case IDC_FOLDER:
                open_output(0);
                break;
            case IDC_FULLPAGE: {
                double a[4] = { 0.0, 0.0, PAGE_W_MM, PAGE_H_MM };
                set_area_mm(a);
                SendMessageA(g_preset, CB_SETCURSEL, 4, 0);
                break;
            }
            case IDC_CLEAR:
                g_sel_active = 0;
                g_sel_valid = 0;
                InvalidateRect(g_preview, NULL, TRUE);
                set_status("Selection cleared");
                break;
            case IDC_AREAAPPLY:
                apply_area_text();
                break;
            case IDC_ICCBROWSE:
                browse_icc();
                break;
            case IDC_LOCKSIZE:
                append_log(SendMessageA(g_lock, BM_GETCHECK, 0, 0) == BST_CHECKED
                               ? "[LOCK] size locked\r\n"
                               : "[LOCK] size unlocked\r\n");
                break;
            case IDC_NEXTPATCH: {
                double a[4];
                memcpy(a, g_area_mm, sizeof(a));
                a[0] += a[2] + PATCH_GAP_MM;
                if (a[0] + a[2] > PAGE_W_MM) {
                    a[0] = 0.0;
                    a[1] += a[3] + PATCH_GAP_MM;
                    if (a[1] + a[3] > PAGE_H_MM) {
                        a[0] = 0.0;
                        a[1] = 0.0;
                    }
                }
                set_area_mm(a);
                {
                    char msg[128];
                    snprintf(msg, sizeof(msg),
                             "[PATCH] x=%.1f, y=%.1f mm\r\n",
                             g_area_mm[0], g_area_mm[1]);
                    append_log(msg);
                }
                break;
            }
            case IDC_RESET: {
                char out_path[MAX_PATH + 32];
                int pos;
                pos = (int)SendMessageA(g_dpi, CB_FINDSTRINGEXACT, (WPARAM)-1,
                                        (LPARAM)"300");
                if (pos >= 0) SendMessageA(g_dpi, CB_SETCURSEL, (WPARAM)pos, 0);
                pos = (int)SendMessageA(g_mode, CB_FINDSTRINGEXACT, (WPARAM)-1,
                                        (LPARAM)"color");
                if (pos >= 0) SendMessageA(g_mode, CB_SETCURSEL, (WPARAM)pos, 0);
                pos = (int)SendMessageA(g_format, CB_FINDSTRINGEXACT, (WPARAM)-1,
                                        (LPARAM)"PNG");
                if (pos >= 0) SendMessageA(g_format, CB_SETCURSEL, (WPARAM)pos, 0);
                SendMessageA(g_profile, CB_SETCURSEL, 1, 0);
                SendMessageA(g_units, CB_SETCURSEL, 0, 0);
                SetWindowTextA(g_gamma_edit, "0");
                select_color_mode(0, NULL);
                SendMessageA(g_preset, CB_SETCURSEL, 0, 0);
                SendMessageA(g_lock, BM_SETCHECK, BST_UNCHECKED, 0);
                {
                    double a[4] = { 0.0, 0.0, PAGE_W_MM, PAGE_H_MM };
                    set_area_mm(a);
                }
                SetWindowTextA(g_sharpamt, "50");
                SendMessageA(g_sharpen, BM_SETCHECK, BST_UNCHECKED, 0);
                make_default_output(out_path, sizeof(out_path));
                SetWindowTextA(g_output, out_path);
                g_area_w = AREA_W_DEF;
                g_out_w = OUT_W_DEF;
                layout_controls(hwnd);
                save_gui_settings();
                append_log("[RESET] settings reset\r\n");
                update_area_status();
                break;
            }
            default:
                break;
            }
        }
        return 0;

    case WM_APP_LOG: {
        char *text = (char *)lparam;
        if (text) {
            append_log(text);
            free(text);
        }
        return 0;
    }

    case WM_TIMER:
        if (wparam == 1) {
            append_log_new();
        }
        return 0;

    case WM_APP_DONE: {
        int code = (int)wparam;
        char msg[128];
        append_log_new();
        set_busy(0);
        if (code == 0 && g_last_kind == 1) {
            if (g_preview_path[0] == '\0' ||
                preview_load(g_preview_path) != 0) {
                append_log("[PREVIEW] cannot load preview image\r\n");
            }
        }
        if (code == 0) {
            if (g_last_kind == 3) {
                set_status("Scanner ready");
                append_log("\r\n--- scanner ready ---\r\n");
            } else if (g_last_kind == 1) {
                set_status("Preview ready — drag a rectangle to select area");
                append_log("\r\n--- done ---\r\n");
            } else {
                set_status("Done");
                append_log("\r\n--- done ---\r\n");
            }
        } else {
            snprintf(msg, sizeof(msg), "Finished with exit code %d\r\n", code);
            set_status("Failed");
            append_log(msg);
            if (g_last_kind == 2 || g_last_kind == 3) {
                show_not_ready_help();
            }
        }
        return 0;
    }

    case WM_APP_STARTUP:
        if (!g_startup_checked) {
            g_startup_checked = 1;
            start_scan(3);
        }
        return 0;

    case WM_CLOSE:
        if (InterlockedCompareExchange(&g_busy, 0, 0) != 0 && g_cancel_event) {
            SetEvent(g_cancel_event);
        }
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        save_gui_settings();
        KillTimer(hwnd, 1);
        preview_free();
        if (g_cancel_event) {
            CloseHandle(g_cancel_event);
            g_cancel_event = NULL;
        }
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProcA(hwnd, msg, wparam, lparam);
    }
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE prev, LPSTR cmdline, int show)
{
    WNDCLASSA wc;
    WNDCLASSA pc;
    HWND hwnd;
    MSG msg;
    INITCOMMONCONTROLSEX icc;
    char module[MAX_PATH];
    char title[160];

    (void)prev;
    (void)cmdline;

    SetProcessDPIAware();

    GetModuleFileNameA(NULL, module, sizeof(module));
    split_dir(module, g_exe_dir, sizeof(g_exe_dir));
    snprintf(g_exe, sizeof(g_exe), "%s\\hp5400scan.exe", g_exe_dir);

    memset(&icc, 0, sizeof(icc));
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = "Hp5400Gui";
    if (!RegisterClassA(&wc)) {
        return 1;
    }

    memset(&pc, 0, sizeof(pc));
    pc.style = CS_DBLCLKS;
    pc.lpfnWndProc = splitter_proc;
    pc.hInstance = instance;
    pc.hCursor = LoadCursorA(NULL, IDC_SIZEWE);
    pc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    pc.lpszClassName = "HpSplitter";
    if (!RegisterClassA(&pc)) {
        return 1;
    }

    memset(&pc, 0, sizeof(pc));
    pc.lpfnWndProc = preview_proc;
    pc.hInstance = instance;
    pc.hCursor = LoadCursorA(NULL, IDC_CROSS);
    pc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    pc.lpszClassName = "HpPreview";
    if (!RegisterClassA(&pc)) {
        return 1;
    }

    snprintf(title, sizeof(title), "hp5400scan %s - HP ScanJet 5470c",
             HP5400SCAN_VERSION);
    hwnd = CreateWindowExA(
        0, "Hp5400Gui", title,
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1280, 820,
        NULL, NULL, instance, NULL);
    if (!hwnd) {
        return 1;
    }

    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);
    PostMessageA(hwnd, WM_APP_STARTUP, 0, 0);

    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return (int)msg.wParam;
}

