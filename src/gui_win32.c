/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 hp5400scan contributors
 *
 * Minimal native WinAPI GUI front-end for hp5400scan.exe.
 * No C++, no Qt/GTK, no Python/Tk.
 */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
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

#define WM_APP_LOG      (WM_APP + 1)
#define WM_APP_DONE     (WM_APP + 2)

static HWND g_hwnd;
static HWND g_dpi;
static HWND g_mode;
static HWND g_area;
static HWND g_output;
static HWND g_profile;
static HWND g_log;
static HWND g_status;
static HWND g_btn_preview;
static HWND g_btn_scan;
static HWND g_btn_cancel;

static HFONT g_font;
static char g_exe[MAX_PATH];
static char g_exe_dir[MAX_PATH];
static char g_log_path[MAX_PATH];
static DWORD g_log_offset;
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

static void make_default_output(char *buf, int size);

static void create_controls(void)
{
    char out_path[MAX_PATH];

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
                            350, 49, 300, 24, IDC_OUTPUT);
    make_control("BUTTON", "Browse...", BS_PUSHBUTTON,
                 660, 48, 88, 26, IDC_BROWSE);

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
    EnableWindow(g_btn_cancel, FALSE);

    g_status = make_control("STATIC", "Ready", SS_LEFT,
                            12, 124, 736, 20, IDC_STATUS);

    g_log = make_control("EDIT", "",
                         ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL |
                             ES_READONLY | WS_BORDER,
                         12, 148, 736, 380, IDC_LOG);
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
    char dir[MAX_PATH];

    GetLocalTime(&st);
    snprintf(dir, sizeof(dir), "%s\\scans", g_exe_dir);
    CreateDirectoryA(dir, NULL);
    snprintf(buf, size, "%s\\scan_%04d%02d%02d_%02d%02d%02d.png",
             dir, st.wYear, st.wMonth, st.wDay,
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

    if (kind != 2 && output[0] == '\0') {
        MessageBoxA(g_hwnd, "Choose an output file first.", "hp5400scan",
                    MB_ICONWARNING);
        InterlockedExchange(&g_busy, 0);
        return;
    }

    if (g_cancel_event) {
        ResetEvent(g_cancel_event);
    }

    SetWindowTextA(g_log, "");
    g_log_offset = 0;

    if (kind == 2) {
        snprintf(cmd, sizeof(cmd), "\"%s\" --smoke --verbose", find_exe());
    } else if (kind == 1) {
        snprintf(cmd, sizeof(cmd),
                 "\"%s\" --preview --output \"%s\" --verbose",
                 find_exe(), output);
    } else {
        snprintf(cmd, sizeof(cmd),
                 "\"%s\" --scan --dpi %s --mode %s --area %s "
                 "--output \"%s\" --verbose",
                 find_exe(), dpi, mode, area, output);
    }

    append_log(kind == 2 ? "\r\n--- smoke started ---\r\n" :
                           "\r\n--- scan started ---\r\n");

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
        char msg[256];
        snprintf(msg, sizeof(msg), "CreateProcess failed: %lu\r\n",
                 (unsigned long)GetLastError());
        append_log(msg);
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
               (kind == 1 ? "Previewing..." : "Scanning..."));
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
        return 0;

    case WM_COMMAND:
        if (LOWORD(wparam) == IDC_PROFILE && HIWORD(wparam) == CBN_SELCHANGE) {
            apply_profile((int)SendMessageA(g_profile, CB_GETCURSEL, 0, 0));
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
        if (code == 0) {
            set_status("Done");
            append_log("\r\n--- done ---\r\n");
        } else {
            snprintf(msg, sizeof(msg), "Finished with exit code %d\r\n", code);
            set_status("Failed");
            append_log(msg);
        }
        return 0;
    }

    case WM_CLOSE:
        if (InterlockedCompareExchange(&g_busy, 0, 0) != 0 && g_cancel_event) {
            SetEvent(g_cancel_event);
        }
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, 1);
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
    HWND hwnd;
    MSG msg;
    INITCOMMONCONTROLSEX icc;
    char module[MAX_PATH];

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

    hwnd = CreateWindowExA(
        0, "Hp5400Gui", "hp5400scan - HP ScanJet 5470c",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 780, 590,
        NULL, NULL, instance, NULL);
    if (!hwnd) {
        return 1;
    }

    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return (int)msg.wParam;
}

