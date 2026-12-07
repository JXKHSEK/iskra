#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>

#define ID_LANG   101
#define ID_CLOSE  102
#define ID_PATH   103
#define ID_BROWSE 104
#define ID_INST   105

HWND hLang, hClose, hPath, hBrowse, hInst;
HFONT fTitle, fText, fBtn;
HBRUSH brBg, brEdit, brBtnDark, brBtnRed, brBtnGreen;
int lang = 0; // 0: RU, 1: EN
int done = 0;

void CreateShortcut(const wchar_t* target, const wchar_t* workDir, const wchar_t* lnkPath) {
    CoInitialize(NULL);
    IShellLinkW* psl = NULL;
    if (SUCCEEDED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void**)&psl))) {
        psl->lpVtbl->SetPath(psl, target);
        psl->lpVtbl->SetWorkingDirectory(psl, workDir);
        IPersistFile* ppf = NULL;
        if (SUCCEEDED(psl->lpVtbl->QueryInterface(psl, &IID_IPersistFile, (void**)&ppf))) {
            ppf->lpVtbl->Save(ppf, lnkPath, TRUE);
            ppf->lpVtbl->Release(ppf);
        }
        psl->lpVtbl->Release(psl);
    }
    CoUninitialize();
}

void DoInstall(HWND hwnd) {
    wchar_t dest[MAX_PATH];
    GetWindowTextW(hPath, dest, MAX_PATH);
    SHCreateDirectoryExW(NULL, dest, NULL);

    // Копируем файлы из папки files\ (или из текущей папки, если files\ нет)
    wchar_t cmd[1024];
    if (GetFileAttributesW(L"files") != INVALID_FILE_ATTRIBUTES) {
        swprintf(cmd, 1024, L"/c xcopy /E /I /Y \"files\\*\" \"%s\\\" >nul", dest);
    } else {
        swprintf(cmd, 1024, L"/c for %%I in (*) do if /I not \"%%I\"==\"IskraSetup.exe\" copy /Y \"%%I\" \"%s\\\" >nul & for /D %%D in (*) do xcopy /E /I /Y \"%%D\" \"%s\\%%D\\\" >nul", dest, dest);
    }
    SHELLEXECUTEINFOW sei = { sizeof(sei) };
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpFile = L"cmd.exe";
    sei.lpParameters = cmd;
    sei.nShow = SW_HIDE;
    if (ShellExecuteExW(&sei)) {
        WaitForSingleObject(sei.hProcess, INFINITE);
        CloseHandle(sei.hProcess);
    }

    // Создаём ярлык на рабочем столе
    wchar_t desk[MAX_PATH], lnk[MAX_PATH], target[MAX_PATH];
    SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, 0, desk);
    swprintf(lnk, MAX_PATH, L"%s\\Iskra IDE.lnk", desk);
    swprintf(target, MAX_PATH, L"%s\\iskra_ide.exe", dest);
    if (GetFileAttributesW(target) == INVALID_FILE_ATTRIBUTES) {
        swprintf(target, MAX_PATH, L"%s\\iskra.exe", dest);
    }
    CreateShortcut(target, dest, lnk);

    done = 1;
    SetWindowTextW(hInst, lang == 0 ? L"ГОТОВО • ЗАПУСТИТЬ IDE" : L"DONE • LAUNCH IDE");
    InvalidateRect(hwnd, NULL, TRUE);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        fTitle = CreateFontW(32, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        fText  = CreateFontW(18, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        fBtn   = CreateFontW(18, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

        brBg       = CreateSolidBrush(RGB(28, 20, 24));
        brEdit     = CreateSolidBrush(RGB(22, 22, 26));
        brBtnDark  = CreateSolidBrush(RGB(48, 46, 52));
        brBtnRed   = CreateSolidBrush(RGB(210, 42, 42));
        brBtnGreen = CreateSolidBrush(RGB(40, 170, 90));

        wchar_t defPath[MAX_PATH];
        SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, defPath);
        wcscat(defPath, L"\\IskraLang");

        hLang   = CreateWindowW(L"BUTTON", L"RU", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 515, 12, 48, 30, hwnd, (HMENU)ID_LANG, NULL, NULL);
        hClose  = CreateWindowW(L"BUTTON", L"X",  WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 570, 12, 36, 30, hwnd, (HMENU)ID_CLOSE, NULL, NULL);
        hPath   = CreateWindowW(L"EDIT", defPath, WS_VISIBLE | WS_CHILD | ES_AUTOHSCROLL, 28, 158, 455, 30, hwnd, (HMENU)ID_PATH, NULL, NULL);
        hBrowse = CreateWindowW(L"BUTTON", L"Обзор...", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 495, 155, 98, 34, hwnd, (HMENU)ID_BROWSE, NULL, NULL);
        hInst   = CreateWindowW(L"BUTTON", L"УСТАНОВИТЬ ЯЗЫК", WS_VISIBLE | WS_CHILD | BS_OWNERDRAW, 28, 255, 565, 52, hwnd, (HMENU)ID_INST, NULL, NULL);

        SendMessage(hPath, WM_SETFONT, (WPARAM)fText, TRUE);
        break;
    }
    case WM_NCHITTEST: {
        LRESULT hit = DefWindowProc(hwnd, msg, wp, lp);
        return (hit == HTCLIENT) ? HTCAPTION : hit; // Перетаскивание окна за фон
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wp;
        SetTextColor(hdc, RGB(255, 255, 255));
        SetBkColor(hdc, RGB(22, 22, 26));
        return (LRESULT)brEdit;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);

        // Тёмно-бордовый градиентный фон
        for (int y = 0; y < rc.bottom; y++) {
            float k = 1.0f - (float)y / rc.bottom;
            HBRUSH b = CreateSolidBrush(RGB((int)(20 + 36 * k), (int)(20 + 4 * k), (int)(24 + 6 * k)));
            RECT line = { 0, y, rc.right, y + 1 };
            FillRect(hdc, &line, b);
            DeleteObject(b);
        }

        // Рамка вокруг поля ввода
        RECT rEdit = { 26, 155, 485, 190 };
        FrameRect(hdc, &rEdit, brBtnDark);

        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, fTitle);
        SetTextColor(hdc, RGB(255, 255, 255));
        TextOutW(hdc, 28, 38, L"ISKRA LANG STUDIO", 17);

        SelectObject(hdc, fText);
        SetTextColor(hdc, RGB(225, 65, 65));
        const wchar_t* sub = lang == 0 ? L"Установщик языка • Не требует внешних DLL" : L"Language Installer • No external DLLs required";
        TextOutW(hdc, 28, 78, sub, wcslen(sub));

        SetTextColor(hdc, RGB(200, 200, 205));
        const wchar_t* lbl = lang == 0 ? L"Папка установки:" : L"Installation folder:";
        TextOutW(hdc, 28, 128, lbl, wcslen(lbl));

        EndPaint(hwnd, &ps);
        break;
    }
    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lp;
        HBRUSH br = brBtnDark;
        if (dis->CtlID == ID_INST) br = done ? brBtnGreen : brBtnRed;
        FillRect(dis->hDC, &dis->rcItem, br);

        SetBkMode(dis->hDC, TRANSPARENT);
        SetTextColor(dis->hDC, RGB(255, 255, 255));
        SelectObject(dis->hDC, (dis->CtlID == ID_INST) ? fBtn : fText);

        wchar_t buf[64];
        GetWindowTextW(dis->hwndItem, buf, 64);
        DrawTextW(dis->hDC, buf, -1, &dis->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return TRUE;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == ID_CLOSE) PostQuitMessage(0);
        else if (id == ID_LANG) {
            lang = 1 - lang;
            SetWindowTextW(hLang, lang == 0 ? L"RU" : L"EN");
            SetWindowTextW(hBrowse, lang == 0 ? L"Обзор..." : L"Browse...");
            if (done) SetWindowTextW(hInst, lang == 0 ? L"ГОТОВО • ЗАПУСТИТЬ IDE" : L"DONE • LAUNCH IDE");
            else SetWindowTextW(hInst, lang == 0 ? L"УСТАНОВИТЬ ЯЗЫК" : L"INSTALL LANGUAGE");
            InvalidateRect(hwnd, NULL, TRUE);
        }
        else if (id == ID_BROWSE) {
            BROWSEINFOW bi = { 0 };
            bi.hwndOwner = hwnd;
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
            if (pidl) {
                wchar_t path[MAX_PATH];
                if (SHGetPathFromIDListW(pidl, path)) {
                    wcscat(path, L"\\IskraLang");
                    SetWindowTextW(hPath, path);
                }
                CoTaskMemFree(pidl);
            }
        }
        else if (id == ID_INST) {
            if (!done) {
                SetWindowTextW(hInst, lang == 0 ? L"УСТАНОВКА..." : L"INSTALLING...");
                UpdateWindow(hInst);
                DoInstall(hwnd);
            } else {
                wchar_t dest[MAX_PATH], exe[MAX_PATH];
                GetWindowTextW(hPath, dest, MAX_PATH);
                swprintf(exe, MAX_PATH, L"%s\\iskra_ide.exe", dest);
                if (GetFileAttributesW(exe) == INVALID_FILE_ATTRIBUTES) swprintf(exe, MAX_PATH, L"%s\\iskra.exe", dest);
                ShellExecuteW(NULL, L"open", exe, NULL, dest, SW_SHOW);
                PostQuitMessage(0);
            }
        }
        break;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInstApp, HINSTANCE hPrev, PWSTR cmd, int show) {
    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstApp;
    wc.lpszClassName = L"IskraSetupWnd";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);

    int x = (GetSystemMetrics(SM_CXSCREEN) - 620) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - 350) / 2;
    HWND hwnd = CreateWindowW(L"IskraSetupWnd", L"Iskra Setup", WS_POPUP | WS_VISIBLE, x, y, 620, 350, NULL, NULL, hInstApp, NULL);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}
