#include "about.h"
#include "resource.h"
#include <shellapi.h>
#include <string>

namespace cato {

static const int ID_BTN_WEBSITE = 2001;
static const int ID_BTN_GITHUB = 2002;
static const int ID_BTN_CLOSE = 2003;
static HWND g_hwndAbout = NULL;
static HFONT g_hBtnFont = NULL;

void AboutWindow::openUrl(HWND hwnd, const wchar_t* url) {
    ShellExecuteW(hwnd, L"open", url, NULL, NULL, SW_SHOWNORMAL);
}

void AboutWindow::show(HWND parent) {
    (void)parent;
    if (g_hwndAbout && IsWindow(g_hwndAbout)) {
        if (IsIconic(g_hwndAbout)) ShowWindow(g_hwndAbout, SW_RESTORE);
        ShowWindow(g_hwndAbout, SW_SHOW);
        SetForegroundWindow(g_hwndAbout);
        return;
    }

    HINSTANCE hInst = GetModuleHandleW(NULL);
    // Use LR_SHARED so repeated opens never leak HICON handles
    HICON hIconBig = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED);
    HICON hIconSm = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    if (!hIconBig) hIconBig = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!hIconSm) hIconSm = hIconBig;

    static bool s_classRegistered = false;
    if (!s_classRegistered) {
        WNDCLASSEXW wc = {0};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.lpfnWndProc = wndProc;
        wc.hInstance = hInst;
        wc.hIcon = hIconBig;
        wc.hIconSm = hIconSm;
        wc.lpszClassName = L"CatoAboutDialogClass";
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        RegisterClassExW(&wc);
        s_classRegistered = true;
    }

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int x = (screenW - WIDTH) / 2;
    int y = (screenH - HEIGHT) / 2;

    HWND hwnd = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_TOPMOST | WS_EX_APPWINDOW,
        L"CatoAboutDialogClass",
        L"About Cato",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, WIDTH, HEIGHT,
        NULL, NULL, hInst, NULL
    );

    if (hwnd) {
        g_hwndAbout = hwnd;
        if (hIconBig) SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hIconBig);
        if (hIconSm) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIconSm);
        ShowWindow(hwnd, SW_SHOW);
        SetForegroundWindow(hwnd);
        UpdateWindow(hwnd);
    }
}

LRESULT CALLBACK AboutWindow::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            HINSTANCE hInst = GetModuleHandleW(NULL);
            if (!g_hBtnFont) {
                g_hBtnFont = CreateFontW(15, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, (DEFAULT_PITCH | FF_DONTCARE), L"Segoe UI");
            }

            // Button 1: Website
            HWND b1 = CreateWindowExW(
                0, L"BUTTON", L"Visit Website",
                WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                24, 225, 120, 36,
                hwnd, (HMENU)(INT_PTR)ID_BTN_WEBSITE, hInst, NULL
            );

            // Button 2: GitHub
            HWND b2 = CreateWindowExW(
                0, L"BUTTON", L"GitHub",
                WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                156, 225, 115, 36,
                hwnd, (HMENU)(INT_PTR)ID_BTN_GITHUB, hInst, NULL
            );

            // Button 3: Close
            HWND b3 = CreateWindowExW(
                0, L"BUTTON", L"Close",
                WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON,
                284, 225, 115, 36,
                hwnd, (HMENU)(INT_PTR)ID_BTN_CLOSE, hInst, NULL
            );
            if (g_hBtnFont) {
                if (b1) SendMessageW(b1, WM_SETFONT, (WPARAM)g_hBtnFont, TRUE);
                if (b2) SendMessageW(b2, WM_SETFONT, (WPARAM)g_hBtnFont, TRUE);
                if (b3) SendMessageW(b3, WM_SETFONT, (WPARAM)g_hBtnFont, TRUE);
            }
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);

            RECT clientRc;
            GetClientRect(hwnd, &clientRc);
            int width = clientRc.right - clientRc.left;
            int height = clientRc.bottom - clientRc.top;

            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBm = CreateCompatibleBitmap(hdc, width, height);
            HBITMAP oldBm = (HBITMAP)SelectObject(memDC, memBm);

            // Deep Navy Background (#0F172A)
            HBRUSH bgBrush = CreateSolidBrush(0x002A170F);
            FillRect(memDC, &clientRc, bgBrush);
            DeleteObject(bgBrush);

            // Inner Card Container
            RECT cardRc = { 16, 12, width - 16, 212 };
            HBRUSH cardBrush = CreateSolidBrush(0x0033221B);
            FillRect(memDC, &cardRc, cardBrush);
            DeleteObject(cardBrush);

            HPEN pen = CreatePen(PS_SOLID, 1, 0x00473228);
            HPEN oldPen = (HPEN)SelectObject(memDC, pen);
            HBRUSH nullBrush = (HBRUSH)GetStockObject(HOLLOW_BRUSH);
            HBRUSH oldBrush = (HBRUSH)SelectObject(memDC, nullBrush);
            RoundRect(memDC, cardRc.left, cardRc.top, cardRc.right, cardRc.bottom, 12, 12);
            SelectObject(memDC, oldPen);
            SelectObject(memDC, oldBrush);
            DeleteObject(pen);

            // Draw crisp 48x48 Cato App Icon in top-right of inner card
            HICON hCardIcon = (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 48, 48, LR_SHARED);
            if (!hCardIcon) hCardIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_APP_ICON));
            if (hCardIcon) {
                DrawIconEx(memDC, width - 76, 24, hCardIcon, 48, 48, 0, NULL, DI_NORMAL);
            }

            SetBkMode(memDC, TRANSPARENT);

            HFONT fontTitle = CreateFontW(24, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, (DEFAULT_PITCH | FF_DONTCARE), L"Segoe UI");
            HFONT fontBold = CreateFontW(15, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, (DEFAULT_PITCH | FF_DONTCARE), L"Segoe UI");
            HFONT fontRegular = CreateFontW(14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, (DEFAULT_PITCH | FF_DONTCARE), L"Segoe UI");

            // App Title + Tagline (using Win32 RGB() macro for exact COLORREF BGR layout)
            HFONT oldFont = (HFONT)SelectObject(memDC, fontTitle);
            SetTextColor(memDC, RGB(0xF8, 0xFA, 0xFC));
            RECT rcText = { 32, 22, width - 32, 52 };
            DrawTextW(memDC, L"Cato", -1, &rcText, DT_LEFT | DT_SINGLELINE);

            SelectObject(memDC, fontBold);
            SetTextColor(memDC, RGB(0xF4, 0x3F, 0x5E)); // Pink rose (#F43F5E)
            RECT rcTag = { 96, 26, width - 32, 52 };
            DrawTextW(memDC, L"Play & be happy :)", -1, &rcTag, DT_LEFT | DT_SINGLELINE);

            // Subtitle & Version
            SelectObject(memDC, fontRegular);
            SetTextColor(memDC, RGB(0x38, 0xBD, 0xF8)); // Sky blue (#38BDF8)
            RECT rcSub = { 32, 54, width - 32, 74 };
            DrawTextW(memDC, L"Your Desktop Cat Companion", -1, &rcSub, DT_LEFT | DT_SINGLELINE);

            SetTextColor(memDC, RGB(0x94, 0xA3, 0xB8)); // Slate-400 (#94A3B8)
            RECT rcVer = { 32, 76, width - 32, 96 };
            DrawTextW(memDC, L"Version 1.3.1 (Hardened Royal Edition)", -1, &rcVer, DT_LEFT | DT_SINGLELINE);

            // Developer attribution
            SelectObject(memDC, fontBold);
            SetTextColor(memDC, RGB(0xF8, 0xFA, 0xFC));
            RECT rcDev = { 32, 108, width - 32, 128 };
            DrawTextW(memDC, L"Developed by Abdur Rahaman Abdulla (CatHaxor)", -1, &rcDev, DT_LEFT | DT_SINGLELINE);

            // Links Info
            SelectObject(memDC, fontRegular);
            SetTextColor(memDC, RGB(0xCB, 0xD5, 0xE1)); // Slate-300 (#CBD5E1)
            RECT rcGh = { 32, 136, width - 32, 156 };
            DrawTextW(memDC, L"GitHub: @cathaxor (https://github.com/cathaxor)", -1, &rcGh, DT_LEFT | DT_SINGLELINE);

            RECT rcWeb = { 32, 158, width - 32, 178 };
            DrawTextW(memDC, L"Website: cathaxor.com (https://cathaxor.com)", -1, &rcWeb, DT_LEFT | DT_SINGLELINE);

            BitBlt(hdc, 0, 0, width, height, memDC, 0, 0, SRCCOPY);

            SelectObject(memDC, oldFont);
            DeleteObject(fontTitle);
            DeleteObject(fontBold);
            DeleteObject(fontRegular);
            SelectObject(memDC, oldBm);
            DeleteObject(memBm);
            DeleteDC(memDC);

            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_COMMAND: {
            int id = LOWORD(wParam);
            if (id == ID_BTN_WEBSITE) {
                openUrl(hwnd, L"https://cathaxor.com");
            } else if (id == ID_BTN_GITHUB) {
                openUrl(hwnd, L"https://github.com/cathaxor");
            } else if (id == ID_BTN_CLOSE) {
                DestroyWindow(hwnd);
            }
            return 0;
        }

        case WM_CLOSE: {
            DestroyWindow(hwnd);
            return 0;
        }

        case WM_DESTROY: {
            if (g_hBtnFont) {
                DeleteObject(g_hBtnFont);
                g_hBtnFont = NULL;
            }
            if (g_hwndAbout == hwnd) g_hwndAbout = NULL;
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace cato
