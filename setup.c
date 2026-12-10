/*
 * Iskra Setup - a small, dependency-free Windows installer.
 *
 * The installer is a single borderless window drawn entirely with GDI:
 *   - a branded left panel with the spark icon and feature list,
 *   - a right column with the install path, shortcut options and a live
 *     progress bar while files are copied,
 *   - RU/EN switch, custom-drawn buttons and check boxes.
 *
 * Build (from the project root):
 *   windres assets\iskra.rc -O coff -o build\iskra_icon.o
 *   gcc -std=c11 -O2 -municode setup.c build\iskra_icon.o -o IskraSetup.exe ^
 *       -lole32 -loleaut32 -luuid -lshell32 -lgdi32 -luser32 -s
 */

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shlobj.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <stdint.h>
#include <math.h>

#define APP_VERSION L"0.1.0"

/* ---------------------------------------------------------------- colors */
#define C_BG        RGB(19, 19, 27)
#define C_TEXT      RGB(244, 244, 249)
#define C_SUB       RGB(158, 158, 180)
#define C_MUTED     RGB(108, 108, 130)
#define C_ACCENT    RGB(255, 138, 30)
#define C_ACCENT_HI RGB(255, 168, 78)
#define C_ACCENT_LO RGB(224, 108, 10)
#define C_ON_ACCENT RGB(32, 18, 4)
#define C_FIELD     RGB(31, 31, 45)
#define C_FIELD_BR  RGB(53, 53, 72)
#define C_BTN2      RGB(38, 38, 53)
#define C_BTN2_HI   RGB(49, 49, 68)
#define C_BTN2_BR   RGB(57, 57, 77)
#define C_PANEL_BOX RGB(27, 27, 39)
#define C_PANEL_BR  RGB(44, 44, 60)
#define C_OK        RGB(72, 208, 128)
#define C_BAD       RGB(240, 92, 92)

/* ------------------------------------------------------------- controls */
#define ID_CLOSE    101
#define ID_LANG     102
#define ID_BROWSE   103
#define ID_INSTALL  104
#define ID_SECONDARY 105
#define ID_CHK_DESK 106
#define ID_CHK_START 107
#define ID_PATH     108

enum { ST_OPTIONS = 0, ST_INSTALLING, ST_DONE, ST_FAILED };

enum { BTN_PRIMARY = 1, BTN_SECONDARY, BTN_GHOST, BTN_PILL, BTN_CLOSE };

typedef struct {
    int kind;
    int hover, pressed, disabled, checked;
    wchar_t text[160];
} UIControl;

typedef struct {
    const wchar_t* title;
    const wchar_t* subtitle;
    const wchar_t* installing;
    const wchar_t* installing_sub;
    const wchar_t* done;
    const wchar_t* done_sub;
    const wchar_t* failed;
    const wchar_t* path_label;
    const wchar_t* browse;
    const wchar_t* opt_desk;
    const wchar_t* opt_start;
    const wchar_t* install;
    const wchar_t* cancel;
    const wchar_t* launch;
    const wchar_t* open_folder;
    const wchar_t* close;
    const wchar_t* retry;
    const wchar_t* comp_label;
    const wchar_t* comp1;
    const wchar_t* comp2;
    const wchar_t* copying;
    const wchar_t* installed_to;
    const wchar_t* tagline;
    const wchar_t* features[3];
} Lang;

static const Lang LANGS[2] = {
    {
        L"Установка Iskra",
        L"Лёгкий язык, IDE и модули — без внешних DLL",
        L"Установка…",
        L"Копируем файлы в выбранную папку",
        L"Готово",
        L"Iskra установлена и готова к работе",
        L"Установка не завершена",
        L"ПАПКА УСТАНОВКИ",
        L"Обзор…",
        L"Создать ярлык на рабочем столе",
        L"Добавить в меню «Пуск»",
        L"Установить",
        L"Отмена",
        L"Запустить Iskra IDE",
        L"Открыть папку",
        L"Закрыть",
        L"Повторить",
        L"СОСТАВ УСТАНОВКИ",
        L"Интерпретатор iskra.exe и среда Iskra IDE",
        L"14 модулей · C++-плагины (120 функций) · Kotlin/JNI",
        L"Копирование файлов",
        L"Установлено в",
        L"язык программирования",
        { L"Windows 10 / 11 · x64", L"≈ 2 МБ · без DLL", L"C++ · Kotlin · Lua" }
    },
    {
        L"Set up Iskra",
        L"A small language, IDE and modules — no external DLLs",
        L"Installing…",
        L"Copying files into the selected folder",
        L"Done",
        L"Iskra is installed and ready to use",
        L"Setup did not finish",
        L"INSTALL LOCATION",
        L"Browse…",
        L"Create a desktop shortcut",
        L"Add to the Start menu",
        L"Install",
        L"Cancel",
        L"Launch Iskra IDE",
        L"Open folder",
        L"Close",
        L"Try again",
        L"WHAT GETS INSTALLED",
        L"The iskra.exe interpreter and the Iskra IDE",
        L"14 modules · C++ plugins (120 functions) · Kotlin/JNI",
        L"Copying files",
        L"Installed to",
        L"the programming language",
        { L"Windows 10 / 11 · x64", L"~2 MB · no DLLs", L"C++ · Kotlin · Lua" }
    }
};

/* --------------------------------------------------------------- globals */
static HINSTANCE g_inst;
static HWND g_hwnd;
static HWND g_primary, g_secondary, g_browse, g_close, g_lang_btn;
static HWND g_edit, g_chk_desk, g_chk_start;
static HICON g_icon;
static HFONT g_fTitle, g_fSub, g_fText, g_fSmall, g_fLabel, g_fBtn, g_fBrand;
static HBRUSH g_brField;
static HDC g_bgdc, g_memdc;
static HBITMAP g_bgbmp, g_membmp;
static int g_W, g_H, g_PANEL;
static double g_scale = 1.0;
static int g_lang = 0;
static int g_state = ST_OPTIONS;
static int g_opt_desk = 1, g_opt_start = 1;
static int g_progress = 0;
static int g_cancel = 0;
static int g_copy_errors = 0;
static int g_files_total = 0, g_files_done = 0;
static unsigned long long g_bytes_total = 0, g_bytes_done = 0;
static wchar_t g_status_file[160];
static wchar_t g_dest[MAX_PATH];
static wchar_t g_launch[MAX_PATH];
static wchar_t g_fail_message[512];

/* --------------------------------------------------------------- helpers */
static int S(int v) { return (int)(v * g_scale + 0.5); }

static void pump_messages(void)
{
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            g_cancel = 1;
            PostQuitMessage(0);
            return;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

static UIControl* ctl(HWND h)
{
    return (UIControl*)GetWindowLongPtrW(h, GWLP_USERDATA);
}

static void fill_round(HDC dc, RECT r, int rad, COLORREF color)
{
    HBRUSH brush = CreateSolidBrush(color);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, r.left, r.top, r.right, r.bottom, rad * 2, rad * 2);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(brush);
}

static void stroke_round(HDC dc, RECT r, int rad, COLORREF color, int width)
{
    HPEN pen = CreatePen(PS_SOLID, width, color);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, r.left, r.top, r.right, r.bottom, rad * 2, rad * 2);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    DeleteObject(pen);
}

static void fill_circle(HDC dc, int cx, int cy, int radius, COLORREF color)
{
    HBRUSH brush = CreateSolidBrush(color);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, GetStockObject(NULL_PEN));
    Ellipse(dc, cx - radius, cy - radius, cx + radius, cy + radius);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(brush);
}

static void draw_text(HDC dc, HFONT font, COLORREF color, const wchar_t* text,
                      RECT rc, UINT flags)
{
    SelectObject(dc, font);
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, text, -1, &rc, flags | DT_NOPREFIX);
}

static void draw_centered(HDC dc, HFONT font, COLORREF color, const wchar_t* text,
                          int x, int y, int w, int h, int tracking)
{
    RECT rc = { x, y, x + w, y + h };
    SelectObject(dc, font);
    SetTextCharacterExtra(dc, tracking);
    draw_text(dc, font, color, text, rc,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SetTextCharacterExtra(dc, 0);
}

/* ------------------------------------------------------------ background */
static void build_background(void)
{
    int x, y;
    uint32_t* px;
    BITMAPINFO bmi;
    HDC screen = GetDC(NULL);

    g_bgdc = CreateCompatibleDC(screen);
    g_bgbmp = CreateCompatibleBitmap(screen, g_W, g_H);
    SelectObject(g_bgdc, g_bgbmp);

    g_memdc = CreateCompatibleDC(screen);
    g_membmp = CreateCompatibleBitmap(screen, g_W, g_H);
    SelectObject(g_memdc, g_membmp);
    ReleaseDC(NULL, screen);

    px = (uint32_t*)malloc((size_t)g_W * (size_t)g_H * sizeof(uint32_t));
    if (!px) return;

    {
        int cx = g_PANEL / 2;
        int cy = S(128);
        double rad = (double)S(152);
        int glow_x = g_W - S(30);
        int glow_y = -S(150);
        double glow_r = (double)S(250);
        int violet_x = S(70);
        int violet_y = g_H - S(70);
        double violet_r = (double)S(135);

        for (y = 0; y < g_H; y++) {
            double t = (double)y / (double)(g_H - 1);
            int base_r = (int)(21.0 + (17.0 - 21.0) * t);
            int base_g = (int)(21.0 + (17.0 - 21.0) * t);
            int base_b = (int)(30.0 + (24.0 - 30.0) * t);

            for (x = 0; x < g_W; x++) {
                int r, g, b;
                if (x < g_PANEL) {
                    double dx, dy, d, k;
                    r = (int)(24.0 + (15.0 - 24.0) * t);
                    g = (int)(24.0 + (15.0 - 24.0) * t);
                    b = (int)(37.0 + (23.0 - 37.0) * t);

                    dx = (double)(x - cx) / rad;
                    dy = (double)(y - cy) / (rad * 0.92);
                    d = sqrt(dx * dx + dy * dy);
                    if (d < 1.0) {
                        k = pow(1.0 - d, 2.6) * 0.62;
                        r += (int)((255 - r) * k);
                        g += (int)((150 - g) * k);
                        b += (int)((58 - b) * k);
                    }

                    dx = (double)(x - violet_x) / violet_r;
                    dy = (double)(y - violet_y) / violet_r;
                    d = sqrt(dx * dx + dy * dy);
                    if (d < 1.0) {
                        k = pow(1.0 - d, 2.8) * 0.24;
                        r += (int)((74 - r) * k);
                        g += (int)((84 - g) * k);
                        b += (int)((196 - b) * k);
                    }
                } else {
                    double dx, dy, d, k;
                    r = base_r;
                    g = base_g;
                    b = base_b;

                    dx = (double)(x - glow_x) / glow_r;
                    dy = (double)(y - glow_y) / glow_r;
                    d = sqrt(dx * dx + dy * dy);
                    if (d < 1.0) {
                        k = pow(1.0 - d, 3.0) * 0.13;
                        r += (int)((255 - r) * k);
                        g += (int)((128 - g) * k);
                        b += (int)((44 - b) * k);
                    }
                }

                if (r < 0) r = 0; else if (r > 255) r = 255;
                if (g < 0) g = 0; else if (g > 255) g = 255;
                if (b < 0) b = 0; else if (b > 255) b = 255;

                /* DIB rows are bottom-up. */
                px[(size_t)(g_H - 1 - y) * g_W + x] =
                    ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
            }
        }
    }

    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = g_W;
    bmi.bmiHeader.biHeight = g_H;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(g_bgdc, 0, 0, g_W, g_H, 0, 0, 0, g_H, px,
                      &bmi, DIB_RGB_COLORS);
    free(px);

    {
        RECT sep = { g_PANEL, 0, g_PANEL + S(1), g_H };
        HBRUSH brush = CreateSolidBrush(RGB(40, 40, 56));
        FillRect(g_bgdc, &sep, brush);
        DeleteObject(brush);
    }
}
/* ------------------------------------------------------- custom drawing */
static void paint_button(HWND h, UIControl* c)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc;
    COLORREF fill, border, text;
    int rad;

    GetClientRect(h, &rc);
    {
        HBRUSH bg = CreateSolidBrush(C_BG);
        FillRect(dc, &rc, bg);
        DeleteObject(bg);
    }
    if (!c) { EndPaint(h, &ps); return; }
    rc.right -= 1;
    rc.bottom -= 1;

    if (c->kind == BTN_PRIMARY) {
        rad = S(12);
        if (c->disabled) {
            fill = RGB(48, 48, 62); border = fill; text = RGB(126, 126, 146);
        } else if (c->pressed) {
            fill = C_ACCENT_LO; border = fill; text = C_ON_ACCENT;
        } else if (c->hover) {
            fill = C_ACCENT_HI; border = fill; text = C_ON_ACCENT;
        } else {
            fill = C_ACCENT; border = fill; text = C_ON_ACCENT;
        }
        fill_round(dc, rc, rad, fill);
    } else if (c->kind == BTN_SECONDARY) {
        rad = S(11);
        fill = c->hover ? C_BTN2_HI : C_BTN2;
        border = c->hover ? RGB(68, 68, 90) : C_BTN2_BR;
        text = C_TEXT;
        fill_round(dc, rc, rad, fill);
        stroke_round(dc, rc, rad, border, 1);
    } else if (c->kind == BTN_PILL) {
        rad = S(15);
        fill = c->hover ? RGB(44, 44, 62) : RGB(31, 31, 45);
        border = c->hover ? RGB(72, 72, 96) : RGB(56, 56, 76);
        text = c->hover ? C_TEXT : C_SUB;
        fill_round(dc, rc, rad, fill);
        stroke_round(dc, rc, rad, border, 1);
    } else if (c->kind == BTN_CLOSE) {
        rad = S(8);
        fill = c->hover ? RGB(64, 34, 42) : C_BG;
        text = c->hover ? RGB(255, 184, 184) : C_SUB;
        fill_round(dc, rc, rad, fill);
    } else {
        rad = S(8);
        fill = c->hover ? RGB(40, 40, 54) : C_BG;
        text = c->hover ? C_TEXT : C_SUB;
        fill_round(dc, rc, rad, fill);
    }
    (void)border;

    SetBkMode(dc, TRANSPARENT);
    if (c->kind == BTN_CLOSE) {
        int cx = (rc.left + rc.right) / 2;
        int cy = (rc.top + rc.bottom) / 2;
        int r = S(7);
        HPEN pen = CreatePen(PS_SOLID, S(2), text);
        HGDIOBJ old = SelectObject(dc, pen);
        MoveToEx(dc, cx - r, cy - r, NULL);
        LineTo(dc, cx + r + 1, cy + r + 1);
        MoveToEx(dc, cx + r, cy - r, NULL);
        LineTo(dc, cx - r - 1, cy + r + 1);
        SelectObject(dc, old);
        DeleteObject(pen);
    } else {
        HFONT font = (c->kind == BTN_PILL) ? g_fSmall : g_fBtn;
        draw_text(dc, font, text, c->text, rc,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    EndPaint(h, &ps);
}

static void paint_check(HWND h, UIControl* c)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc, tr, box_r;
    HBRUSH bg;
    int box;
    COLORREF fill, border;

    GetClientRect(h, &rc);
    bg = CreateSolidBrush(C_BG);
    FillRect(dc, &rc, bg);
    DeleteObject(bg);
    if (!c) { EndPaint(h, &ps); return; }

    box = S(20);
    box_r.left = 0;
    box_r.top = (rc.bottom - box) / 2;
    box_r.right = box;
    box_r.bottom = box_r.top + box;

    fill = c->checked ? C_ACCENT : (c->hover ? RGB(38, 38, 54) : C_FIELD);
    border = c->checked ? C_ACCENT : (c->hover ? RGB(78, 78, 102) : RGB(60, 60, 80));
    fill_round(dc, box_r, S(6), fill);
    stroke_round(dc, box_r, S(6), border, S(1));

    if (c->checked) {
        int u = box;
        int x0 = box_r.left;
        int y0 = box_r.top;
        HPEN pen = CreatePen(PS_SOLID, S(2), C_ON_ACCENT);
        HGDIOBJ old = SelectObject(dc, pen);
        MoveToEx(dc, x0 + u * 26 / 100, y0 + u * 52 / 100, NULL);
        LineTo(dc, x0 + u * 43 / 100, y0 + u * 69 / 100);
        LineTo(dc, x0 + u * 75 / 100, y0 + u * 32 / 100);
        SelectObject(dc, old);
        DeleteObject(pen);
    }

    tr.left = box + S(12);
    tr.top = 0;
    tr.right = rc.right;
    tr.bottom = rc.bottom;
    draw_text(dc, g_fText, c->hover ? C_TEXT : RGB(222, 222, 232), c->text, tr,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    EndPaint(h, &ps);
}

/* ---------------------------------------------------------- custom procs */
static LRESULT CALLBACK BtnProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    UIControl* c = ctl(h);
    switch (msg) {
    case WM_CREATE:
        SetWindowLongPtrW(h, GWLP_USERDATA,
                          (LONG_PTR)((CREATESTRUCTW*)lp)->lpCreateParams);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEMOVE:
        if (c && !c->hover) {
            TRACKMOUSEEVENT tme;
            c->hover = 1;
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = h;
            tme.dwHoverTime = 0;
            TrackMouseEvent(&tme);
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_MOUSELEAVE:
        if (c) {
            c->hover = 0;
            c->pressed = 0;
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_LBUTTONDOWN:
        if (c && !c->disabled) {
            c->pressed = 1;
            SetCapture(h);
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (c && c->pressed) {
            RECT rc;
            POINT pt;
            c->pressed = 0;
            ReleaseCapture();
            InvalidateRect(h, NULL, FALSE);
            pt.x = GET_X_LPARAM(lp);
            pt.y = GET_Y_LPARAM(lp);
            GetClientRect(h, &rc);
            if (PtInRect(&rc, pt)) {
                SendMessageW(GetParent(h), WM_COMMAND,
                             MAKEWPARAM(GetDlgCtrlID(h), BN_CLICKED), (LPARAM)h);
            }
        }
        return 0;
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(NULL, IDC_HAND));
        return TRUE;
    case WM_PAINT:
        paint_button(h, c);
        return 0;
    case WM_DESTROY:
        if (c) {
            free(c);
            SetWindowLongPtrW(h, GWLP_USERDATA, 0);
        }
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static LRESULT CALLBACK CheckProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    UIControl* c = ctl(h);
    switch (msg) {
    case WM_CREATE:
        SetWindowLongPtrW(h, GWLP_USERDATA,
                          (LONG_PTR)((CREATESTRUCTW*)lp)->lpCreateParams);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEMOVE:
        if (c && !c->hover) {
            TRACKMOUSEEVENT tme;
            c->hover = 1;
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = h;
            tme.dwHoverTime = 0;
            TrackMouseEvent(&tme);
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_MOUSELEAVE:
        if (c) {
            c->hover = 0;
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_LBUTTONDOWN:
        if (c) {
            c->checked = !c->checked;
            InvalidateRect(h, NULL, FALSE);
            SendMessageW(GetParent(h), WM_COMMAND,
                         MAKEWPARAM(GetDlgCtrlID(h), BN_CLICKED), (LPARAM)h);
        }
        return 0;
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(NULL, IDC_HAND));
        return TRUE;
    case WM_PAINT:
        paint_check(h, c);
        return 0;
    case WM_DESTROY:
        if (c) {
            free(c);
            SetWindowLongPtrW(h, GWLP_USERDATA, 0);
        }
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static HWND make_button(HWND parent, int id, int kind, int x, int y, int w, int h)
{
    UIControl* c = (UIControl*)calloc(1, sizeof(UIControl));
    if (!c) return NULL;
    c->kind = kind;
    return CreateWindowExW(0, L"IskraBtn", L"", WS_CHILD | WS_VISIBLE,
                           x, y, w, h, parent, (HMENU)(INT_PTR)id, g_inst, c);
}

static HWND make_check(HWND parent, int id, int x, int y, int w, int h)
{
    UIControl* c = (UIControl*)calloc(1, sizeof(UIControl));
    if (!c) return NULL;
    c->checked = 1;
    return CreateWindowExW(0, L"IskraCheck", L"", WS_CHILD | WS_VISIBLE,
                           x, y, w, h, parent, (HMENU)(INT_PTR)id, g_inst, c);
}

static void set_btn(HWND h, const wchar_t* text, int kind, int disabled)
{
    UIControl* c = ctl(h);
    if (!c) return;
    c->kind = kind;
    c->disabled = disabled;
    wcsncpy(c->text, text, 159);
    c->text[159] = 0;
    InvalidateRect(h, NULL, FALSE);
}

static void set_check(HWND h, const wchar_t* text)
{
    UIControl* c = ctl(h);
    if (!c) return;
    wcsncpy(c->text, text, 159);
    c->text[159] = 0;
    InvalidateRect(h, NULL, FALSE);
}

static int check_checked(HWND h)
{
    UIControl* c = ctl(h);
    return c ? c->checked : 0;
}

/* ---------------------------------------------------------- panel paint */
static void paint_left(HDC dc)
{
    const Lang* L = &LANGS[g_lang];
    int icon = S(104);
    int i;

    if (g_icon) {
        DrawIconEx(dc, (g_PANEL - icon) / 2, S(76), g_icon, icon, icon,
                   0, NULL, DI_NORMAL);
    }

    draw_centered(dc, g_fBrand, C_TEXT, L"ISKRA", 0, S(198), g_PANEL, S(46), S(5));
    draw_centered(dc, g_fSmall, C_SUB, L->tagline, 0, S(246), g_PANEL, S(22), 0);

    {
        int y = S(282);
        HPEN pen = CreatePen(PS_SOLID, S(1), RGB(46, 46, 62));
        HGDIOBJ old = SelectObject(dc, pen);
        MoveToEx(dc, g_PANEL / 2 - S(48), y, NULL);
        LineTo(dc, g_PANEL / 2 + S(48), y);
        SelectObject(dc, old);
        DeleteObject(pen);
    }

    for (i = 0; i < 3; i++) {
        int y = S(306) + i * S(28);
        RECT r;
        fill_circle(dc, S(58), y + S(10), S(3), C_ACCENT);
        r.left = S(72);
        r.top = y;
        r.right = g_PANEL - S(16);
        r.bottom = y + S(20);
        draw_text(dc, g_fSmall, RGB(206, 206, 220), L->features[i], r,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    {
        wchar_t version[64];
        _snwprintf(version, 63, L"v%s", APP_VERSION);
        version[63] = 0;
        draw_centered(dc, g_fSmall, C_MUTED, version, 0, g_H - S(42),
                      g_PANEL, S(20), 0);
    }
}

static void paint_right(HDC dc)
{
    const Lang* L = &LANGS[g_lang];
    const wchar_t* title;
    const wchar_t* sub;
    RECT r;

    switch (g_state) {
    case ST_INSTALLING: title = L->installing; sub = L->installing_sub; break;
    case ST_DONE:       title = L->done;       sub = L->done_sub;       break;
    case ST_FAILED:     title = L->failed;     sub = g_fail_message;    break;
    default:            title = L->title;      sub = L->subtitle;       break;
    }

    r.left = S(304); r.top = S(50); r.right = S(728); r.bottom = S(98);
    draw_text(dc, g_fTitle, C_TEXT, title, r,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    r.top = S(100); r.bottom = S(130);
    draw_text(dc, g_fSub, C_SUB, sub, r,
              DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);

    if (g_state == ST_OPTIONS) {
        RECT frame, box;

        r.left = S(304); r.top = S(138); r.right = S(728); r.bottom = S(158);
        SetTextCharacterExtra(dc, S(1));
        draw_text(dc, g_fLabel, C_MUTED, L->path_label, r,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SetTextCharacterExtra(dc, 0);

        frame.left = S(304); frame.top = S(164);
        frame.right = S(612); frame.bottom = S(212);
        fill_round(dc, frame, S(10), C_FIELD);
        stroke_round(dc, frame, S(10), C_FIELD_BR, S(1));

        r.left = S(304); r.top = S(322); r.right = S(728); r.bottom = S(342);
        SetTextCharacterExtra(dc, S(1));
        draw_text(dc, g_fLabel, C_MUTED, L->comp_label, r,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SetTextCharacterExtra(dc, 0);

        box.left = S(304); box.top = S(348);
        box.right = S(728); box.bottom = S(418);
        fill_round(dc, box, S(12), C_PANEL_BOX);
        stroke_round(dc, box, S(12), C_PANEL_BR, S(1));

        r.left = S(320); r.top = S(356); r.right = S(712); r.bottom = S(380);
        draw_text(dc, g_fText, RGB(226, 226, 236), L->comp1, r,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        r.left = S(320); r.top = S(382); r.right = S(712); r.bottom = S(404);
        draw_text(dc, g_fSmall, C_SUB, L->comp2, r,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (g_state == ST_INSTALLING) {
        wchar_t pct[24];
        int track_x = S(304);
        int track_w = S(424);
        int track_y = S(376);
        int track_h = S(8);
        RECT track, fillr;
        int fw = (int)((long long)track_w * g_progress / 1000);

        r.left = S(304); r.top = S(346); r.right = S(600); r.bottom = S(368);
        draw_text(dc, g_fText, C_TEXT, L->copying, r,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        _snwprintf(pct, 23, L"%d%%", g_progress / 10);
        pct[23] = 0;
        r.left = S(620); r.right = S(728);
        draw_text(dc, g_fSmall, C_ACCENT, pct, r,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

        track.left = track_x; track.right = track_x + track_w;
        track.top = track_y; track.bottom = track_y + track_h;
        fill_round(dc, track, track_h / 2, C_FIELD);
        if (fw > 0) {
            fillr = track;
            fillr.right = track.left + fw;
            if (fillr.right - fillr.left < track_h)
                fillr.right = fillr.left + track_h;
            if (fillr.right > track.right) fillr.right = track.right;
            fill_round(dc, fillr, track_h / 2, C_ACCENT);
        }

        r.left = S(304); r.top = S(392); r.right = S(650); r.bottom = S(414);
        draw_text(dc, g_fSmall, C_SUB, g_status_file, r,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        _snwprintf(pct, 23, L"%d / %d", g_files_done, g_files_total);
        pct[23] = 0;
        r.left = S(650); r.right = S(728);
        draw_text(dc, g_fSmall, C_MUTED, pct, r,
                  DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    } else {
        RECT box;
        int cxp = S(340), cyp = S(383), crad = S(15);

        box.left = S(304); box.top = S(348);
        box.right = S(728); box.bottom = S(418);
        fill_round(dc, box, S(12), C_PANEL_BOX);
        stroke_round(dc, box, S(12), C_PANEL_BR, S(1));

        if (g_state == ST_DONE) {
            HPEN pen;
            HGDIOBJ old;
            fill_circle(dc, cxp, cyp, crad, RGB(30, 64, 46));
            pen = CreatePen(PS_SOLID, S(2), C_OK);
            old = SelectObject(dc, pen);
            MoveToEx(dc, cxp - S(6), cyp, NULL);
            LineTo(dc, cxp - S(1), cyp + S(5));
            LineTo(dc, cxp + S(7), cyp - S(5));
            SelectObject(dc, old);
            DeleteObject(pen);

            r.left = S(366); r.top = S(356); r.right = S(712); r.bottom = S(378);
            draw_text(dc, g_fSmall, C_SUB, L->installed_to, r,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            r.left = S(366); r.top = S(378); r.right = S(712); r.bottom = S(404);
            draw_text(dc, g_fText, C_TEXT, g_dest, r,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            HPEN pen;
            HGDIOBJ old;
            fill_circle(dc, cxp, cyp, crad, RGB(72, 32, 36));
            pen = CreatePen(PS_SOLID, S(2), C_BAD);
            old = SelectObject(dc, pen);
            MoveToEx(dc, cxp - S(6), cyp - S(6), NULL);
            LineTo(dc, cxp + S(6), cyp + S(6));
            MoveToEx(dc, cxp + S(6), cyp - S(6), NULL);
            LineTo(dc, cxp - S(6), cyp + S(6));
            SelectObject(dc, old);
            DeleteObject(pen);

            r.left = S(366); r.top = S(354); r.right = S(712); r.bottom = S(410);
            draw_text(dc, g_fSmall, RGB(230, 186, 190), g_fail_message, r,
                      DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);
        }
    }

    r.left = S(304); r.top = g_H - S(38); r.right = S(728); r.bottom = g_H - S(16);
    draw_text(dc, g_fSmall, C_MUTED,
              L"Iskra " APP_VERSION L" · MIT · github.com/JXKHSEK/iskra", r,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static void paint_ui(HDC dc)
{
    if (g_bgdc) BitBlt(dc, 0, 0, g_W, g_H, g_bgdc, 0, 0, SRCCOPY);
    paint_left(dc);
    paint_right(dc);
}
/* ---------------------------------------------------------- state / text */
static void set_state(int s);

static const wchar_t* tr(const wchar_t* ru, const wchar_t* en)
{
    return g_lang ? en : ru;
}

static void set_fail(const wchar_t* message)
{
    wcsncpy(g_fail_message, message, 511);
    g_fail_message[511] = 0;
    set_state(ST_FAILED);
}

static void trim_inplace(wchar_t* s)
{
    wchar_t* p = s;
    size_t n;
    while (*p == L' ' || *p == L'\t' || *p == L'"') p++;
    if (p != s) memmove(s, p, (wcslen(p) + 1) * sizeof(wchar_t));
    n = wcslen(s);
    while (n > 0) {
        wchar_t c = s[n - 1];
        if (c == L' ' || c == L'\t' || c == L'"') s[--n] = 0;
        else break;
    }
}

static void normalize_path(wchar_t* s)
{
    size_t i, n = wcslen(s);
    for (i = 0; s[i]; i++) {
        if (s[i] == L'/') s[i] = L'\\';
    }
    while (n > 3 && s[n - 1] == L'\\') s[--n] = 0;
}

/* ------------------------------------------------------------- shortcuts */
static void make_link(const wchar_t* folder, const wchar_t* target,
                      const wchar_t* workdir)
{
    wchar_t lnk[MAX_PATH];
    IShellLinkW* link = NULL;
    IPersistFile* file = NULL;

    _snwprintf(lnk, MAX_PATH - 1, L"%s\\Iskra IDE.lnk", folder);
    lnk[MAX_PATH - 1] = 0;

    if (SUCCEEDED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
                                   &IID_IShellLinkW, (void**)&link))) {
        link->lpVtbl->SetPath(link, target);
        link->lpVtbl->SetWorkingDirectory(link, workdir);
        link->lpVtbl->SetDescription(link, L"Iskra IDE");
        if (SUCCEEDED(link->lpVtbl->QueryInterface(link, &IID_IPersistFile,
                                                   (void**)&file))) {
            file->lpVtbl->Save(file, lnk, TRUE);
            file->lpVtbl->Release(file);
        }
        link->lpVtbl->Release(link);
    }
}

static void create_shortcuts(void)
{
    wchar_t target[MAX_PATH];
    wchar_t dir[MAX_PATH];

    _snwprintf(target, MAX_PATH - 1, L"%s\\iskra_ide.exe", g_dest);
    target[MAX_PATH - 1] = 0;
    if (GetFileAttributesW(target) == INVALID_FILE_ATTRIBUTES) {
        _snwprintf(target, MAX_PATH - 1, L"%s\\iskra.exe", g_dest);
        target[MAX_PATH - 1] = 0;
    }
    if (GetFileAttributesW(target) == INVALID_FILE_ATTRIBUTES) return;

    wcsncpy(g_launch, target, MAX_PATH - 1);
    g_launch[MAX_PATH - 1] = 0;

    if (g_opt_desk &&
        SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, 0, dir) == S_OK) {
        make_link(dir, target, g_dest);
    }

    if (g_opt_start &&
        SHGetFolderPathW(NULL, CSIDL_PROGRAMS, NULL, 0, dir) == S_OK) {
        wchar_t menu[MAX_PATH];
        _snwprintf(menu, MAX_PATH - 1, L"%s\\Iskra", dir);
        menu[MAX_PATH - 1] = 0;
        SHCreateDirectoryExW(NULL, menu, NULL);
        make_link(menu, target, g_dest);
    }
}

static void launch_ide(void)
{
    if (g_launch[0]) {
        ShellExecuteW(NULL, L"open", g_launch, NULL, g_dest, SW_SHOWNORMAL);
    }
    PostQuitMessage(0);
}

static void open_folder(void)
{
    if (g_dest[0]) {
        ShellExecuteW(NULL, L"open", g_dest, NULL, NULL, SW_SHOWNORMAL);
    }
}

/* ----------------------------------------------------------- file copy */
static void progress_tick(const wchar_t* name)
{
    long long total = g_files_total > 0 ? g_files_total : 1;
    RECT r;

    g_progress = (int)((long long)g_files_done * 1000 / total);
    if (g_progress > 1000) g_progress = 1000;

    if (name) {
        wcsncpy(g_status_file, name, 159);
        g_status_file[159] = 0;
    }

    r.left = S(304); r.top = S(340); r.right = S(728); r.bottom = S(422);
    InvalidateRect(g_hwnd, &r, FALSE);
    UpdateWindow(g_hwnd);
    pump_messages();
}

static void count_tree(const wchar_t* dir, int depth)
{
    wchar_t spec[MAX_PATH * 2];
    WIN32_FIND_DATAW fd;
    HANDLE h;

    _snwprintf(spec, MAX_PATH * 2 - 1, L"%s\\*", dir);
    spec[MAX_PATH * 2 - 1] = 0;
    h = FindFirstFileW(spec, &fd);
    if (h == INVALID_HANDLE_VALUE) return;

    do {
        wchar_t path[MAX_PATH * 2];
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        if (depth == 0 && _wcsicmp(fd.cFileName, L"IskraSetup.exe") == 0) continue;

        _snwprintf(path, MAX_PATH * 2 - 1, L"%s\\%s", dir, fd.cFileName);
        path[MAX_PATH * 2 - 1] = 0;

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            count_tree(path, depth + 1);
        } else {
            g_files_total++;
            g_bytes_total += ((unsigned long long)fd.nFileSizeHigh << 32)
                             | fd.nFileSizeLow;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static int copy_tree(const wchar_t* src, const wchar_t* dst, int skip_setup)
{
    wchar_t spec[MAX_PATH * 2];
    WIN32_FIND_DATAW fd;
    HANDLE h;
    int ok = 1;

    _snwprintf(spec, MAX_PATH * 2 - 1, L"%s\\*", src);
    spec[MAX_PATH * 2 - 1] = 0;
    h = FindFirstFileW(spec, &fd);
    if (h == INVALID_HANDLE_VALUE) return 1;

    do {
        wchar_t s[MAX_PATH * 2], d[MAX_PATH * 2];
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        if (g_cancel) { ok = 0; break; }

        _snwprintf(s, MAX_PATH * 2 - 1, L"%s\\%s", src, fd.cFileName);
        s[MAX_PATH * 2 - 1] = 0;
        _snwprintf(d, MAX_PATH * 2 - 1, L"%s\\%s", dst, fd.cFileName);
        d[MAX_PATH * 2 - 1] = 0;

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            SHCreateDirectoryExW(NULL, d, NULL);
            if (!copy_tree(s, d, 0)) { ok = 0; break; }
        } else {
            if (skip_setup && _wcsicmp(fd.cFileName, L"IskraSetup.exe") == 0)
                continue;
            g_files_done++;
            g_bytes_done += ((unsigned long long)fd.nFileSizeHigh << 32)
                            | fd.nFileSizeLow;
            if (!CopyFileW(s, d, FALSE)) g_copy_errors++;
            progress_tick(fd.cFileName);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return ok;
}

/* -------------------------------------------------------------- install */
static void start_install(void)
{
    wchar_t dest[MAX_PATH];
    wchar_t src[MAX_PATH];
    wchar_t exe[MAX_PATH];
    wchar_t* slash;
    int rc;
    DWORD attrs;

    GetWindowTextW(g_edit, dest, MAX_PATH);
    trim_inplace(dest);

    if (!dest[0]) {
        set_fail(tr(L"Укажите папку установки.",
                    L"Choose an install folder."));
        return;
    }

    wcsncpy(g_dest, dest, MAX_PATH - 1);
    g_dest[MAX_PATH - 1] = 0;
    normalize_path(g_dest);

    attrs = GetFileAttributesW(g_dest);
    if (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        set_fail(tr(L"Этот путь указывает на файл, а не на папку.",
                    L"That path points to a file, not a folder."));
        return;
    }

    rc = SHCreateDirectoryExW(NULL, g_dest, NULL);
    if (rc != ERROR_SUCCESS && rc != ERROR_ALREADY_EXISTS) {
        set_fail(tr(L"Не удалось создать папку установки.",
                    L"Could not create the install folder."));
        return;
    }

    GetModuleFileNameW(NULL, exe, MAX_PATH);
    slash = wcsrchr(exe, L'\\');
    if (slash) *slash = 0;
    _snwprintf(src, MAX_PATH - 1, L"%s\\files", exe);
    src[MAX_PATH - 1] = 0;
    if (GetFileAttributesW(src) == INVALID_FILE_ATTRIBUTES) {
        wcsncpy(src, exe, MAX_PATH - 1);
        src[MAX_PATH - 1] = 0;
    }

    g_files_total = 0;
    g_files_done = 0;
    g_bytes_total = 0;
    g_bytes_done = 0;
    g_copy_errors = 0;
    g_cancel = 0;
    g_progress = 0;
    g_status_file[0] = 0;
    g_launch[0] = 0;

    count_tree(src, 0);
    if (g_files_total == 0) {
        set_fail(tr(L"В установщике нет файлов для копирования.",
                    L"The installer has no files to copy."));
        return;
    }

    set_state(ST_INSTALLING);
    progress_tick(L"");

    if (!copy_tree(src, g_dest, 1) || g_cancel) {
        set_fail(tr(L"Установка отменена. Можно попробовать снова.",
                    L"Installation cancelled. You can try again."));
        return;
    }

    if (g_copy_errors > 0) {
        wchar_t msg[512];
        _snwprintf(msg, 511,
                   tr(L"Не удалось скопировать файлов: %d. Возможно, они заняты другой программой.",
                      L"%d files could not be copied. They may be locked by another program."),
                   g_copy_errors);
        msg[511] = 0;
        set_fail(msg);
        return;
    }

    create_shortcuts();
    set_state(ST_DONE);
}

/* ---------------------------------------------------------------- state */
static void set_state(int s)
{
    const Lang* L = &LANGS[g_lang];
    int options;

    g_state = s;
    options = (s == ST_OPTIONS);

    ShowWindow(g_edit, options ? SW_SHOW : SW_HIDE);
    ShowWindow(g_browse, options ? SW_SHOW : SW_HIDE);
    ShowWindow(g_chk_desk, options ? SW_SHOW : SW_HIDE);
    ShowWindow(g_chk_start, options ? SW_SHOW : SW_HIDE);

    if (s == ST_OPTIONS) {
        MoveWindow(g_primary, S(304), S(442), S(424), S(52), TRUE);
        set_btn(g_primary, L->install, BTN_PRIMARY, 0);
        ShowWindow(g_secondary, SW_HIDE);
    } else if (s == ST_INSTALLING) {
        MoveWindow(g_primary, S(304), S(442), S(424), S(52), TRUE);
        set_btn(g_primary, L->cancel, BTN_SECONDARY, 0);
        ShowWindow(g_secondary, SW_HIDE);
    } else if (s == ST_DONE) {
        MoveWindow(g_secondary, S(304), S(442), S(208), S(52), TRUE);
        MoveWindow(g_primary, S(520), S(442), S(208), S(52), TRUE);
        set_btn(g_secondary, L->open_folder, BTN_SECONDARY, 0);
        set_btn(g_primary, L->launch, BTN_PRIMARY, 0);
        ShowWindow(g_secondary, SW_SHOW);
    } else {
        MoveWindow(g_secondary, S(304), S(442), S(208), S(52), TRUE);
        MoveWindow(g_primary, S(520), S(442), S(208), S(52), TRUE);
        set_btn(g_secondary, L->close, BTN_SECONDARY, 0);
        set_btn(g_primary, L->retry, BTN_PRIMARY, 0);
        ShowWindow(g_secondary, SW_SHOW);
    }
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void apply_texts(void)
{
    const Lang* L = &LANGS[g_lang];
    set_btn(g_browse, L->browse, BTN_SECONDARY, 0);
    set_btn(g_lang_btn, g_lang ? L"RU" : L"EN", BTN_PILL, 0);
    set_check(g_chk_desk, L->opt_desk);
    set_check(g_chk_start, L->opt_start);
    set_state(g_state);
}

static void create_fonts(void)
{
    g_fTitle = CreateFontW(-S(31), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0,
                           DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fSub = CreateFontW(-S(17), 0, 0, 0, FW_NORMAL, 0, 0, 0,
                         DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                         CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fText = CreateFontW(-S(16), 0, 0, 0, FW_NORMAL, 0, 0, 0,
                          DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fSmall = CreateFontW(-S(14), 0, 0, 0, FW_NORMAL, 0, 0, 0,
                           DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fLabel = CreateFontW(-S(12), 0, 0, 0, FW_BOLD, 0, 0, 0,
                           DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fBtn = CreateFontW(-S(17), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0,
                         DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                         CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    g_fBrand = CreateFontW(-S(40), 0, 0, 0, FW_BOLD, 0, 0, 0,
                           DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

static void destroy_resources(void)
{
    if (g_bgdc) { DeleteDC(g_bgdc); g_bgdc = NULL; }
    if (g_memdc) { DeleteDC(g_memdc); g_memdc = NULL; }
    if (g_bgbmp) { DeleteObject(g_bgbmp); g_bgbmp = NULL; }
    if (g_membmp) { DeleteObject(g_membmp); g_membmp = NULL; }
    if (g_brField) { DeleteObject(g_brField); g_brField = NULL; }
    if (g_fTitle) DeleteObject(g_fTitle);
    if (g_fSub) DeleteObject(g_fSub);
    if (g_fText) DeleteObject(g_fText);
    if (g_fSmall) DeleteObject(g_fSmall);
    if (g_fLabel) DeleteObject(g_fLabel);
    if (g_fBtn) DeleteObject(g_fBtn);
    if (g_fBrand) DeleteObject(g_fBrand);
}

/* ----------------------------------------------------------- main window */
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        wchar_t def_path[MAX_PATH];
        size_t used;

        g_hwnd = hwnd;
        create_fonts();
        g_brField = CreateSolidBrush(C_FIELD);

        g_W = S(760);
        g_H = S(560);
        g_PANEL = S(272);
        build_background();

        g_icon = (HICON)LoadImageW(g_inst, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                   S(104), S(104), LR_DEFAULTCOLOR);
        if (!g_icon) g_icon = LoadIconW(NULL, IDI_APPLICATION);

        def_path[0] = 0;
        if (SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, def_path) != S_OK) {
            wcscpy(def_path, L"C:");
        }
        used = wcslen(def_path);
        wcsncat(def_path, L"\\IskraLang", MAX_PATH - used - 1);
        def_path[MAX_PATH - 1] = 0;

        g_edit = CreateWindowExW(0, L"EDIT", def_path,
                                 WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                 S(316), S(173), S(284), S(30),
                                 hwnd, (HMENU)(INT_PTR)ID_PATH, g_inst, NULL);
        SendMessageW(g_edit, WM_SETFONT, (WPARAM)g_fText, TRUE);

        g_lang_btn = make_button(hwnd, ID_LANG, BTN_PILL,
                             S(620), S(14), S(48), S(30));
        g_close = make_button(hwnd, ID_CLOSE, BTN_CLOSE,
                              S(692), S(14), S(36), S(30));
        g_browse = make_button(hwnd, ID_BROWSE, BTN_SECONDARY,
                               S(620), S(164), S(108), S(48));
        g_primary = make_button(hwnd, ID_INSTALL, BTN_PRIMARY,
                                S(304), S(442), S(424), S(52));
        g_secondary = make_button(hwnd, ID_SECONDARY, BTN_SECONDARY,
                                  S(304), S(442), S(208), S(52));
        g_chk_desk = make_check(hwnd, ID_CHK_DESK,
                                S(304), S(232), S(424), S(28));
        g_chk_start = make_check(hwnd, ID_CHK_START,
                                 S(304), S(266), S(424), S(28));

        apply_texts();
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        if (g_memdc) {
            paint_ui(g_memdc);
            BitBlt(dc, 0, 0, g_W, g_H, g_memdc, 0, 0, SRCCOPY);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_CTLCOLOREDIT: {
        HDC dc = (HDC)wp;
        SetTextColor(dc, C_TEXT);
        SetBkColor(dc, C_FIELD);
        return (LRESULT)g_brField;
    }
    case WM_NCHITTEST: {
        POINT pt;
        pt.x = GET_X_LPARAM(lp);
        pt.y = GET_Y_LPARAM(lp);
        ScreenToClient(hwnd, &pt);
        if (pt.y >= 0 && pt.y < S(58) && pt.x < S(600)) return HTCAPTION;
        return HTCLIENT;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) {
            if (g_state == ST_INSTALLING) g_cancel = 1;
            else PostQuitMessage(0);
        }
        break;
    case WM_CLOSE:
        if (g_state == ST_INSTALLING) {
            g_cancel = 1;
            return 0;
        }
        DestroyWindow(hwnd);
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == ID_CLOSE) {
            if (g_state == ST_INSTALLING) g_cancel = 1;
            else PostQuitMessage(0);
        } else if (id == ID_LANG) {
            g_lang = 1 - g_lang;
            apply_texts();
        } else if (id == ID_BROWSE) {
            BROWSEINFOW bi;
            LPITEMIDLIST pidl;
            memset(&bi, 0, sizeof(bi));
            bi.hwndOwner = hwnd;
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            pidl = SHBrowseForFolderW(&bi);
            if (pidl) {
                wchar_t path[MAX_PATH];
                if (SHGetPathFromIDListW(pidl, path)) {
                    wchar_t full[MAX_PATH];
                    wchar_t* base = wcsrchr(path, L'\\');
                    base = base ? base + 1 : path;
                    if (_wcsicmp(base, L"Iskra") == 0) {
                        wcsncpy(full, path, MAX_PATH - 1);
                    } else {
                        _snwprintf(full, MAX_PATH - 1, L"%s\\Iskra", path);
                    }
                    full[MAX_PATH - 1] = 0;
                    SetWindowTextW(g_edit, full);
                }
                CoTaskMemFree(pidl);
            }
        } else if (id == ID_CHK_DESK) {
            g_opt_desk = check_checked(g_chk_desk);
        } else if (id == ID_CHK_START) {
            g_opt_start = check_checked(g_chk_start);
        } else if (id == ID_SECONDARY) {
            if (g_state == ST_DONE) open_folder();
            else PostQuitMessage(0);
        } else if (id == ID_INSTALL) {
            if (g_state == ST_INSTALLING) g_cancel = 1;
            else if (g_state == ST_OPTIONS) start_install();
            else if (g_state == ST_DONE) launch_ide();
            else if (g_state == ST_FAILED) set_state(ST_OPTIONS);
        }
        break;
    }
    case WM_DESTROY:
        destroy_resources();
        if (g_icon) { DestroyIcon(g_icon); g_icon = NULL; }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show)
{
    WNDCLASSEXW wc;
    MSG msg;
    HDC screen;
    int dpi, x, y, w, h;

    (void)prev;
    (void)cmd;
    (void)show;
    g_inst = inst;

    SetProcessDPIAware();
    screen = GetDC(NULL);
    dpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(NULL, screen);
    if (dpi <= 0) dpi = 96;
    g_scale = (double)dpi / 96.0;

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    g_lang = ((GetUserDefaultUILanguage() & 0x3FF) == 0x19) ? 0 : 1;

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_DROPSHADOW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    if (!wc.hIcon) wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wc.hIconSm = wc.hIcon;
    wc.lpszClassName = L"IskraSetupWnd";
    if (!RegisterClassExW(&wc)) return 1;

    {
        WNDCLASSEXW custom;
        memset(&custom, 0, sizeof(custom));
        custom.cbSize = sizeof(custom);
        custom.hInstance = inst;
        custom.hCursor = LoadCursorW(NULL, IDC_HAND);
        custom.lpfnWndProc = BtnProc;
        custom.lpszClassName = L"IskraBtn";
        RegisterClassExW(&custom);

        memset(&custom, 0, sizeof(custom));
        custom.cbSize = sizeof(custom);
        custom.hInstance = inst;
        custom.hCursor = LoadCursorW(NULL, IDC_HAND);
        custom.lpfnWndProc = CheckProc;
        custom.lpszClassName = L"IskraCheck";
        RegisterClassExW(&custom);
    }

    w = S(760);
    h = S(560);
    x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;

    {
        HWND hwnd = CreateWindowExW(WS_EX_APPWINDOW, L"IskraSetupWnd",
                                    L"Iskra Setup", WS_POPUP | WS_VISIBLE,
                                    x, y, w, h, NULL, NULL, inst, NULL);
        if (!hwnd) return 1;

        /* Round the corners on Windows 11; gracefully ignore older systems. */
        {
            HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
            if (dwm) {
                typedef HRESULT (WINAPI *DwmSetAttr)(HWND, DWORD, LPCVOID, DWORD);
                DwmSetAttr set_attr =
                    (DwmSetAttr)GetProcAddress(dwm, "DwmSetWindowAttribute");
                if (set_attr) {
                    DWORD corner = 2;              /* DWMWCP_ROUND */
                    COLORREF border = RGB(42, 42, 58);
                    set_attr(hwnd, 33, &corner, sizeof(corner));
                    set_attr(hwnd, 34, &border, sizeof(border));
                }
            }
        }
    }

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    CoUninitialize();
    return 0;
}

