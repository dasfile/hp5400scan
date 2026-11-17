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

#define PREVIEW_RULER  32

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
static HWND g_output;
static HWND g_profile;
static HWND g_sharpen;
static HWND g_sharpamt;
static HWND g_nocolor;
static HWND g_format;
static HWND g_units;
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
static DWORD g_log_offset;
static int g_last_kind;
static int g_startup_checked;

static unsigned char *g_prev_rgb;
static int g_prev_w;
static int g_prev_h;
static int g_sel_active;
static int g_sel_valid;
static POINT g_sel_start;
static POINT g_sel_end;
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

static void preview_update_area(void)
{
    RECT dest;
    int x1, y1, x2, y2;
    int px1, py1, px2, py2;
    double mm_w = 216.0;
    double mm_h = 297.0;
    char text[128];

    if (!g_sel_valid || !g_prev_rgb) {
        return;
    }
    preview_dest(g_preview, &dest);
    if (IsRectEmpty(&dest)) {
        return;
    }
    x1 = g_sel_start.x < g_sel_end.x ? g_sel_start.x : g_sel_end.x;
    x2 = g_sel_start.x < g_sel_end.x ? g_sel_end.x : g_sel_start.x;
    y1 = g_sel_start.y < g_sel_end.y ? g_sel_start.y : g_sel_end.y;
    y2 = g_sel_start.y < g_sel_end.y ? g_sel_end.y : g_sel_start.y;

    if (x1 < dest.left) x1 = dest.left;
    if (y1 < dest.top) y1 = dest.top;
    if (x2 > dest.right) x2 = dest.right;
    if (y2 > dest.bottom) y2 = dest.bottom;
    if (x2 - x1 < 2 || y2 - y1 < 2) {
        return;
    }

    px1 = (x1 - dest.left) * g_prev_w / (dest.right - dest.left);
    px2 = (x2 - dest.left) * g_prev_w / (dest.right - dest.left);
    py1 = (y1 - dest.top) * g_prev_h / (dest.bottom - dest.top);
    py2 = (y2 - dest.top) * g_prev_h / (dest.bottom - dest.top);

    snprintf(text, sizeof(text), "%.1f,%.1f,%.1f,%.1f",
             px1 * mm_w / g_prev_w,
             py1 * mm_h / g_prev_h,
             (px2 - px1) * mm_w / g_prev_w,
             (py2 - py1) * mm_h / g_prev_h);
    SetWindowTextA(g_area, text);
    set_status("Area selected from preview");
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

static void selection_rect(POINT a, POINT b, RECT *r)
{
    r->left = a.x < b.x ? a.x : b.x;
    r->right = a.x < b.x ? b.x : a.x;
    r->top = a.y < b.y ? a.y : b.y;
    r->bottom = a.y < b.y ? b.y : a.y;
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

        if (g_sel_active || g_sel_valid) {
            HPEN pen = CreatePen(PS_DOT, 1, RGB(220, 0, 0));
            HPEN old_pen = (HPEN)SelectObject(mem, pen);
            HBRUSH old_brush =
                (HBRUSH)SelectObject(mem, GetStockObject(NULL_BRUSH));
            Rectangle(mem, g_sel_start.x, g_sel_start.y,
                      g_sel_end.x, g_sel_end.y);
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

    case WM_LBUTTONDOWN: {
        RECT dest;
        RECT old_sel;
        int had_old;
        POINT pt = { GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) };
        preview_dest(hwnd, &dest);
        if (g_prev_rgb && PtInRect(&dest, pt)) {
            had_old = (g_sel_active || g_sel_valid);
            if (had_old) {
                selection_rect(g_sel_start, g_sel_end, &old_sel);
            }
            g_sel_active = 1;
            g_sel_valid = 1;
            g_sel_start = pt;
            g_sel_end = pt;
            SetCapture(hwnd);
            if (had_old) {
                InvalidateRect(hwnd, &old_sel, FALSE);
            }
        }
        return 0;
    }

    case WM_MOUSEMOVE:
        if (g_sel_active) {
            RECT old_sel;
            RECT new_sel;
            RECT dirty;
            selection_rect(g_sel_start, g_sel_end, &old_sel);
            g_sel_end.x = GET_X_LPARAM(lparam);
            g_sel_end.y = GET_Y_LPARAM(lparam);
            selection_rect(g_sel_start, g_sel_end, &new_sel);
            UnionRect(&dirty, &old_sel, &new_sel);
            InvalidateRect(hwnd, &dirty, FALSE);
        }
        return 0;

    case WM_LBUTTONUP:
        if (g_sel_active) {
            RECT old_sel;
            RECT new_sel;
            RECT dirty;
            selection_rect(g_sel_start, g_sel_end, &old_sel);
            g_sel_end.x = GET_X_LPARAM(lparam);
            g_sel_end.y = GET_Y_LPARAM(lparam);
            selection_rect(g_sel_start, g_sel_end, &new_sel);
            UnionRect(&dirty, &old_sel, &new_sel);
            g_sel_active = 0;
            ReleaseCapture();
            g_sel_valid = 1;
            preview_update_area();
            InvalidateRect(hwnd, &dirty, FALSE);
        }
        return 0;

    case WM_SETCURSOR:
        SetCursor(LoadCursorA(NULL, IDC_CROSS));
        return TRUE;

    default:
        return DefWindowProcA(hwnd, msg, wparam, lparam);
    }
}

static void make_default_output(char *buf, int size);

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

    make_control("STATIC", "Area mm:", SS_LEFT, 400, 16, 60, 20, 0);
    g_area = make_control("EDIT", "0,0,216,297",
                          ES_AUTOHSCROLL | WS_BORDER,
                          465, 13, 120, 24, IDC_AREA);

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
                            350, 49, 250, 24, IDC_OUTPUT);
    make_control("BUTTON", "Browse...", BS_PUSHBUTTON,
                 610, 48, 90, 26, IDC_BROWSE);

    make_control("STATIC", "Format:", SS_LEFT, 710, 52, 45, 20, 0);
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
    g_nocolor = make_control("BUTTON", "No color correction", BS_AUTOCHECKBOX,
                             820, 88, 150, 24, IDC_NOCOLOR);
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
    SendMessageA(g_units, CB_SETCURSEL, 1, 0);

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

static void start_scan(int kind)
{
    char dpi[32];
    char area[128];
    char output[MAX_PATH];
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

    if (kind <= 1 && output[0] != '\0') {
        static const char *exts[] = { ".png", ".jpg", ".ppm" };
        int fmt = (int)SendMessageA(g_format, CB_GETCURSEL, 0, 0);
        if (fmt < 0 || fmt > 2) {
            fmt = 0;
        }
        force_extension(output, sizeof(output), exts[fmt]);
        SetWindowTextA(g_output, output);
    }

    if (kind <= 1 && output[0] == '\0') {
        MessageBoxA(g_hwnd, "Choose an output file first.", "hp5400scan",
                    MB_ICONWARNING);
        InterlockedExchange(&g_busy, 0);
        return;
    }

    g_last_kind = kind;

    if (g_cancel_event) {
        ResetEvent(g_cancel_event);
    }

    SetWindowTextA(g_log, "");
    g_log_offset = 0;

    {
        char sharp[64] = "";
        char nocolor[32] = "";
        if (SendMessageA(g_sharpen, BM_GETCHECK, 0, 0) == BST_CHECKED) {
            char amount[32];
            int n;
            get_text(g_sharpamt, amount, sizeof(amount));
            n = atoi(amount);
            if (n < 0) n = 0;
            if (n > 200) n = 200;
            snprintf(sharp, sizeof(sharp), " --sharpen %d", n);
        }
        if (SendMessageA(g_nocolor, BM_GETCHECK, 0, 0) == BST_CHECKED) {
            snprintf(nocolor, sizeof(nocolor), " --no-color");
        }

        if (kind == 2) {
            snprintf(cmd, sizeof(cmd), "\"%s\" --smoke --verbose", find_exe());
        } else if (kind == 3) {
            snprintf(cmd, sizeof(cmd), "\"%s\" --doctor --verbose", find_exe());
        } else if (kind == 1) {
            snprintf(cmd, sizeof(cmd),
                     "\"%s\" --preview --output \"%s\" --verbose%s%s",
                     find_exe(), output, sharp, nocolor);
        } else {
            snprintf(cmd, sizeof(cmd),
                     "\"%s\" --scan --dpi %s --mode %s --area %s "
                     "--output \"%s\" --verbose%s%s",
                     find_exe(), dpi, mode, area, output, sharp, nocolor);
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
    const char *area = NULL;
    int pos;

    switch (index) {
    case 1: /* A4 document */
        dpi = "300";
        mode = "color";
        area = "0,0,216,297";
        break;
    case 2: /* Photo 10x15 */
        dpi = "600";
        mode = "color";
        area = "0,0,100,150";
        break;
    case 3: /* Preview */
        dpi = "75";
        mode = "color";
        area = "0,0,216,297";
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
    if (area) {
        SetWindowTextA(g_area, area);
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
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;

    if (GetSaveFileNameA(&ofn)) {
        SetWindowTextA(g_output, file);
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

    GetClientRect(hwnd, &rc);
    width = rc.right - rc.left;
    height = rc.bottom - rc.top;
    if (width <= 0 || height <= 0) {
        return;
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
        mmi->ptMinTrackSize.x = 900;
        mmi->ptMinTrackSize.y = 600;
        return 0;
    }

    case WM_COMMAND:
        if (LOWORD(wparam) == IDC_PROFILE && HIWORD(wparam) == CBN_SELCHANGE) {
            apply_profile((int)SendMessageA(g_profile, CB_GETCURSEL, 0, 0));
            return 0;
        }
        if (LOWORD(wparam) == IDC_UNITS && HIWORD(wparam) == CBN_SELCHANGE) {
            InvalidateRect(g_preview, NULL, TRUE);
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
            case IDC_FULLPAGE:
                SetWindowTextA(g_area, "0,0,216,297");
                g_sel_active = 0;
                g_sel_valid = 0;
                InvalidateRect(g_preview, NULL, TRUE);
                set_status("Full page selected");
                break;
            case IDC_CLEAR:
                g_sel_active = 0;
                g_sel_valid = 0;
                InvalidateRect(g_preview, NULL, TRUE);
                set_status("Selection cleared");
                break;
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
                SendMessageA(g_units, CB_SETCURSEL, 1, 0);
                SetWindowTextA(g_area, "0,0,216,297");
                SetWindowTextA(g_sharpamt, "50");
                SendMessageA(g_sharpen, BM_SETCHECK, BST_UNCHECKED, 0);
                SendMessageA(g_nocolor, BM_SETCHECK, BST_UNCHECKED, 0);
                make_default_output(out_path, sizeof(out_path));
                SetWindowTextA(g_output, out_path);
                g_sel_active = 0;
                g_sel_valid = 0;
                InvalidateRect(g_preview, NULL, TRUE);
                set_status("Settings reset");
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
            char ppm[MAX_PATH + 32];
            snprintf(ppm, sizeof(ppm), "%s\\output.ppm", g_exe_dir);
            (void)preview_load(ppm);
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
        CW_USEDEFAULT, CW_USEDEFAULT, 1120, 760,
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

