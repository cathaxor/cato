#include "about.h"
#include "config.h"
#include "resource.h"
#include <windowsx.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <string>
#include <cmath>

namespace cato {

static const int ID_BTN_WEBSITE = 2001;
static const int ID_BTN_GITHUB  = 2002;
static const int ID_BTN_CLOSE   = 2003;

struct AboutTheme {
    COLORREF bg;
    COLORREF cardBg;
    COLORREF cardBorder;
    COLORREF cardHighlight;
    COLORREF accent;
    COLORREF accentHover;
    COLORREF rose;
    COLORREF sky;
    COLORREF textMain;
    COLORREF textSub;
    COLORREF btnBg;
    COLORREF btnHover;
    COLORREF btnBorder;
    bool isLight;
};

static AboutTheme getAboutTheme(const std::string& themeName) {
    if (themeName == "Pixel Light") {
        return {
            RGB(248, 250, 252), RGB(255, 255, 255), RGB(203, 213, 225), RGB(255, 255, 255),
            RGB(37, 99, 235), RGB(29, 78, 216), RGB(225, 29, 72), RGB(2, 132, 199),
            RGB(15, 23, 42), RGB(100, 116, 139), RGB(241, 245, 249), RGB(226, 232, 240), RGB(203, 213, 225),
            true
        };
    } else if (themeName == "Midnight Blue") {
        return {
            RGB(4, 9, 21), RGB(7, 14, 31), RGB(15, 26, 51), RGB(28, 48, 86),
            RGB(56, 189, 248), RGB(88, 200, 250), RGB(244, 63, 94), RGB(56, 189, 248),
            RGB(249, 250, 251), RGB(148, 163, 184), RGB(11, 23, 45), RGB(20, 38, 74), RGB(24, 44, 80),
            false
        };
    } else if (themeName == "Cyberpunk Neon") {
        return {
            RGB(18, 17, 26), RGB(29, 24, 38), RGB(64, 34, 47), RGB(104, 48, 82),
            RGB(236, 72, 153), RGB(244, 114, 182), RGB(244, 114, 182), RGB(56, 189, 248),
            RGB(253, 244, 255), RGB(244, 114, 182), RGB(38, 24, 42), RGB(56, 30, 58), RGB(88, 42, 68),
            false
        };
    }
    return {
        RGB(13, 18, 26), RGB(19, 26, 36), RGB(30, 40, 58), RGB(46, 62, 88),
        RGB(37, 99, 235), RGB(59, 130, 246), RGB(244, 63, 94), RGB(56, 189, 248),
        RGB(248, 250, 252), RGB(148, 163, 184), RGB(24, 33, 47), RGB(34, 47, 66), RGB(46, 62, 88),
        false
    };
}

struct AboutState {
    std::string themeName = "Pixel Dark";
    float dpiScale = 1.0f;
    int hoveredId = 0;
    bool trackingMouse = false;
    RECT rcWebsite = {0};
    RECT rcGithub = {0};
    RECT rcClose = {0};

    int sd(int v) const { return (int)std::round(v * dpiScale); }
};

static HWND g_hwndAbout = NULL;

static void applyAboutDarkMode(HWND hwnd, bool isLight) {
    BOOL darkMode = isLight ? FALSE : TRUE;
    if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkMode, sizeof(darkMode)))) {
        DwmSetWindowAttribute(hwnd, 19, &darkMode, sizeof(darkMode));
    }
}

void AboutWindow::openUrl(HWND hwnd, const wchar_t* url) {
    ShellExecuteW(hwnd, L"open", url, NULL, NULL, SW_SHOWNORMAL);
}

void AboutWindow::show(HWND parent) {
    (void)parent;
    if (g_hwndAbout && IsWindow(g_hwndAbout)) {
        AboutState* st = (AboutState*)GetWindowLongPtrW(g_hwndAbout, GWLP_USERDATA);
        if (st) {
            st->themeName = AppConfig::load().theme;
            applyAboutDarkMode(g_hwndAbout, getAboutTheme(st->themeName).isLight);
            InvalidateRect(g_hwndAbout, NULL, FALSE);
        }
        if (IsIconic(g_hwndAbout)) ShowWindow(g_hwndAbout, SW_RESTORE);
        ShowWindow(g_hwndAbout, SW_SHOW);
        SetForegroundWindow(g_hwndAbout);
        return;
    }

    HINSTANCE hInst = GetModuleHandleW(NULL);
    HICON hIconBig = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED);
    HICON hIconSm = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    if (!hIconBig) hIconBig = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!hIconSm) hIconSm = hIconBig;

    static bool s_classRegistered = false;
    if (!s_classRegistered) {
        WNDCLASSEXW wc = {};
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

    AboutState* st = new AboutState();
    st->themeName = AppConfig::load().theme;

    HDC screen = GetDC(NULL);
    if (screen) {
        int dpi = GetDeviceCaps(screen, LOGPIXELSX);
        ReleaseDC(NULL, screen);
        st->dpiScale = std::max(0.75f, (float)dpi / 96.0f);
    }

    int winW = st->sd(450);
    int winH = st->sd(310);
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int x = (screenW - winW) / 2;
    int y = (screenH - winH) / 2;

    HWND hwnd = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_TOPMOST | WS_EX_APPWINDOW,
        L"CatoAboutDialogClass",
        L"About Cato",
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, winW, winH,
        NULL, NULL, hInst, st
    );

    if (!hwnd) {
        delete st;
        return;
    }

    g_hwndAbout = hwnd;
    applyAboutDarkMode(hwnd, getAboutTheme(st->themeName).isLight);
    if (hIconBig) SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hIconBig);
    if (hIconSm) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIconSm);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    UpdateWindow(hwnd);
}

static void drawAboutRounded(HDC hdc, const RECT& rc, int rad, COLORREF fill, COLORREF border, COLORREF rim = 0) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, br);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, rad, rad);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(br);
    DeleteObject(pen);

    if (rim != 0 && (rc.right - rc.left) > rad * 2) {
        HPEN rimPen = CreatePen(PS_SOLID, 1, rim);
        HPEN oldRim = (HPEN)SelectObject(hdc, rimPen);
        MoveToEx(hdc, rc.left + rad / 2, rc.top + 1, NULL);
        LineTo(hdc, rc.right - rad / 2, rc.top + 1);
        SelectObject(hdc, oldRim);
        DeleteObject(rimPen);
    }
}

LRESULT CALLBACK AboutWindow::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    AboutState* st = (AboutState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_NCCREATE: {
            CREATESTRUCTW* cs = (CREATESTRUCTW*)lParam;
            st = (AboutState*)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_DPICHANGED: {
            RECT* prc = (RECT*)lParam;
            SetWindowPos(hwnd, NULL, prc->left, prc->top, prc->right - prc->left, prc->bottom - prc->top, SWP_NOZORDER | SWP_NOACTIVATE);
            if (st) {
                st->dpiScale = std::max(0.75f, (float)LOWORD(wParam) / 96.0f);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_SETCURSOR: {
            if (LOWORD(lParam) == HTCLIENT && st && st->hoveredId != 0) {
                SetCursor(LoadCursorW(NULL, IDC_HAND));
                return TRUE;
            }
            break;
        }

        case WM_MOUSEMOVE: {
            if (!st) return 0;
            if (!st->trackingMouse) {
                TRACKMOUSEEVENT tme = { sizeof(TRACKMOUSEEVENT), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                st->trackingMouse = true;
            }
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            int hit = 0;
            if (PtInRect(&st->rcWebsite, pt)) hit = ID_BTN_WEBSITE;
            else if (PtInRect(&st->rcGithub, pt)) hit = ID_BTN_GITHUB;
            else if (PtInRect(&st->rcClose, pt)) hit = ID_BTN_CLOSE;
            if (hit != st->hoveredId) {
                st->hoveredId = hit;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_MOUSELEAVE: {
            if (st) {
                st->trackingMouse = false;
                if (st->hoveredId != 0) {
                    st->hoveredId = 0;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            if (!st) return 0;
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            if (PtInRect(&st->rcWebsite, pt)) {
                openUrl(hwnd, L"https://cathaxor.com");
            } else if (PtInRect(&st->rcGithub, pt)) {
                openUrl(hwnd, L"https://github.com/cathaxor/cato");
            } else if (PtInRect(&st->rcClose, pt)) {
                DestroyWindow(hwnd);
            }
            return 0;
        }

        case WM_KEYDOWN: {
            if (wParam == VK_ESCAPE || wParam == VK_RETURN) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            if (!st) {
                EndPaint(hwnd, &ps);
                return 0;
            }

            RECT clientRc;
            GetClientRect(hwnd, &clientRc);
            int width = clientRc.right - clientRc.left;
            int height = clientRc.bottom - clientRc.top;
            if (width <= 0 || height <= 0) {
                EndPaint(hwnd, &ps);
                return 0;
            }

            AboutTheme pal = getAboutTheme(st->themeName);

            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBm = CreateCompatibleBitmap(hdc, width, height);
            HBITMAP oldBm = (HBITMAP)SelectObject(memDC, memBm);

            HBRUSH bgBrush = CreateSolidBrush(pal.bg);
            FillRect(memDC, &clientRc, bgBrush);
            DeleteObject(bgBrush);

            int pad = st->sd(16);
            int btnH = st->sd(36);
            int btnY = height - btnH - pad;
            RECT cardRc = { pad, st->sd(14), width - pad, btnY - st->sd(14) };
            drawAboutRounded(memDC, cardRc, st->sd(12), pal.cardBg, pal.cardBorder, pal.cardHighlight);

            // Crisp 48x48 Cato App Icon in top-right of card
            int iconSz = st->sd(48);
            HICON hCardIcon = (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, iconSz, iconSz, LR_SHARED);
            if (!hCardIcon) hCardIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_APP_ICON));
            if (hCardIcon) {
                DrawIconEx(memDC, cardRc.right - iconSz - st->sd(16), cardRc.top + st->sd(14), hCardIcon, iconSz, iconSz, 0, NULL, DI_NORMAL);
            }

            SetBkMode(memDC, TRANSPARENT);
            HFONT fontTitle = CreateFontW(st->sd(24), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, (DEFAULT_PITCH | FF_DONTCARE), L"Segoe UI");
            HFONT fontBold = CreateFontW(st->sd(14), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, (DEFAULT_PITCH | FF_DONTCARE), L"Segoe UI");
            HFONT fontRegular = CreateFontW(st->sd(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, (DEFAULT_PITCH | FF_DONTCARE), L"Segoe UI");
            HFONT fontSmall = CreateFontW(st->sd(12), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, (DEFAULT_PITCH | FF_DONTCARE), L"Segoe UI");

            int tx = cardRc.left + st->sd(18);
            HFONT oldFont = (HFONT)SelectObject(memDC, fontTitle);
            SetTextColor(memDC, pal.textMain);
            RECT rcText = { tx, cardRc.top + st->sd(12), cardRc.right - iconSz - st->sd(20), cardRc.top + st->sd(42) };
            DrawTextW(memDC, L"Cato", -1, &rcText, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

            SelectObject(memDC, fontBold);
            SetTextColor(memDC, pal.rose);
            RECT rcTag = { tx + st->sd(64), cardRc.top + st->sd(18), cardRc.right - iconSz - st->sd(20), cardRc.top + st->sd(40) };
            DrawTextW(memDC, L"Play & be happy :)", -1, &rcTag, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

            // Version pill badge
            RECT rcBadge = { tx, cardRc.top + st->sd(46), tx + st->sd(208), cardRc.top + st->sd(68) };
            drawAboutRounded(memDC, rcBadge, st->sd(10), pal.btnBg, pal.accent);
            SelectObject(memDC, fontSmall);
            SetTextColor(memDC, pal.sky);
            DrawTextW(memDC, L"v1.3.2 \u2022 Smooth Glass Edition", -1, &rcBadge, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

            SelectObject(memDC, fontBold);
            SetTextColor(memDC, pal.textMain);
            RECT rcDev = { tx, cardRc.top + st->sd(84), cardRc.right - st->sd(16), cardRc.top + st->sd(104) };
            DrawTextW(memDC, L"Developed by Abdur Rahaman Abdulla (CatHaxor)", -1, &rcDev, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

            SelectObject(memDC, fontRegular);
            SetTextColor(memDC, pal.textSub);
            RECT rcStack = { tx, cardRc.top + st->sd(106), cardRc.right - st->sd(16), cardRc.top + st->sd(124) };
            DrawTextW(memDC, L"Native C++20 \u2022 Win32 API \u2022 OpenGL \u2022 MIT License", -1, &rcStack, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

            SetTextColor(memDC, pal.sky);
            RECT rcGh = { tx, cardRc.top + st->sd(132), cardRc.right - st->sd(16), cardRc.top + st->sd(150) };
            DrawTextW(memDC, L"GitHub: github.com/cathaxor/cato", -1, &rcGh, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

            RECT rcWeb = { tx, cardRc.top + st->sd(152), cardRc.right - st->sd(16), cardRc.top + st->sd(170) };
            DrawTextW(memDC, L"Website: https://cathaxor.com", -1, &rcWeb, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

            // Custom-drawn Glass Buttons (Website, GitHub, Close)
            int gap = st->sd(10);
            int totalBtnW = width - 2 * pad - 2 * gap;
            int w1 = (int)(totalBtnW * 0.36f);
            int w2 = (int)(totalBtnW * 0.34f);
            int w3 = totalBtnW - w1 - w2;

            st->rcWebsite = { pad, btnY, pad + w1, btnY + btnH };
            st->rcGithub  = { st->rcWebsite.right + gap, btnY, st->rcWebsite.right + gap + w2, btnY + btnH };
            st->rcClose   = { st->rcGithub.right + gap, btnY, st->rcGithub.right + gap + w3, btnY + btnH };

            auto drawBtn = [&](const RECT& rc, const wchar_t* label, bool primary, int id) {
                bool hov = (st->hoveredId == id);
                COLORREF fill = primary ? (hov ? pal.accentHover : pal.accent) : (hov ? pal.btnHover : pal.btnBg);
                COLORREF brd  = primary ? pal.accentHover : (hov ? pal.accent : pal.btnBorder);
                COLORREF txt  = primary ? RGB(255, 255, 255) : pal.textMain;
                drawAboutRounded(memDC, rc, st->sd(8), fill, brd, primary ? pal.accentHover : pal.cardHighlight);
                SelectObject(memDC, primary ? fontBold : fontRegular);
                SetTextColor(memDC, txt);
                RECT trc = rc;
                DrawTextW(memDC, label, -1, &trc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            };

            drawBtn(st->rcWebsite, L"Visit Website", false, ID_BTN_WEBSITE);
            drawBtn(st->rcGithub,  L"GitHub Repo",   false, ID_BTN_GITHUB);
            drawBtn(st->rcClose,   L"Close",         true,  ID_BTN_CLOSE);

            BitBlt(hdc, 0, 0, width, height, memDC, 0, 0, SRCCOPY);

            SelectObject(memDC, oldFont);
            DeleteObject(fontTitle);
            DeleteObject(fontBold);
            DeleteObject(fontRegular);
            DeleteObject(fontSmall);
            SelectObject(memDC, oldBm);
            DeleteObject(memBm);
            DeleteDC(memDC);

            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_CLOSE: {
            DestroyWindow(hwnd);
            return 0;
        }

        case WM_DESTROY: {
            if (st) {
                delete st;
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            }
            if (g_hwndAbout == hwnd) g_hwndAbout = NULL;
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace cato
