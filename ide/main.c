/* Iskra IDE — a modern, lightweight Win32 editor for the Iskra language.
 *
 * No Qt, no Electron, no runtime: the UI is drawn with plain GDI, and programs
 * run in a separate iskra.exe process so the editor stays responsive and raylib
 * windows work normally.
 */
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <commdlg.h>
#include <richedit.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

#define ID_EDIT          1001
#define ID_OUTPUT        1002
#define ID_STATUS        1003
#define ID_SIDEBAR       1004
#define ID_GUTTER        1005

#define ID_RUN           2001
#define ID_CHECK         2002
#define ID_STOP          2003
#define ID_OPEN          2004
#define ID_SAVE          2005
#define ID_NEW           2006
#define ID_SAVEAS        2007
#define ID_CLEAR         2008
#define ID_EXIT          2009
#define ID_ABOUT         2010

#define ID_MENU_FILE     2100
#define ID_MENU_RUN      2101
#define ID_MENU_EXAMPLES 2102
#define ID_MENU_HELP     2103

#define ID_EXAMPLE_BASE  3000
#define MAX_EXAMPLES     40

#define WM_APP_OUTPUT    (WM_APP + 1)
#define WM_APP_DONE      (WM_APP + 2)
#define TIMER_HIGHLIGHT  1

#define TOOLBAR_H        50
#define STATUS_H         26
#define TAB_H            34
#define OUTPUT_HEADER_H  28
#define SIDEBAR_W        210
#define GUTTER_W         52

#define COLOR_BG         RGB(24, 25, 31)
#define COLOR_PANEL      RGB(31, 33, 41)
#define COLOR_TOOLBAR    RGB(26, 28, 35)
#define COLOR_EDITOR     RGB(27, 29, 36)
#define COLOR_BORDER     RGB(45, 48, 58)
#define COLOR_TEXT       RGB(228, 231, 238)
#define COLOR_MUTED      RGB(138, 143, 158)
#define COLOR_ACCENT     RGB(74, 125, 255)
#define COLOR_ACCENT_DARK RGB(48, 86, 190)
#define COLOR_RED        RGB(210, 80, 80)

static HWND g_hwnd;
static HWND g_editor;
static HWND g_output;
static HWND g_status;
static HWND g_sidebar;
static HWND g_gutter;
static HWND g_run;
static HWND g_check;
static HWND g_stop;
static HFONT g_code_font;
static HFONT g_ui_font;
static HFONT g_title_font;
static HBRUSH g_bg_brush;
static HBRUSH g_panel_brush;
static HBRUSH g_editor_brush;
static WNDPROC g_editor_proc;

static HMENU g_file_menu;
static HMENU g_run_menu;
static HMENU g_examples_menu;
static HMENU g_help_menu;

static wchar_t g_path[MAX_PATH];
static wchar_t g_exe_dir[MAX_PATH];
static wchar_t g_example_paths[MAX_EXAMPLES][MAX_PATH];
static int g_example_count;
static int g_output_header_y;
static bool g_dirty;
static bool g_suppress;
static bool g_running;
static HANDLE g_process;
static HANDLE g_thread;

typedef struct RunContext {
    HANDLE pipe;
    HANDLE process;
    wchar_t temp_path[MAX_PATH];
} RunContext;

static const wchar_t* WELCOME =
    L"# Iskra IDE\n"
    L"# F5 — запустить, F6 — проверить синтаксис, Ctrl+S — сохранить\n"
    L"\n"
    L"fn fib(n):\n"
    L"    if n < 2:\n"
    L"        return n\n"
    L"    return fib(n - 1) + fib(n - 2)\n"
    L"\n"
    L"for i in range(10):\n"
    L"    print(\"fib(\" + str(i) + \") =\", fib(i))\n"
    L"\n"
    L"let xs = [1, 2, 3, 4, 5]\n"
    L"print(\"сумма:\", sum(xs))\n"
    L"print(\"привет из Iskra!\")\n";

/* ---------------- drawing helpers ---------------- */

static void fill_rect(HDC dc, RECT rect, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

static void round_rect(HDC dc, RECT rect, COLORREF fill, COLORREF border, int radius) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, radius, radius);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    DeleteObject(brush);
    DeleteObject(pen);
}

/* ---------------- files and text ---------------- */

static wchar_t* read_file_utf8(const wchar_t* path) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return NULL;
    DWORD size = GetFileSize(file, NULL);
    if (size == INVALID_FILE_SIZE) { CloseHandle(file); return NULL; }
    char* bytes = (char*)malloc((size_t)size + 1);
    if (!bytes) { CloseHandle(file); return NULL; }
    DWORD got = 0;
    if (!ReadFile(file, bytes, size, &got, NULL)) {
        free(bytes); CloseHandle(file); return NULL;
    }
    CloseHandle(file);
    bytes[got] = '\0';

    wchar_t* result = NULL;
    if (got >= 2 && (unsigned char)bytes[0] == 0xFF && (unsigned char)bytes[1] == 0xFE) {
        int count = (int)((got - 2) / 2);
        result = (wchar_t*)malloc(((size_t)count + 1) * sizeof(wchar_t));
        if (result) {
            memcpy(result, bytes + 2, (size_t)count * sizeof(wchar_t));
            result[count] = L'\0';
        }
    } else {
        int offset = (got >= 3 && (unsigned char)bytes[0] == 0xEF &&
                      (unsigned char)bytes[1] == 0xBB && (unsigned char)bytes[2] == 0xBF) ? 3 : 0;
        int count = MultiByteToWideChar(CP_UTF8, 0, bytes + offset, (int)(got - offset), NULL, 0);
        result = (wchar_t*)malloc(((size_t)count + 1) * sizeof(wchar_t));
        if (result) {
            MultiByteToWideChar(CP_UTF8, 0, bytes + offset, (int)(got - offset), result, count);
            result[count] = L'\0';
        }
    }
    free(bytes);
    return result;
}

static wchar_t* get_editor_text(void) {
    int len = GetWindowTextLengthW(g_editor);
    wchar_t* text = (wchar_t*)malloc(((size_t)len + 1) * sizeof(wchar_t));
    if (!text) return NULL;
    GetWindowTextW(g_editor, text, len + 1);
    return text;
}

static void normalize_newlines(wchar_t* text) {
    wchar_t* src = text;
    wchar_t* dst = text;
    while (*src) {
        if (*src == L'\r') {
            *dst++ = L'\n';
            if (src[1] == L'\n') src++;
        } else {
            *dst++ = *src;
        }
        src++;
    }
    *dst = L'\0';
}

static bool write_file_utf8(const wchar_t* path, const wchar_t* text) {
    int bytes = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
    if (bytes <= 0) return false;
    char* buffer = (char*)malloc((size_t)bytes);
    if (!buffer) return false;
    WideCharToMultiByte(CP_UTF8, 0, text, -1, buffer, bytes, NULL, NULL);
    int length = bytes - 1;

    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) { free(buffer); return false; }
    DWORD written = 0;
    BOOL ok = WriteFile(file, buffer, (DWORD)length, &written, NULL);
    CloseHandle(file);
    free(buffer);
    return ok && written == (DWORD)length;
}

static const wchar_t* file_name_of(const wchar_t* path) {
    const wchar_t* slash = wcsrchr(path, L'\\');
    return slash ? slash + 1 : path;
}

static void set_title(void) {
    const wchar_t* name = g_path[0] ? file_name_of(g_path) : L"Без имени";
    wchar_t title[MAX_PATH + 64];
    swprintf(title, MAX_PATH + 64, L"Iskra IDE — %ls%ls", name, g_dirty ? L" *" : L"");
    SetWindowTextW(g_hwnd, title);
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void update_status(void) {
    CHARRANGE range;
    SendMessageW(g_editor, EM_EXGETSEL, 0, (LPARAM)&range);
    int line = (int)SendMessageW(g_editor, EM_EXLINEFROMCHAR, 0, (LPARAM)range.cpMin);
    int line_start = (int)SendMessageW(g_editor, EM_LINEINDEX, (WPARAM)line, 0);
    int column = range.cpMin - line_start;
    wchar_t status[512];
    swprintf(status, 512, L"%ls   ·   Строка %d, колонка %d",
             g_path[0] ? g_path : L"Без имени", line + 1, column + 1);
    SetWindowTextW(g_status, status);
}

static void set_editor_text(const wchar_t* text) {
    g_suppress = true;
    SendMessageW(g_editor, WM_SETTEXT, 0, (LPARAM)text);
    SendMessageW(g_editor, EM_EMPTYUNDOBUFFER, 0, 0);
    g_suppress = false;
    g_dirty = false;
    set_title();
    update_status();
    if (g_gutter) InvalidateRect(g_gutter, NULL, TRUE);
}

static bool do_save_as(void);
static bool do_save(void);

static bool maybe_save(void) {
    if (!g_dirty) return true;
    int answer = MessageBoxW(g_hwnd, L"Сохранить изменения?", L"Iskra IDE",
                             MB_YESNOCANCEL | MB_ICONQUESTION);
    if (answer == IDYES) return do_save();
    return answer == IDNO;
}

static void do_new(void) {
    if (!maybe_save()) return;
    g_path[0] = L'\0';
    set_editor_text(WELCOME);
}

static void do_open_path(const wchar_t* path) {
    wchar_t* text = read_file_utf8(path);
    if (!text) {
        MessageBoxW(g_hwnd, L"Не удалось открыть файл.", L"Iskra IDE", MB_ICONERROR);
        return;
    }
    wcsncpy(g_path, path, MAX_PATH - 1);
    g_path[MAX_PATH - 1] = L'\0';
    set_editor_text(text);
    free(text);
    SetFocus(g_editor);
}

static void do_open(void) {
    if (!maybe_save()) return;
    wchar_t path[MAX_PATH] = L"";
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"Iskra (*.isk)\0*.isk\0Все файлы (*.*)\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"isk";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (GetOpenFileNameW(&ofn)) do_open_path(path);
}

static bool do_save_as(void) {
    wchar_t path[MAX_PATH];
    wcsncpy(path, g_path, MAX_PATH - 1);
    path[MAX_PATH - 1] = L'\0';
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"Iskra (*.isk)\0*.isk\0Все файлы (*.*)\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"isk";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return false;
    wcsncpy(g_path, path, MAX_PATH - 1);
    g_path[MAX_PATH - 1] = L'\0';
    return do_save();
}

static bool do_save(void) {
    if (!g_path[0]) return do_save_as();
    wchar_t* text = get_editor_text();
    if (!text) return false;
    normalize_newlines(text);
    bool ok = write_file_utf8(g_path, text);
    free(text);
    if (!ok) {
        MessageBoxW(g_hwnd, L"Не удалось сохранить файл.", L"Iskra IDE", MB_ICONERROR);
        return false;
    }
    g_dirty = false;
    set_title();
    update_status();
    return true;
}

/* ---------------- syntax highlighting ---------------- */

static void set_range_color(int start, int end, COLORREF color) {
    if (end <= start) return;
    CHARRANGE range;
    range.cpMin = start;
    range.cpMax = end;
    SendMessageW(g_editor, EM_EXSETSEL, 0, (LPARAM)&range);
    CHARFORMAT2W format;
    memset(&format, 0, sizeof(format));
    format.cbSize = sizeof(format);
    format.dwMask = CFM_COLOR;
    format.crTextColor = color;
    SendMessageW(g_editor, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&format);
}

static bool is_keyword(const wchar_t* word, int length) {
    static const wchar_t* keywords[] = {
        L"let", L"fn", L"if", L"elif", L"else", L"while", L"for", L"in",
        L"return", L"break", L"continue", L"pass", L"import", L"and", L"or",
        L"not", L"nil", L"true", L"false"
    };
    for (size_t i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++) {
        if ((int)wcslen(keywords[i]) == length && wcsncmp(keywords[i], word, (size_t)length) == 0)
            return true;
    }
    return false;
}

static void highlight_editor(void) {
    int length = GetWindowTextLengthW(g_editor);
    if (length <= 0 || length > 250000) return;

    wchar_t* text = (wchar_t*)malloc(((size_t)length + 1) * sizeof(wchar_t));
    if (!text) return;
    GetWindowTextW(g_editor, text, length + 1);

    CHARRANGE saved;
    SendMessageW(g_editor, EM_EXGETSEL, 0, (LPARAM)&saved);

    g_suppress = true;
    SendMessageW(g_editor, WM_SETREDRAW, FALSE, 0);

    CHARFORMAT2W base;
    memset(&base, 0, sizeof(base));
    base.cbSize = sizeof(base);
    base.dwMask = CFM_COLOR;
    base.crTextColor = COLOR_TEXT;
    SendMessageW(g_editor, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&base);

    const COLORREF keyword_color = RGB(112, 160, 255);
    const COLORREF string_color = RGB(226, 160, 120);
    const COLORREF comment_color = RGB(110, 160, 105);
    const COLORREF number_color = RGB(170, 210, 150);

    int i = 0;
    while (i < length) {
        wchar_t c = text[i];
        if (c == L'#') {
            int j = i;
            while (j < length && text[j] != L'\n' && text[j] != L'\r') j++;
            set_range_color(i, j, comment_color);
            i = j;
        } else if (c == L'"' || c == L'\'') {
            wchar_t quote = c;
            int j = i + 1;
            while (j < length && text[j] != quote && text[j] != L'\n' && text[j] != L'\r') {
                if (text[j] == L'\\' && j + 1 < length) j++;
                j++;
            }
            if (j < length && text[j] == quote) j++;
            set_range_color(i, j, string_color);
            i = j;
        } else if (iswdigit(c)) {
            int j = i;
            while (j < length && (iswalnum(text[j]) || text[j] == L'.' || text[j] == L'_'))
                j++;
            set_range_color(i, j, number_color);
            i = j;
        } else if (iswalpha(c) || c == L'_') {
            int j = i;
            while (j < length && (iswalnum(text[j]) || text[j] == L'_')) j++;
            if (is_keyword(text + i, j - i)) set_range_color(i, j, keyword_color);
            i = j;
        } else {
            i++;
        }
    }

    SendMessageW(g_editor, WM_SETREDRAW, TRUE, 0);
    SendMessageW(g_editor, EM_EXSETSEL, 0, (LPARAM)&saved);
    InvalidateRect(g_editor, NULL, TRUE);
    g_suppress = false;
    free(text);
}

/* ---------------- gutter and editor subclass ---------------- */

static LRESULT CALLBACK editor_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    LRESULT result = CallWindowProcW(g_editor_proc, hwnd, message, wparam, lparam);
    switch (message) {
    case WM_VSCROLL:
    case WM_MOUSEWHEEL:
    case WM_KEYDOWN:
    case WM_CHAR:
    case WM_LBUTTONDOWN:
    case WM_SIZE:
        if (g_gutter) InvalidateRect(g_gutter, NULL, FALSE);
        break;
    }
    return result;
}

static LRESULT CALLBACK gutter_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    (void)wparam; (void)lparam;
    switch (message) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(hwnd, &paint);
        RECT client;
        GetClientRect(hwnd, &client);
        fill_rect(dc, client, COLOR_EDITOR);

        int first = (int)SendMessageW(g_editor, EM_GETFIRSTVISIBLELINE, 0, 0);
        int count = (int)SendMessageW(g_editor, EM_GETLINECOUNT, 0, 0);
        int line_height = 18;
        if (first + 1 < count) {
            int index1 = (int)SendMessageW(g_editor, EM_LINEINDEX, (WPARAM)first, 0);
            int index2 = (int)SendMessageW(g_editor, EM_LINEINDEX, (WPARAM)(first + 1), 0);
            POINTL p1 = { 0, 0 }, p2 = { 0, 0 };
            SendMessageW(g_editor, EM_POSFROMCHAR, (WPARAM)&p1, (LPARAM)index1);
            SendMessageW(g_editor, EM_POSFROMCHAR, (WPARAM)&p2, (LPARAM)index2);
            if (p2.y > p1.y) line_height = p2.y - p1.y;
        }

        SetBkMode(dc, TRANSPARENT);
        SelectObject(dc, g_code_font);
        SetTextColor(dc, COLOR_MUTED);
        int y = 0;
        for (int i = 0; y < client.bottom && first + i < count; i++, y += line_height) {
            wchar_t number[16];
            swprintf(number, 16, L"%d", first + i + 1);
            RECT row = { 0, y, client.right - 12, y + line_height };
            DrawTextW(dc, number, -1, &row, DT_RIGHT | DT_TOP | DT_SINGLELINE);
        }
        EndPaint(hwnd, &paint);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

/* ---------------- running programs ---------------- */

static void output_clear(void) {
    SetWindowTextW(g_output, L"");
}

static void output_append(const wchar_t* text) {
    int length = GetWindowTextLengthW(g_output);
    CHARRANGE range;
    range.cpMin = length;
    range.cpMax = length;
    SendMessageW(g_output, EM_EXSETSEL, 0, (LPARAM)&range);
    SendMessageW(g_output, EM_REPLACESEL, FALSE, (LPARAM)text);
    SendMessageW(g_output, EM_SCROLLCARET, 0, 0);
}

static void set_running(bool running) {
    g_running = running;
    EnableWindow(g_run, !running);
    EnableWindow(g_check, !running);
    EnableWindow(g_stop, running);
}

static bool find_iskra(wchar_t* out, size_t size) {
    swprintf(out, size, L"%ls\\iskra.exe", g_exe_dir);
    if (GetFileAttributesW(out) != INVALID_FILE_ATTRIBUTES) return true;
    wcsncpy(out, L"iskra.exe", size - 1);
    out[size - 1] = L'\0';
    return true;
}

static bool make_temp_script(const wchar_t* source, wchar_t* out, size_t size) {
    wchar_t dir[MAX_PATH];
    if (g_path[0]) {
        wcsncpy(dir, g_path, MAX_PATH - 1);
        dir[MAX_PATH - 1] = L'\0';
        wchar_t* slash = wcsrchr(dir, L'\\');
        if (slash) *slash = L'\0';
    } else {
        DWORD n = GetTempPathW(MAX_PATH, dir);
        if (n == 0 || n >= MAX_PATH) wcscpy(dir, L".");
    }
    swprintf(out, size, L"%ls\\_iskra_run_%lu.isk", dir, (unsigned long)GetCurrentProcessId());
    if (write_file_utf8(out, source)) return true;

    DWORD n = GetTempPathW(MAX_PATH, dir);
    if (n == 0 || n >= MAX_PATH) wcscpy(dir, L".");
    swprintf(out, size, L"%ls\\_iskra_run_%lu.isk", dir, (unsigned long)GetCurrentProcessId());
    return write_file_utf8(out, source);
}

static DWORD WINAPI reader_thread(LPVOID parameter) {
    RunContext* ctx = (RunContext*)parameter;
    char buffer[4096];
    char carry[8];
    int carry_len = 0;

    for (;;) {
        DWORD got = 0;
        BOOL ok = ReadFile(ctx->pipe, buffer + carry_len,
                           (DWORD)(sizeof(buffer) - (size_t)carry_len), &got, NULL);
        if (!ok || got == 0) break;
        int total = carry_len + (int)got;
        int incomplete = 0;
        {
            int i = total - 1;
            int continuation = 0;
            while (i >= 0 && ((unsigned char)buffer[i] & 0xC0) == 0x80) { continuation++; i--; }
            if (i >= 0) {
                unsigned char lead = (unsigned char)buffer[i];
                int need = (lead < 0x80) ? 1 : ((lead & 0xE0) == 0xC0) ? 2 :
                           ((lead & 0xF0) == 0xE0) ? 3 : ((lead & 0xF8) == 0xF0) ? 4 : 1;
                int have = 1 + continuation;
                if (have < need) incomplete = have;
            }
        }
        int usable = total - incomplete;
        if (usable > 0) {
            int wide_len = MultiByteToWideChar(CP_UTF8, 0, buffer, usable, NULL, 0);
            if (wide_len > 0) {
                wchar_t* wide = (wchar_t*)malloc(((size_t)wide_len + 1) * sizeof(wchar_t));
                if (wide) {
                    MultiByteToWideChar(CP_UTF8, 0, buffer, usable, wide, wide_len);
                    wide[wide_len] = L'\0';
                    PostMessageW(g_hwnd, WM_APP_OUTPUT, 0, (LPARAM)wide);
                }
            }
        }
        if (incomplete > 0 && incomplete <= (int)sizeof(carry)) {
            memcpy(carry, buffer + usable, (size_t)incomplete);
            carry_len = incomplete;
        } else {
            carry_len = 0;
        }
    }

    WaitForSingleObject(ctx->process, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(ctx->process, &code);
    PostMessageW(g_hwnd, WM_APP_DONE, (WPARAM)code, (LPARAM)ctx);
    return 0;
}

static void start_run(bool check_only) {
    if (g_running) return;

    wchar_t* source = get_editor_text();
    if (!source) return;
    normalize_newlines(source);
    wchar_t temp[MAX_PATH];
    bool wrote = make_temp_script(source, temp, MAX_PATH);
    free(source);
    if (!wrote) {
        MessageBoxW(g_hwnd, L"Не удалось создать временный файл.", L"Iskra IDE", MB_ICONERROR);
        return;
    }

    wchar_t iskra[MAX_PATH];
    find_iskra(iskra, MAX_PATH);

    wchar_t command[4096];
    if (check_only)
        swprintf(command, 4096, L"\"%ls\" --check \"%ls\"", iskra, temp);
    else
        swprintf(command, 4096, L"\"%ls\" \"%ls\"", iskra, temp);

    SECURITY_ATTRIBUTES sa;
    memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE read_pipe = NULL, write_pipe = NULL;
    if (!CreatePipe(&read_pipe, &write_pipe, &sa, 0)) {
        DeleteFileW(temp);
        MessageBoxW(g_hwnd, L"Не удалось создать pipe.", L"Iskra IDE", MB_ICONERROR);
        return;
    }
    SetHandleInformation(read_pipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = write_pipe;
    si.hStdError = write_pipe;
    si.hStdInput = NULL;

    wchar_t workdir[MAX_PATH];
    wcsncpy(workdir, temp, MAX_PATH - 1);
    workdir[MAX_PATH - 1] = L'\0';
    wchar_t* slash = wcsrchr(workdir, L'\\');
    if (slash) *slash = L'\0';

    output_clear();
    wchar_t header[512];
    swprintf(header, 512, L"> %ls\n\n", check_only ? L"проверка синтаксиса" : L"запуск");
    output_append(header);

    BOOL created = CreateProcessW(NULL, command, NULL, NULL, TRUE,
                                  CREATE_NO_WINDOW, NULL, workdir, &si, &pi);
    CloseHandle(write_pipe);

    if (!created) {
        CloseHandle(read_pipe);
        DeleteFileW(temp);
        MessageBoxW(g_hwnd, L"Не удалось запустить iskra.exe.\n"
                             L"Положите iskra_ide.exe рядом с iskra.exe.",
                    L"Iskra IDE", MB_ICONERROR);
        return;
    }

    RunContext* ctx = (RunContext*)calloc(1, sizeof(RunContext));
    if (!ctx) {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        CloseHandle(read_pipe);
        DeleteFileW(temp);
        return;
    }
    ctx->pipe = read_pipe;
    ctx->process = pi.hProcess;
    wcsncpy(ctx->temp_path, temp, MAX_PATH - 1);

    g_process = pi.hProcess;
    g_thread = CreateThread(NULL, 0, reader_thread, ctx, 0, NULL);
    CloseHandle(pi.hThread);
    if (!g_thread) {
        TerminateProcess(g_process, 1);
        CloseHandle(g_process);
        CloseHandle(read_pipe);
        DeleteFileW(temp);
        free(ctx);
        MessageBoxW(g_hwnd, L"Не удалось создать поток чтения.", L"Iskra IDE", MB_ICONERROR);
        return;
    }

    set_running(true);
}

static void stop_run(void) {
    if (!g_running || !g_process) return;
    TerminateProcess(g_process, 1);
}

/* ---------------- menus and sidebar ---------------- */

static void add_examples(void) {
    wchar_t pattern[MAX_PATH];
    swprintf(pattern, MAX_PATH, L"%ls\\examples\\*.isk", g_exe_dir);
    WIN32_FIND_DATAW data;
    HANDLE find = FindFirstFileW(pattern, &data);
    g_example_count = 0;
    if (find == INVALID_HANDLE_VALUE) {
        wcscpy(pattern, L"examples\\*.isk");
        find = FindFirstFileW(pattern, &data);
        if (find == INVALID_HANDLE_VALUE) return;
    }
    do {
        if (g_example_count >= MAX_EXAMPLES) break;
        swprintf(g_example_paths[g_example_count], MAX_PATH, L"%ls\\examples\\%ls",
                 g_exe_dir, data.cFileName);
        if (GetFileAttributesW(g_example_paths[g_example_count]) == INVALID_FILE_ATTRIBUTES)
            wcscpy(g_example_paths[g_example_count], data.cFileName);
        AppendMenuW(g_examples_menu, MF_STRING, ID_EXAMPLE_BASE + g_example_count, data.cFileName);
        if (g_sidebar) SendMessageW(g_sidebar, LB_ADDSTRING, 0, (LPARAM)data.cFileName);
        g_example_count++;
    } while (FindNextFileW(find, &data));
    FindClose(find);
    if (g_example_count == 0) {
        AppendMenuW(g_examples_menu, MF_STRING | MF_GRAYED, 0, L"(нет папки examples)");
        if (g_sidebar) SendMessageW(g_sidebar, LB_ADDSTRING, 0, (LPARAM)L"(нет папки examples)");
    }
}

static void create_menus(void) {
    g_file_menu = CreatePopupMenu();
    AppendMenuW(g_file_menu, MF_STRING, ID_NEW, L"&Новый\tCtrl+N");
    AppendMenuW(g_file_menu, MF_STRING, ID_OPEN, L"&Открыть...\tCtrl+O");
    AppendMenuW(g_file_menu, MF_STRING, ID_SAVE, L"&Сохранить\tCtrl+S");
    AppendMenuW(g_file_menu, MF_STRING, ID_SAVEAS, L"Сохранить &как...");
    AppendMenuW(g_file_menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(g_file_menu, MF_STRING, ID_EXIT, L"В&ыход");

    g_run_menu = CreatePopupMenu();
    AppendMenuW(g_run_menu, MF_STRING, ID_RUN, L"&Запустить\tF5");
    AppendMenuW(g_run_menu, MF_STRING, ID_CHECK, L"&Проверить\tF6");
    AppendMenuW(g_run_menu, MF_STRING, ID_STOP, L"&Остановить\tShift+F5");
    AppendMenuW(g_run_menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(g_run_menu, MF_STRING, ID_CLEAR, L"О&чистить вывод");

    g_examples_menu = CreatePopupMenu();
    add_examples();

    g_help_menu = CreatePopupMenu();
    AppendMenuW(g_help_menu, MF_STRING, ID_ABOUT, L"&О программе");
}

static void show_popup(HMENU menu, HWND button) {
    if (!menu) return;
    RECT rect;
    GetWindowRect(button, &rect);
    SetForegroundWindow(g_hwnd);
    TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_TOPALIGN, rect.left, rect.bottom + 2,
                   0, g_hwnd, NULL);
    PostMessageW(g_hwnd, WM_NULL, 0, 0);
}

/* ---------------- layout ---------------- */

static void layout(HWND hwnd, int width, int height) {
    int x = 10;
    MoveWindow(GetDlgItem(hwnd, ID_MENU_FILE), x, 9, 58, 32, TRUE); x += 62;
    MoveWindow(GetDlgItem(hwnd, ID_MENU_RUN), x, 9, 70, 32, TRUE); x += 74;
    MoveWindow(GetDlgItem(hwnd, ID_MENU_EXAMPLES), x, 9, 88, 32, TRUE); x += 92;
    MoveWindow(GetDlgItem(hwnd, ID_MENU_HELP), x, 9, 30, 32, TRUE); x += 46;

    MoveWindow(g_run, x, 9, 108, 32, TRUE); x += 116;
    MoveWindow(g_check, x, 9, 98, 32, TRUE); x += 106;
    MoveWindow(g_stop, x, 9, 90, 32, TRUE); x += 98;
    MoveWindow(GetDlgItem(hwnd, ID_OPEN), x, 9, 88, 32, TRUE); x += 96;
    MoveWindow(GetDlgItem(hwnd, ID_SAVE), x, 9, 100, 32, TRUE);

    if (g_sidebar)
        MoveWindow(g_sidebar, 10, TOOLBAR_H + 42, SIDEBAR_W - 20,
                   height - TOOLBAR_H - 42 - STATUS_H - 10, TRUE);

    int editor_top = TOOLBAR_H + TAB_H;
    int output_height = height / 4;
    if (output_height < 120) output_height = 120;
    int editor_height = height - editor_top - STATUS_H - OUTPUT_HEADER_H - output_height - 10;
    if (editor_height < 100) editor_height = 100;

    int editor_x = SIDEBAR_W + GUTTER_W;
    int editor_width = width - editor_x;
    if (editor_width < 200) editor_width = 200;

    if (g_gutter)
        MoveWindow(g_gutter, SIDEBAR_W, editor_top, GUTTER_W, editor_height, TRUE);
    MoveWindow(g_editor, editor_x, editor_top, editor_width, editor_height, TRUE);

    g_output_header_y = editor_top + editor_height + 6;
    int output_y = g_output_header_y + OUTPUT_HEADER_H;
    int output_h = height - STATUS_H - output_y - 8;
    if (output_h < 80) output_h = 80;
    MoveWindow(g_output, SIDEBAR_W, output_y, width - SIDEBAR_W, output_h, TRUE);

    MoveWindow(g_status, 0, height - STATUS_H, width, STATUS_H, TRUE);
}

static void set_control_font(HWND control, HFONT font) {
    SendMessageW(control, WM_SETFONT, (WPARAM)font, TRUE);
}

static void apply_dark_title(HWND hwnd) {
    typedef HRESULT (WINAPI *DwmSetAttributeFn)(HWND, DWORD, LPCVOID, DWORD);
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    DwmSetAttributeFn set_attribute = (DwmSetAttributeFn)(void*)GetProcAddress(dwm, "DwmSetWindowAttribute");
    if (set_attribute) {
        BOOL dark = TRUE;
        if (FAILED(set_attribute(hwnd, 20, &dark, sizeof(dark))))
            set_attribute(hwnd, 19, &dark, sizeof(dark));
        COLORREF caption = RGB(26, 28, 35);
        set_attribute(hwnd, 35, &caption, sizeof(caption));
        COLORREF text = RGB(228, 231, 238);
        set_attribute(hwnd, 36, &text, sizeof(text));
        int corner = 2;
        set_attribute(hwnd, 33, &corner, sizeof(corner));
    }
    FreeLibrary(dwm);
}

/* ---------------- custom drawing ---------------- */

static void draw_button(const DRAWITEMSTRUCT* item) {
    int id = (int)item->CtlID;
    bool menu = id >= ID_MENU_FILE && id <= ID_MENU_HELP;
    bool accent = id == ID_RUN;
    bool pressed = (item->itemState & ODS_SELECTED) != 0;
    RECT rect = item->rcItem;

    if (menu) {
        fill_rect(item->hDC, rect, pressed ? COLOR_PANEL : COLOR_TOOLBAR);
        SetTextColor(item->hDC, COLOR_MUTED);
    } else {
        COLORREF fill = accent ? (pressed ? COLOR_ACCENT_DARK : COLOR_ACCENT)
                               : (pressed ? RGB(45, 48, 58) : COLOR_PANEL);
        COLORREF border = accent ? fill : COLOR_BORDER;
        round_rect(item->hDC, rect, fill, border, 9);
        SetTextColor(item->hDC, accent ? RGB(255, 255, 255)
                                       : (id == ID_STOP ? COLOR_RED : COLOR_TEXT));
    }

    wchar_t text[128];
    GetWindowTextW(item->hwndItem, text, 128);
    SetBkMode(item->hDC, TRANSPARENT);
    SelectObject(item->hDC, g_ui_font);
    RECT text_rect = rect;
    text_rect.left += 8;
    text_rect.right -= 8;
    DrawTextW(item->hDC, text, -1, &text_rect,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static void draw_sidebar_item(const DRAWITEMSTRUCT* item) {
    if (item->itemID == (UINT)-1) return;
    bool selected = (item->itemState & ODS_SELECTED) != 0;
    fill_rect(item->hDC, item->rcItem, selected ? COLOR_ACCENT : COLOR_PANEL);
    wchar_t text[260];
    SendMessageW(g_sidebar, LB_GETTEXT, (WPARAM)item->itemID, (LPARAM)text);
    SetBkMode(item->hDC, TRANSPARENT);
    SelectObject(item->hDC, g_ui_font);
    SetTextColor(item->hDC, selected ? RGB(255, 255, 255) : COLOR_TEXT);
    RECT rect = item->rcItem;
    rect.left += 12;
    rect.right -= 8;
    DrawTextW(item->hDC, text, -1, &rect,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

/* ---------------- window procedure ---------------- */

static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_CREATE: {
        g_hwnd = hwnd;
        LoadLibraryW(L"Msftedit.dll");

        g_bg_brush = CreateSolidBrush(COLOR_BG);
        g_panel_brush = CreateSolidBrush(COLOR_PANEL);
        g_editor_brush = CreateSolidBrush(COLOR_EDITOR);

        g_code_font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
        g_ui_font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        g_title_font = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

        g_sidebar = CreateWindowExW(0, L"LISTBOX", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED |
            LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT,
            0, 0, 0, 0, hwnd, (HMENU)ID_SIDEBAR, GetModuleHandleW(NULL), NULL);

        g_editor = CreateWindowExW(0, MSFTEDIT_CLASS, L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE |
            ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_NOHIDESEL | WS_TABSTOP,
            0, 0, 0, 0, hwnd, (HMENU)ID_EDIT, GetModuleHandleW(NULL), NULL);
        g_output = CreateWindowExW(0, MSFTEDIT_CLASS, L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL |
            ES_READONLY | WS_TABSTOP,
            0, 0, 0, 0, hwnd, (HMENU)ID_OUTPUT, GetModuleHandleW(NULL), NULL);
        g_status = CreateWindowExW(0, L"STATIC", L"Готово",
            WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
            0, 0, 0, 0, hwnd, (HMENU)ID_STATUS, GetModuleHandleW(NULL), NULL);

        g_gutter = CreateWindowExW(0, L"IskraGutter", L"",
            WS_CHILD | WS_VISIBLE, 0, 0, 0, 0,
            hwnd, (HMENU)ID_GUTTER, GetModuleHandleW(NULL), NULL);

        const wchar_t* labels[] = { L"Файл", L"Запуск", L"Примеры", L"?" };
        int menu_ids[] = { ID_MENU_FILE, ID_MENU_RUN, ID_MENU_EXAMPLES, ID_MENU_HELP };
        for (int i = 0; i < 4; i++) {
            CreateWindowExW(0, L"BUTTON", labels[i],
                WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
                0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)menu_ids[i],
                GetModuleHandleW(NULL), NULL);
        }

        g_run = CreateWindowExW(0, L"BUTTON", L"▶  Запуск",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
            0, 0, 0, 0, hwnd, (HMENU)ID_RUN, GetModuleHandleW(NULL), NULL);
        g_check = CreateWindowExW(0, L"BUTTON", L"✓  Проверка",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
            0, 0, 0, 0, hwnd, (HMENU)ID_CHECK, GetModuleHandleW(NULL), NULL);
        g_stop = CreateWindowExW(0, L"BUTTON", L"■  Стоп",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
            0, 0, 0, 0, hwnd, (HMENU)ID_STOP, GetModuleHandleW(NULL), NULL);
        CreateWindowExW(0, L"BUTTON", L"Открыть",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
            0, 0, 0, 0, hwnd, (HMENU)ID_OPEN, GetModuleHandleW(NULL), NULL);
        CreateWindowExW(0, L"BUTTON", L"Сохранить",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP,
            0, 0, 0, 0, hwnd, (HMENU)ID_SAVE, GetModuleHandleW(NULL), NULL);

        set_control_font(g_editor, g_code_font);
        set_control_font(g_output, g_code_font);
        set_control_font(g_status, g_ui_font);
        set_control_font(g_sidebar, g_ui_font);
        set_control_font(g_run, g_ui_font);
        set_control_font(g_check, g_ui_font);
        set_control_font(g_stop, g_ui_font);
        for (int i = 0; i < 4; i++)
            set_control_font(GetDlgItem(hwnd, menu_ids[i]), g_ui_font);
        set_control_font(GetDlgItem(hwnd, ID_OPEN), g_ui_font);
        set_control_font(GetDlgItem(hwnd, ID_SAVE), g_ui_font);

        SendMessageW(g_editor, EM_SETLIMITTEXT, 4 * 1024 * 1024, 0);
        SendMessageW(g_editor, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE);
        SendMessageW(g_editor, EM_SETBKGNDCOLOR, 0, COLOR_EDITOR);
        SendMessageW(g_output, EM_SETBKGNDCOLOR, 0, COLOR_EDITOR);

        CHARFORMAT2W editor_format;
        memset(&editor_format, 0, sizeof(editor_format));
        editor_format.cbSize = sizeof(editor_format);
        editor_format.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR;
        editor_format.yHeight = 220;
        editor_format.crTextColor = COLOR_TEXT;
        wcscpy(editor_format.szFaceName, L"Consolas");
        SendMessageW(g_editor, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&editor_format);

        CHARFORMAT2W output_format;
        memset(&output_format, 0, sizeof(output_format));
        output_format.cbSize = sizeof(output_format);
        output_format.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR;
        output_format.yHeight = 200;
        output_format.crTextColor = RGB(190, 225, 195);
        wcscpy(output_format.szFaceName, L"Consolas");
        SendMessageW(g_output, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&output_format);

        g_editor_proc = (WNDPROC)SetWindowLongPtrW(g_editor, GWLP_WNDPROC, (LONG_PTR)editor_proc);

        create_menus();
        set_editor_text(WELCOME);
        set_running(false);
        layout(hwnd, 1100, 760);
        return 0;
    }
    case WM_SIZE:
        layout(hwnd, LOWORD(lparam), HIWORD(lparam));
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO* info = (MINMAXINFO*)lparam;
        info->ptMinTrackSize.x = 900;
        info->ptMinTrackSize.y = 560;
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(hwnd, &paint);
        RECT client;
        GetClientRect(hwnd, &client);
        int width = client.right;
        int height = client.bottom;

        fill_rect(dc, client, COLOR_BG);
        RECT toolbar = { 0, 0, width, TOOLBAR_H };
        fill_rect(dc, toolbar, COLOR_TOOLBAR);
        RECT accent_line = { 0, TOOLBAR_H - 2, width, TOOLBAR_H };
        fill_rect(dc, accent_line, COLOR_ACCENT);

        RECT sidebar = { 0, TOOLBAR_H, SIDEBAR_W, height - STATUS_H };
        fill_rect(dc, sidebar, COLOR_PANEL);

        SetBkMode(dc, TRANSPARENT);
        SelectObject(dc, g_title_font);
        SetTextColor(dc, COLOR_MUTED);
        RECT sidebar_label = { 16, TOOLBAR_H + 12, SIDEBAR_W - 12, TOOLBAR_H + 34 };
        DrawTextW(dc, L"ПРИМЕРЫ", -1, &sidebar_label, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        int tab_y = TOOLBAR_H;
        RECT tab_strip = { SIDEBAR_W, tab_y, width, tab_y + TAB_H };
        fill_rect(dc, tab_strip, COLOR_EDITOR);

        RECT tab = { SIDEBAR_W, tab_y + 6, SIDEBAR_W + 260, tab_y + TAB_H };
        fill_rect(dc, tab, COLOR_PANEL);
        RECT tab_accent = { tab.left, tab.top, tab.right, tab.top + 2 };
        fill_rect(dc, tab_accent, COLOR_ACCENT);

        const wchar_t* name = g_path[0] ? file_name_of(g_path) : L"Без имени";
        wchar_t tab_text[300];
        swprintf(tab_text, 300, L"%ls%ls", name, g_dirty ? L"  •" : L"");
        SelectObject(dc, g_ui_font);
        SetTextColor(dc, COLOR_TEXT);
        RECT tab_label = tab;
        tab_label.left += 14;
        tab_label.right -= 14;
        DrawTextW(dc, tab_text, -1, &tab_label,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        RECT output_header = { SIDEBAR_W, g_output_header_y, width,
                               g_output_header_y + OUTPUT_HEADER_H };
        fill_rect(dc, output_header, COLOR_BG);
        SelectObject(dc, g_title_font);
        SetTextColor(dc, COLOR_MUTED);
        RECT output_label = output_header;
        output_label.left += 14;
        DrawTextW(dc, L"КОНСОЛЬ", -1, &output_label,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        if (width > 1000) {
            SelectObject(dc, g_title_font);
            SetTextColor(dc, COLOR_ACCENT);
            RECT logo = { width - 92, 0, width - 14, TOOLBAR_H };
            DrawTextW(dc, L"ISKRA", -1, &logo,
                      DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }

        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_CTLCOLORSTATIC:
        if ((HWND)lparam == g_status) {
            SetTextColor((HDC)wparam, COLOR_MUTED);
            SetBkColor((HDC)wparam, COLOR_PANEL);
            return (LRESULT)g_panel_brush;
        }
        break;
    case WM_CTLCOLORLISTBOX:
        SetTextColor((HDC)wparam, COLOR_TEXT);
        SetBkColor((HDC)wparam, COLOR_PANEL);
        return (LRESULT)g_panel_brush;
    case WM_MEASUREITEM: {
        MEASUREITEMSTRUCT* measure = (MEASUREITEMSTRUCT*)lparam;
        if (measure->CtlID == ID_SIDEBAR) measure->itemHeight = 30;
        return 0;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* item = (DRAWITEMSTRUCT*)lparam;
        if (item->CtlID == ID_SIDEBAR) draw_sidebar_item(item);
        else draw_button(item);
        return 0;
    }
    case WM_SETFOCUS:
        SetFocus(g_editor);
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wparam);
        int code = HIWORD(wparam);
        if (id == ID_EDIT && code == EN_CHANGE) {
            if (!g_suppress) {
                g_dirty = true;
                set_title();
                SetTimer(hwnd, TIMER_HIGHLIGHT, 250, NULL);
                if (g_gutter) InvalidateRect(g_gutter, NULL, FALSE);
            }
            return 0;
        }
        if (id == ID_SIDEBAR && code == LBN_DBLCLK) {
            int index = (int)SendMessageW(g_sidebar, LB_GETCURSEL, 0, 0);
            if (index >= 0 && index < g_example_count && maybe_save())
                do_open_path(g_example_paths[index]);
            return 0;
        }
        switch (id) {
        case ID_MENU_FILE: show_popup(g_file_menu, GetDlgItem(hwnd, ID_MENU_FILE)); break;
        case ID_MENU_RUN: show_popup(g_run_menu, GetDlgItem(hwnd, ID_MENU_RUN)); break;
        case ID_MENU_EXAMPLES: show_popup(g_examples_menu, GetDlgItem(hwnd, ID_MENU_EXAMPLES)); break;
        case ID_MENU_HELP: show_popup(g_help_menu, GetDlgItem(hwnd, ID_MENU_HELP)); break;
        case ID_RUN: start_run(false); break;
        case ID_CHECK: start_run(true); break;
        case ID_STOP: stop_run(); break;
        case ID_CLEAR: output_clear(); break;
        case ID_NEW: do_new(); break;
        case ID_OPEN: do_open(); break;
        case ID_SAVE: do_save(); break;
        case ID_SAVEAS: do_save_as(); break;
        case ID_EXIT: SendMessageW(hwnd, WM_CLOSE, 0, 0); break;
        case ID_ABOUT:
            MessageBoxW(hwnd,
                L"Iskra IDE 0.1.0\n\n"
                L"Лёгкая среда для языка Iskra.\n"
                L"F5 — запуск, F6 — проверка, Ctrl+S — сохранение.\n\n"
                L"Интерпретатор: iskra.exe рядом с IDE.",
                L"О программе", MB_OK | MB_ICONINFORMATION);
            break;
        default:
            if (id >= ID_EXAMPLE_BASE && id < ID_EXAMPLE_BASE + g_example_count) {
                if (maybe_save()) do_open_path(g_example_paths[id - ID_EXAMPLE_BASE]);
            }
            break;
        }
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR* header = (NMHDR*)lparam;
        if (header->idFrom == ID_EDIT && header->code == EN_SELCHANGE) update_status();
        return 0;
    }
    case WM_TIMER:
        if (wparam == TIMER_HIGHLIGHT) {
            KillTimer(hwnd, TIMER_HIGHLIGHT);
            highlight_editor();
            if (g_gutter) InvalidateRect(g_gutter, NULL, FALSE);
        }
        return 0;
    case WM_APP_OUTPUT: {
        wchar_t* text = (wchar_t*)lparam;
        if (text) {
            output_append(text);
            free(text);
        }
        return 0;
    }
    case WM_APP_DONE: {
        DWORD exit_code = (DWORD)wparam;
        RunContext* ctx = (RunContext*)lparam;
        if (ctx) {
            DeleteFileW(ctx->temp_path);
            if (ctx->pipe) CloseHandle(ctx->pipe);
            if (ctx->process) CloseHandle(ctx->process);
            free(ctx);
        }
        if (g_thread) { CloseHandle(g_thread); g_thread = NULL; }
        g_process = NULL;
        set_running(false);
        wchar_t tail[128];
        swprintf(tail, 128, L"\n[код возврата: %lu]\n", (unsigned long)exit_code);
        output_append(tail);
        return 0;
    }
    case WM_CLOSE:
        if (g_running) {
            if (MessageBoxW(hwnd, L"Программа ещё выполняется. Остановить?",
                            L"Iskra IDE", MB_YESNO | MB_ICONQUESTION) != IDYES)
                return 0;
            stop_run();
        }
        if (maybe_save()) DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (g_process) TerminateProcess(g_process, 1);
        if (g_code_font) DeleteObject(g_code_font);
        if (g_ui_font) DeleteObject(g_ui_font);
        if (g_title_font) DeleteObject(g_title_font);
        if (g_bg_brush) DeleteObject(g_bg_brush);
        if (g_panel_brush) DeleteObject(g_panel_brush);
        if (g_editor_brush) DeleteObject(g_editor_brush);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

static void get_exe_dir(void) {
    GetModuleFileNameW(NULL, g_exe_dir, MAX_PATH);
    wchar_t* slash = wcsrchr(g_exe_dir, L'\\');
    if (slash) *slash = L'\0';
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR command_line, int show) {
    (void)previous;
    get_exe_dir();

    WNDCLASSEXW window_class;
    memset(&window_class, 0, sizeof(window_class));
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorW(NULL, IDC_ARROW);
    window_class.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    if (!window_class.hIcon) window_class.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    window_class.hIconSm = window_class.hIcon;
    window_class.lpszClassName = L"IskraIdeWindow";
    window_class.hbrBackground = NULL;
    if (!RegisterClassExW(&window_class)) return 1;

    WNDCLASSEXW gutter_class;
    memset(&gutter_class, 0, sizeof(gutter_class));
    gutter_class.cbSize = sizeof(gutter_class);
    gutter_class.style = CS_HREDRAW | CS_VREDRAW;
    gutter_class.lpfnWndProc = gutter_proc;
    gutter_class.hInstance = instance;
    gutter_class.hCursor = LoadCursorW(NULL, IDC_ARROW);
    gutter_class.lpszClassName = L"IskraGutter";
    gutter_class.hbrBackground = NULL;
    if (!RegisterClassExW(&gutter_class)) return 1;

    HWND hwnd = CreateWindowExW(0, L"IskraIdeWindow", L"Iskra IDE",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1180, 800,
        NULL, NULL, instance, NULL);
    if (!hwnd) return 1;

    apply_dark_title(hwnd);
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    if (command_line && command_line[0]) {
        wchar_t path[MAX_PATH];
        wcsncpy(path, command_line, MAX_PATH - 1);
        path[MAX_PATH - 1] = L'\0';
        if (path[0] == L'"') {
            memmove(path, path + 1, wcslen(path) * sizeof(wchar_t));
            wchar_t* quote = wcsrchr(path, L'"');
            if (quote) *quote = L'\0';
        }
        if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) do_open_path(path);
    }

    ACCEL entries[] = {
        { FVIRTKEY | FCONTROL, 'N', ID_NEW },
        { FVIRTKEY | FCONTROL, 'O', ID_OPEN },
        { FVIRTKEY | FCONTROL, 'S', ID_SAVE },
        { FVIRTKEY, VK_F5, ID_RUN },
        { FVIRTKEY, VK_F6, ID_CHECK },
        { FVIRTKEY | FSHIFT, VK_F5, ID_STOP }
    };
    HACCEL accelerators = CreateAcceleratorTableW(entries,
        (int)(sizeof(entries) / sizeof(entries[0])));

    MSG message;
    while (GetMessageW(&message, NULL, 0, 0) > 0) {
        if (accelerators && TranslateAcceleratorW(hwnd, accelerators, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (accelerators) DestroyAcceleratorTable(accelerators);
    return (int)message.wParam;
}
