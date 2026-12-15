#include "settings_window.h"
#include "resource.h"
#include "companion.h"
#include "cat_graphics.h"
#include "log.h"
#include "skin_manager.h"
#include <windowsx.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <vector>
#include <string>
#include <sstream>
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace cato {

static std::wstring utf8ToWideUi(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
    if (len <= 0) return L"";
    std::wstring out(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), out.data(), len);
    return out;
}

static std::string wideToUtf8Ui(const std::wstring& ws) {
    if (ws.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), NULL, 0, NULL, NULL);
    if (len <= 0) return "";
    std::string out(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), out.data(), len, NULL, NULL);
    return out;
}

static void applyWindowDarkTitleBar(HWND hwnd, const std::string& themeName) {
    BOOL darkMode = (themeName != "Pixel Light") ? TRUE : FALSE;
    if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkMode, sizeof(darkMode)))) {
        DwmSetWindowAttribute(hwnd, 19, &darkMode, sizeof(darkMode));
    }
}

enum class SettingsTab {
    General = 0,
    Behavior,
    Cursor,
    Toys,
    Emotions,
    Appearance,
    DayNight,
    Sounds,
    Reminders,
    Updates,
    Advanced
};

struct ThemePalette {
    COLORREF bg;
    COLORREF sidebar;
    COLORREF sidebarBorder;
    COLORREF accent;
    COLORREF accentHover;
    COLORREF cardBg;
    COLORREF cardBorder;
    COLORREF cardHighlight;
    COLORREF textMain;
    COLORREF textSub;
    COLORREF btnBg;
    COLORREF btnBorder;
    COLORREF btnHover;
};

static ThemePalette getThemePalette(const std::string& themeName) {
    if (themeName == "Pixel Light") {
        return {
            RGB(248, 250, 252), // bg (#F8FAFC)
            RGB(241, 245, 249), // sidebar (#F1F5F9)
            RGB(203, 213, 225), // sidebarBorder (#CBD5E1)
            RGB(37, 99, 235),   // accent (#2563EB)
            RGB(29, 78, 216),   // accentHover (#1D4ED8)
            RGB(255, 255, 255), // cardBg (#FFFFFF)
            RGB(226, 232, 240), // cardBorder (#E2E8F0)
            RGB(255, 255, 255), // cardHighlight
            RGB(15, 23, 42),    // textMain (#0F172A)
            RGB(100, 116, 139), // textSub (#64748B)
            RGB(241, 245, 249), // btnBg (#F1F5F9)
            RGB(203, 213, 225), // btnBorder (#CBD5E1)
            RGB(226, 232, 240)  // btnHover (#E2E8F0)
        };
    } else if (themeName == "Midnight Blue") {
        return {
            RGB(4, 9, 21),      // bg (#040915)
            RGB(2, 5, 13),      // sidebar (#02050D)
            RGB(16, 30, 56),    // sidebarBorder
            RGB(56, 189, 248),  // accent (#38BDF8)
            RGB(88, 200, 250),  // accentHover
            RGB(7, 14, 31),     // cardBg (#070E1F)
            RGB(15, 26, 51),    // cardBorder (#0F1A33)
            RGB(28, 46, 84),    // cardHighlight
            RGB(249, 250, 251), // textMain (#F9FAFB)
            RGB(148, 163, 184), // textSub (#94A3B8)
            RGB(11, 20, 42),    // btnBg
            RGB(24, 40, 74),    // btnBorder
            RGB(18, 32, 62)     // btnHover
        };
    } else if (themeName == "Cyberpunk Neon") {
        return {
            RGB(18, 17, 26),    // bg
            RGB(10, 9, 16),     // sidebar
            RGB(38, 24, 46),    // sidebarBorder
            RGB(236, 72, 153),  // accent (#EC4899 neon pink)
            RGB(244, 114, 182), // accentHover
            RGB(29, 24, 38),    // cardBg
            RGB(64, 34, 58),    // cardBorder
            RGB(94, 48, 86),    // cardHighlight
            RGB(253, 244, 255), // textMain (#FDF4FF)
            RGB(244, 114, 182), // textSub (#F472B6)
            RGB(34, 24, 44),    // btnBg
            RGB(74, 38, 68),    // btnBorder
            RGB(52, 30, 62)     // btnHover
        };
    }

    // Default: Pixel Dark (Refined Frosted Obsidian Glass — exact RGB values!)
    return {
        RGB(13, 18, 26),    // bg (#0D121A)
        RGB(8, 13, 18),     // sidebar (#080D12)
        RGB(22, 32, 46),    // sidebarBorder
        RGB(37, 99, 235),   // accent (#2563EB electric royal blue)
        RGB(59, 130, 246),  // accentHover (#3B82F6)
        RGB(19, 26, 36),    // cardBg (#131A24)
        RGB(30, 42, 60),    // cardBorder (#1E2A3C)
        RGB(48, 64, 88),    // cardHighlight (1px top specular rim)
        RGB(248, 250, 252), // textMain (#F8FAFC)
        RGB(148, 163, 184), // textSub (#94A3B8 cool slate-400!)
        RGB(19, 26, 36),    // btnBg (#131A24)
        RGB(36, 50, 70),    // btnBorder
        RGB(28, 38, 54)     // btnHover
    };
}

enum ControlId {
    ID_NONE = 0,

    // Tabs 10..20
    ID_TAB_GENERAL = 10,
    ID_TAB_BEHAVIOR,
    ID_TAB_CURSOR,
    ID_TAB_TOYS,
    ID_TAB_EMOTIONS,
    ID_TAB_APPEARANCE,
    ID_TAB_DAYNIGHT,
    ID_TAB_SOUNDS,
    ID_TAB_REMINDERS,
    ID_TAB_UPDATES,
    ID_TAB_ADVANCED,

    // General 100..
    ID_GEN_START_WINDOWS = 100,
    ID_GEN_KEEP_ON_TOP,
    ID_GEN_WINDOW_SITTING,
    ID_GEN_PET_NAME_FIELD,
    ID_GEN_THEME_FIELD,
    ID_GEN_LANGUAGE_FIELD,
    ID_GEN_RESET,

    // Behavior 200..
    ID_BEH_AUTONOMOUS_MASTER = 200,
    ID_BEH_MOV_DESKTOP,
    ID_BEH_MOV_SITTING,
    ID_BEH_MOV_ROAM,
    ID_BEH_MODE_BALANCED,
    ID_BEH_MODE_PLAYFUL,
    ID_BEH_MODE_SLEEPING,
    ID_BEH_AUTO_WALK,
    ID_BEH_RANDOM_ACT,
    ID_BEH_AUTO_JUMP,
    ID_BEH_PARACHUTE_TOGGLE,
    ID_BEH_IDLE_ANIM,
    ID_BEH_DESKTOP_ROAM,
    ID_BEH_SPD_07,
    ID_BEH_SPD_10,
    ID_BEH_SPD_15,
    ID_BEH_SPD_20,
    ID_BEH_ROAM_05,
    ID_BEH_ROAM_10,
    ID_BEH_ROAM_20,
    ID_BEH_JUMP_05,
    ID_BEH_JUMP_10,
    ID_BEH_JUMP_20,
    ID_BEH_PARACHUTE_TRIGGER,
    ID_BEH_RESET,

    // Cursor Interaction 250..
    ID_CUR_MASTER = 250,
    ID_CUR_MODE_DISABLED,
    ID_CUR_MODE_LOOK,
    ID_CUR_MODE_FOLLOW,
    ID_CUR_MODE_CHASE,
    ID_CUR_MODE_INSTANT,
    ID_CUR_DIST_TIGHT,
    ID_CUR_DIST_CLOSE,
    ID_CUR_DIST_SAFE,
    ID_CUR_DIST_FAR,
    ID_CUR_SPD_GENTLE,
    ID_CUR_SPD_NORMAL,
    ID_CUR_SPD_AGILE,
    ID_CUR_SPD_INSTANT,
    ID_CUR_ONLY_VISIBLE,
    ID_CUR_RESET,

    // Toy Interaction 270..
    ID_TOY_MASTER = 270,
    ID_TOY_TYPE_NONE,
    ID_TOY_TYPE_YARN,
    ID_TOY_TYPE_RED,
    ID_TOY_TYPE_FEATHER,
    ID_TOY_TYPE_LASER,
    ID_TOY_AUTO_PLAY,
    ID_TOY_PHYSICS,
    ID_TOY_BOUNCE_LOW,
    ID_TOY_BOUNCE_MED,
    ID_TOY_BOUNCE_HIGH,
    ID_TOY_FREQ_RELAXED,
    ID_TOY_FREQ_NORMAL,
    ID_TOY_FREQ_ACTIVE,
    ID_TOY_BTN_SPAWN,
    ID_TOY_BTN_CLEAR,
    ID_TOY_RESET,

    // Emotions 290..
    ID_EMO_MASTER = 290,
    ID_EMO_INTENSITY_SUBTLE,
    ID_EMO_INTENSITY_NORMAL,
    ID_EMO_INTENSITY_EXPRESSIVE,
    ID_EMO_AUTO_CHANGE,
    ID_EMO_DUR_2S,
    ID_EMO_DUR_3S,
    ID_EMO_DUR_5S,
    ID_EMO_TRIGGER_HAPPY,
    ID_EMO_TRIGGER_CURIOUS,
    ID_EMO_TRIGGER_SLEEPY,
    ID_EMO_TRIGGER_EXCITED,
    ID_EMO_TRIGGER_ANNOYED,
    ID_EMO_TRIGGER_RELAXED,
    ID_EMO_TRIGGER_SURPRISED,
    ID_EMO_RESET,

    // Appearance & Skins 320..
    ID_APP_MASTER = 320,
    ID_APP_BREED_CLASSIC,
    ID_APP_BREED_GINGER,
    ID_APP_BREED_TUXEDO,
    ID_APP_BREED_CALICO,
    ID_APP_BREED_BLACK,
    ID_APP_BREED_SIAMESE,
    ID_APP_ACC_NONE,
    ID_APP_ACC_TOPHAT,
    ID_APP_ACC_SUNGLASSES,
    ID_APP_ACC_PARTYHAT,
    ID_APP_ACC_BEANIE,
    ID_APP_ACC_BOWTIE,
    ID_APP_ACC_CROWN,
    ID_APP_SCALE_1,
    ID_APP_SCALE_2,
    ID_APP_SCALE_3,
    ID_APP_SCALE_4,
    ID_APP_QUAL_60,
    ID_APP_QUAL_30,
    ID_APP_OPAC_100,
    ID_APP_OPAC_90,
    ID_APP_OPAC_75,
    ID_APP_OPAC_60,
    ID_APP_BTN_OPEN_SKINS,
    ID_APP_BTN_REFRESH_SKINS,
    ID_APP_BTN_RESTORE_DEFAULT_SKIN,
    ID_APP_RESET,

    // Day & Night 360..
    ID_DN_MASTER = 360,
    ID_DN_MODE_NORMAL,
    ID_DN_MODE_AUTO,
    ID_DN_MODE_DAY,
    ID_DN_MODE_NIGHT,
    ID_DN_START_DAY_6,
    ID_DN_START_DAY_7,
    ID_DN_START_DAY_8,
    ID_DN_START_NIGHT_19,
    ID_DN_START_NIGHT_20,
    ID_DN_START_NIGHT_21,
    ID_DN_START_NIGHT_22,
    ID_DN_BEHAVIOR_ADJUST,
    ID_DN_SLEEP_BEHAVIOR,
    ID_DN_VISUAL_EFFECTS,
    ID_DN_RESET,

    // Sounds 400..
    ID_SND_ENABLE = 400,
    ID_SND_VOL_0,
    ID_SND_VOL_30,
    ID_SND_VOL_70,
    ID_SND_VOL_100,
    ID_SND_TOGGLE_MEOW,
    ID_SND_TOGGLE_PURR,
    ID_SND_TOGGLE_CHIRP,
    ID_SND_TOGGLE_JUMP,
    ID_SND_TOGGLE_SNORE,
    ID_SND_TOGGLE_HISS,
    ID_SND_TOGGLE_REMINDER,
    ID_SND_TEST_MEOW,
    ID_SND_TEST_PURR,
    ID_SND_TEST_CHIRP,
    ID_SND_TEST_JUMP,
    ID_SND_TEST_SNORE,
    ID_SND_TEST_HISS,
    ID_SND_TEST_REMINDER,
    ID_SND_OPEN_DIR,
    ID_SND_RESET,

    // Reminders 500..
    ID_REM_ENABLE = 500,
    ID_REM_PROFILE_2020,
    ID_REM_PROFILE_POMODORO,
    ID_REM_PROFILE_SPRINT,
    ID_REM_PROFILE_HOURLY,
    ID_REM_INT_M5,
    ID_REM_INT_M1,
    ID_REM_INT_P1,
    ID_REM_INT_P5,
    ID_REM_INT_EDIT,
    ID_REM_DUR_M5,
    ID_REM_DUR_M1,
    ID_REM_DUR_P1,
    ID_REM_DUR_P5,
    ID_REM_DUR_EDIT,
    ID_REM_TEST,
    ID_REM_RESET,

    // Updates 550..
    ID_UPD_MASTER_AUTO = 550,
    ID_UPD_NOTIFY,
    ID_UPD_AUTO_DOWNLOAD,
    ID_UPD_AUTO_INSTALL,
    ID_UPD_BTN_CHECK_NOW,
    ID_UPD_BTN_INSTALL_NOW,
    ID_UPD_RESET,

    // Advanced 600..
    ID_ADV_VIEW_LOGS = 600,
    ID_ADV_OPEN_APPDATA,
    ID_ADV_RESET_DEFAULTS,

    // Dynamic Custom Skin Buttons 800..831
    ID_APP_CUSTOM_SKIN_BASE = 800
};

struct HitBox {
    RECT rc;
    int controlId = ID_NONE;
    std::string tag;
};

#define IDC_INLINE_EDIT 9001

struct SettingsState {
    HWND hwnd = NULL;
    HWND hwndEdit = NULL;
    int editingFieldId = ID_NONE;
    AppConfig config;
    SettingsWindow::ConfigChangeCallback onConfigChange = nullptr;
    SettingsWindow::ActionCallback onAction = nullptr;
    SettingsTab activeTab = SettingsTab::General;

    float dpiScale = 1.0f;
    int scaleDpi(int val) const {
        return (int)std::round(val * dpiScale);
    }

    // Scroll state (with smooth easing interpolation)
    int scrollY = 0;
    int targetScrollY = 0;
    float smoothScrollY = 0.0f;
    bool scrollAnimActive = false;
    int maxScrollY = 0;
    int maxThumbTravel = 1;
    bool isDraggingScrollbar = false;
    int scrollDragStartY = 0;
    int scrollDragStartScrollY = 0;
    RECT scrollThumbRc = {0};
    RECT scrollTrackRc = {0};

    // Live Cat Preview animation state & validated custom skins manager
    uint64_t previewTick = 0;
    SkinManager previewSkinMgr;
    std::vector<std::string> discoveredSkins;

    void setScrollImmediate(int newScrollY) {
        int clamped = std::clamp(newScrollY, 0, maxScrollY);
        scrollY = clamped;
        targetScrollY = clamped;
        smoothScrollY = (float)clamped;
        if (scrollAnimActive && hwnd) {
            KillTimer(hwnd, 203);
            scrollAnimActive = false;
        }
    }

    void scrollToSmooth(int newTargetY) {
        targetScrollY = std::clamp(newTargetY, 0, maxScrollY);
        if (targetScrollY == scrollY && !scrollAnimActive) return;
        if (!scrollAnimActive && hwnd) {
            smoothScrollY = (float)scrollY;
            SetTimer(hwnd, 203, 16, NULL);
            scrollAnimActive = true;
        }
    }

    void refreshDiscoveredSkins() {
        discoveredSkins.clear();
        previewSkinMgr.refreshSkinList();
        for (const auto& s : previewSkinMgr.getAvailableCustomSkins()) {
            discoveredSkins.push_back(s.id);
            if (discoveredSkins.size() >= 16) break;
        }
        // Reload active custom skin pixels so modified PNGs reflect live in preview
        if (!config.active_custom_skin.empty()) {
            previewSkinMgr.setActiveSkin(config.active_custom_skin);
        } else {
            previewSkinMgr.restoreDefaultSkin();
        }
    }

    // Interaction states
    int hoveredControlId = ID_NONE;
    int activeControlId = ID_NONE;
    bool trackingMouse = false;

    // Status feedback
    std::wstring statusMessage = L"Ready \u2014 Changes apply in real time";

    // Live Update Center state
    std::wstring updateStatusMsg = L"Cato is up to date (v1.3.2 is current). Ready to check for updates.";
    int updateProgress = 0;
    bool isCheckingUpdate = false;
    bool updateAvailable = false;
    bool updateReadyToInstall = false;
    std::string latestUpdateTag = "v1.3.2";
    std::string liveReleaseNotes = "";

    // Hitboxes registered during rendering
    std::vector<HitBox> hitBoxes;
    bool clipHitBoxesToViewport = false;
    RECT contentViewportRc = {0, 0, 0, 0};

    // Cached GDI fonts
    HFONT fontTitle = NULL;
    HFONT fontSub = NULL;
    HFONT fontSection = NULL;
    HFONT fontBody = NULL;
    HFONT fontBodyBold = NULL;
    HFONT fontSmall = NULL;
    HFONT fontTab = NULL;
    HICON hIconAvatar = NULL;
    bool hIconAvatarOwned = false;

    // Cached brushes
    HBRUSH hbrBtnBg = NULL;

    void updateFonts() {
        cleanupFonts();
        auto makeFont = [&](int size, int weight) {
            return CreateFontW(
                scaleDpi(size), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                CLEARTYPE_QUALITY, (DEFAULT_PITCH | FF_DONTCARE), L"Segoe UI"
            );
        };
        fontTitle = makeFont(19, FW_BOLD);
        fontSub = makeFont(12, FW_NORMAL);
        fontSection = makeFont(14, FW_SEMIBOLD);
        fontBody = makeFont(13, FW_NORMAL);
        fontBodyBold = makeFont(13, FW_BOLD);
        fontSmall = makeFont(11, FW_NORMAL);
        fontTab = makeFont(13, FW_SEMIBOLD);
    }

    void updateBrushes(const ThemePalette& pal) {
        if (hbrBtnBg) {
            DeleteObject(hbrBtnBg);
        }
        hbrBtnBg = CreateSolidBrush(pal.btnBg);
    }

    void cleanupFonts() {
        if (fontTitle) { DeleteObject(fontTitle); fontTitle = NULL; }
        if (fontSub) { DeleteObject(fontSub); fontSub = NULL; }
        if (fontSection) { DeleteObject(fontSection); fontSection = NULL; }
        if (fontBody) { DeleteObject(fontBody); fontBody = NULL; }
        if (fontBodyBold) { DeleteObject(fontBodyBold); fontBodyBold = NULL; }
        if (fontSmall) { DeleteObject(fontSmall); fontSmall = NULL; }
        if (fontTab) { DeleteObject(fontTab); fontTab = NULL; }
    }

    void cleanup() {
        cleanupFonts();
        if (hbrBtnBg) { DeleteObject(hbrBtnBg); hbrBtnBg = NULL; }
        if (hIconAvatar) {
            if (hIconAvatarOwned) DestroyIcon(hIconAvatar);
            hIconAvatar = NULL;
            hIconAvatarOwned = false;
        }
    }

    void registerHitBox(const RECT& rc, int id, const std::string& tag = "") {
        if (clipHitBoxesToViewport) {
            RECT clipped;
            if (!IntersectRect(&clipped, &rc, &contentViewportRc)) {
                return; // Completely scrolled out of viewport
            }
            hitBoxes.push_back({ clipped, id, tag });
        } else {
            hitBoxes.push_back({ rc, id, tag });
        }
    }
};

static HWND g_hwndSettings = NULL;
static WNDPROC g_oldEditProc = NULL;

static void closeInlineEdit(HWND hwnd, SettingsState* state, bool commit) {
    if (!state || !state->hwndEdit) return;
    HWND hEdit = state->hwndEdit;
    int fieldId = state->editingFieldId;
    // Clear state BEFORE DestroyWindow to prevent synchronous EN_KILLFOCUS re-entrancy!
    state->hwndEdit = NULL;
    state->editingFieldId = ID_NONE;

    WCHAR buf[256] = {0};
    if (commit && IsWindow(hEdit)) {
        GetWindowTextW(hEdit, buf, 255);
    }
    if (IsWindow(hEdit)) {
        DestroyWindow(hEdit);
    }

    if (commit) {
        if (fieldId == ID_GEN_PET_NAME_FIELD) {
            if (wcslen(buf) > 0) {
                state->config.pet_name = wideToUtf8Ui(buf);
                state->config.save();
                if (state->onConfigChange) state->onConfigChange(state->config);
                state->statusMessage = L"Pet name updated!";
            }
        } else if (fieldId == ID_REM_INT_EDIT) {
            int mins = _wtoi(buf);
            if (mins >= 1 && mins <= 240) {
                state->config.eye_break_interval_secs = (unsigned int)(mins * 60);
                state->config.save();
                if (state->onConfigChange) state->onConfigChange(state->config);
                state->statusMessage = L"Interval updated to " + std::to_wstring(mins) + L" minutes!";
            }
        } else if (fieldId == ID_REM_DUR_EDIT) {
            int secs = _wtoi(buf);
            if (secs >= 5 && secs <= 1800) {
                state->config.eye_break_duration_secs = (unsigned int)secs;
                state->config.save();
                if (state->onConfigChange) state->onConfigChange(state->config);
                state->statusMessage = L"Break duration updated to " + std::to_wstring(secs) + L" seconds!";
            }
        }
    }
    InvalidateRect(hwnd, NULL, FALSE);
}

static LRESULT CALLBACK petNameEditSubclass(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_RETURN) {
            HWND parent = GetParent(hwnd);
            PostMessageW(parent, WM_COMMAND, MAKEWPARAM(IDC_INLINE_EDIT, EN_KILLFOCUS), (LPARAM)hwnd);
            return 0;
        } else if (wParam == VK_ESCAPE) {
            HWND parent = GetParent(hwnd);
            PostMessageW(parent, WM_USER + 100, 0, 0); // Cancel
            return 0;
        }
    }
    return CallWindowProcW(g_oldEditProc, hwnd, msg, wParam, lParam);
}

// GDI Drawing Helpers
static void drawSolidRect(HDC hdc, const RECT& rc, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(hdc, &rc, brush);
    DeleteObject(brush);
}

static void drawRoundedBox(HDC hdc, int x1, int y1, int x2, int y2, int r, COLORREF fillBgr, COLORREF borderBgr, int borderWidth = 1) {
    HBRUSH brush = CreateSolidBrush(fillBgr);
    HPEN pen = CreatePen(PS_SOLID, borderWidth, borderBgr);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, brush);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    RoundRect(hdc, x1, y1, x2, y2, r, r);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

static void drawGlassCard(HDC hdc, int x1, int y1, int x2, int y2, int r, COLORREF fillBgr, COLORREF borderBgr, COLORREF highlightBgr = 0, int borderWidth = 1) {
    drawRoundedBox(hdc, x1, y1, x2, y2, r, fillBgr, borderBgr, borderWidth);
    if (highlightBgr != 0 && (x2 - x1) > (r * 2) && (y2 - y1) > (r + 4)) {
        HPEN pen = CreatePen(PS_SOLID, 1, highlightBgr);
        HPEN oldPen = (HPEN)SelectObject(hdc, pen);
        MoveToEx(hdc, x1 + r, y1 + 1, NULL);
        LineTo(hdc, x2 - r, y1 + 1);
        SelectObject(hdc, oldPen);
        DeleteObject(pen);
    }
}

static void drawTextWithFont(HDC hdc, const std::wstring& text, int x, int y, COLORREF color, HFONT font) {
    HFONT oldFont = (HFONT)SelectObject(hdc, font);
    SetTextColor(hdc, color);
    SetBkMode(hdc, TRANSPARENT);
    TextOutW(hdc, x, y, text.c_str(), (int)text.size());
    SelectObject(hdc, oldFont);
}

static void drawAvatar(HDC hdc, SettingsState* state, int x, int y) {
    if (!state->hIconAvatar) {
        HINSTANCE hInst = GetModuleHandleW(NULL);
        state->hIconAvatar = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, state->scaleDpi(40), state->scaleDpi(40), LR_DEFAULTCOLOR);
        if (state->hIconAvatar) {
            state->hIconAvatarOwned = true;
        } else {
            state->hIconAvatar = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
            state->hIconAvatarOwned = false;
        }
    }
    if (state->hIconAvatar) {
        DrawIconEx(hdc, x, y, state->hIconAvatar, state->scaleDpi(40), state->scaleDpi(40), 0, NULL, DI_NORMAL);
    } else {
        drawRoundedBox(hdc, x, y, x + state->scaleDpi(40), y + state->scaleDpi(40), 10, 0x0033221B, 0x00473228);
    }
}

// Alpha-composite live animated Cato pixel sprite into Settings Appearance preview card
static void drawLiveCatPreview(HDC hdc, SettingsState* state, const ThemePalette& pal, const RECT& cardRc) {
    drawGlassCard(hdc, cardRc.left, cardRc.top, cardRc.right, cardRc.bottom, state->scaleDpi(10), pal.cardBg, pal.cardBorder, pal.cardHighlight);

    int stageSz = state->scaleDpi(110);
    int stageX = cardRc.left + state->scaleDpi(16);
    int stageY = cardRc.top + ((cardRc.bottom - cardRc.top) - stageSz) / 2;
    RECT stageRc = { stageX, stageY, stageX + stageSz, stageY + stageSz };
    drawRoundedBox(hdc, stageRc.left, stageRc.top, stageRc.right, stageRc.bottom, state->scaleDpi(10), pal.sidebar, pal.sidebarBorder);

    // Sync active custom skin pixels for live preview when enabled
    state->previewSkinMgr.setCustomSkinsEnabled(state->config.custom_skins_enabled);
    if (state->config.custom_skins_enabled && !state->config.active_custom_skin.empty()) {
        if (state->previewSkinMgr.getActiveSkinId() != state->config.active_custom_skin) {
            state->previewSkinMgr.setActiveSkin(state->config.active_custom_skin);
        }
    } else if (!state->previewSkinMgr.getActiveSkinId().empty()) {
        state->previewSkinMgr.restoreDefaultSkin();
    }
    const LoadedCustomSkin* previewCustomSkin = state->previewSkinMgr.getActiveCustomSkin();

    // Generate live sprite frame (48x64 premultiplied BGRA)
    std::vector<uint32_t> sprite(CatSpriteGenerator::SPRITE_WIDTH * CatSpriteGenerator::SPRITE_HEIGHT, 0);
    bool nightTint = state->config.day_night_enabled && state->config.night_visual_effects && state->config.day_night_mode == 3;
    CatSpriteGenerator::generateFrame(
        sprite,
        AnimState::Idle,
        FacingDirection::Right,
        state->previewTick * 4,
        0.0f,
        state->config.cat_breed,
        false,
        0,
        true,
        state->config.speed_multiplier,
        0,
        0.0f,
        0.0f,
        previewCustomSkin ? previewCustomSkin->pixelData.data() : nullptr,
        previewCustomSkin ? previewCustomSkin->width : 0,
        previewCustomSkin ? previewCustomSkin->height : 0,
        nightTint,
        state->config.active_accessory
    );

    // Crop to lower 48x44 frame (rows 20..63) so Cato + tall hats fill the preview stage crisply!
    const int sw = CatSpriteGenerator::SPRITE_WIDTH;
    const int cropTop = 20;
    const int cropH = CatSpriteGenerator::SPRITE_HEIGHT - cropTop; // 44
    std::vector<uint32_t> dib(sw * cropH, 0);
    uint8_t bgR = GetRValue(pal.sidebar);
    uint8_t bgG = GetGValue(pal.sidebar);
    uint8_t bgB = GetBValue(pal.sidebar);
    float op = std::clamp(state->config.opacity, 0.2f, 1.0f);

    for (int y = 0; y < cropH; ++y) {
        for (int x = 0; x < sw; ++x) {
            bool checker = (((x / 4) + (y / 4)) % 2) == 0;
            int delta = checker ? 6 : 0;
            uint8_t br = (uint8_t)std::min(255, (int)bgR + delta);
            uint8_t bg = (uint8_t)std::min(255, (int)bgG + delta);
            uint8_t bb = (uint8_t)std::min(255, (int)bgB + delta);

            uint32_t px = sprite[(cropTop + y) * sw + x];
            uint32_t a = (uint32_t)std::round(((px >> 24) & 0xFF) * op);
            uint32_t sr = (uint32_t)std::round(((px >> 16) & 0xFF) * op);
            uint32_t sg = (uint32_t)std::round(((px >> 8) & 0xFF) * op);
            uint32_t sb = (uint32_t)std::round((px & 0xFF) * op);

            uint32_t invA = 255 - a;
            uint8_t outR = (uint8_t)std::min(255u, sr + (br * invA) / 255);
            uint8_t outG = (uint8_t)std::min(255u, sg + (bg * invA) / 255);
            uint8_t outB = (uint8_t)std::min(255u, sb + (bb * invA) / 255);
            dib[y * sw + x] = (0xFFu << 24) | ((uint32_t)outR << 16) | ((uint32_t)outG << 8) | (uint32_t)outB;
        }
    }

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = sw;
    bmi.bmiHeader.biHeight = -cropH;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    int drawW = stageSz - state->scaleDpi(10);
    int drawH = (drawW * cropH) / sw;
    int drawX = stageX + (stageSz - drawW) / 2;
    int drawY = stageY + (stageSz - drawH) / 2;
    SetStretchBltMode(hdc, COLORONCOLOR);
    StretchDIBits(hdc, drawX, drawY, drawW, drawH, 0, 0, sw, cropH, dib.data(), &bmi, DIB_RGB_COLORS, SRCCOPY);

    // Live metadata summary to the right of preview stage
    int infoX = stageRc.right + state->scaleDpi(18);
    int infoY = cardRc.top + state->scaleDpi(16);

    static const wchar_t* breedNames[] = { L"Classic Cato", L"Ginger Tabby", L"Tuxedo", L"Calico", L"Midnight Black", L"Siamese" };
    static const wchar_t* accNames[]   = { L"No Accessory", L"Top Hat", L"Sunglasses", L"Party Hat", L"Winter Beanie", L"Bowtie", L"Royal Crown" };
    int bIdx = std::clamp((int)state->config.cat_breed, 0, 5);
    int aIdx = std::clamp((int)state->config.active_accessory, 0, 6);

    drawTextWithFont(hdc, L"Live Companion Preview", infoX, infoY, pal.textMain, state->fontSection);
    std::wstring skinLabel = (!state->config.active_custom_skin.empty() && state->config.custom_skins_enabled)
        ? (L"Custom Skin: " + utf8ToWideUi(state->config.active_custom_skin))
        : (std::wstring(breedNames[bIdx]) + L"  \u2022  " + accNames[aIdx]);
    drawTextWithFont(hdc, skinLabel, infoX, infoY + state->scaleDpi(24), pal.accent, state->fontBodyBold);

    int scaleInt = (int)std::round(state->config.scale * 10.0f);
    int opacPct = (int)std::round(state->config.opacity * 100.0f);
    std::wstring meta = L"Scale: " + std::to_wstring(scaleInt / 10) + L"." + std::to_wstring(scaleInt % 10) + L"x   \u2022   Opacity: " + std::to_wstring(opacPct) + L"%   \u2022   " + utf8ToWideUi(state->config.anim_quality);
    drawTextWithFont(hdc, meta, infoX, infoY + state->scaleDpi(48), pal.textSub, state->fontSmall);
    drawTextWithFont(hdc, L"Changes apply instantaneously to your live desktop companion.", infoX, infoY + state->scaleDpi(70), pal.textSub, state->fontSmall);
}

static void drawToggleCard(HDC hdc, SettingsState* state, const ThemePalette& pal, const RECT& rc,
                           const std::wstring& title, const std::wstring& sub, bool enabled, int controlId) {
    bool hovered = (state->hoveredControlId == controlId);
    COLORREF border = hovered ? pal.accent : pal.cardBorder;
    COLORREF fill = hovered ? pal.btnHover : pal.cardBg;
    drawGlassCard(hdc, rc.left, rc.top, rc.right, rc.bottom, state->scaleDpi(10), fill, border, pal.cardHighlight);

    drawTextWithFont(hdc, title, rc.left + state->scaleDpi(16), rc.top + state->scaleDpi(9), pal.textMain, state->fontBodyBold);
    drawTextWithFont(hdc, sub, rc.left + state->scaleDpi(16), rc.top + state->scaleDpi(27), pal.textSub, state->fontSmall);

    int pillW = state->scaleDpi(44);
    int pillH = state->scaleDpi(22);
    int pillX = rc.right - pillW - state->scaleDpi(16);
    int pillY = rc.top + (rc.bottom - rc.top - pillH) / 2;

    COLORREF trackColor = enabled ? pal.accent : pal.btnBg;
    COLORREF trackBorder = enabled ? pal.accentHover : pal.btnBorder;
    drawRoundedBox(hdc, pillX, pillY, pillX + pillW, pillY + pillH, pillH, trackColor, trackBorder);

    int knobD = pillH - state->scaleDpi(6);
    int knobX = enabled ? (pillX + pillW - knobD - state->scaleDpi(3)) : (pillX + state->scaleDpi(3));
    int knobY = pillY + state->scaleDpi(3);
    COLORREF knobColor = enabled ? 0x00FFFFFF : pal.textSub;
    drawRoundedBox(hdc, knobX, knobY, knobX + knobD, knobY + knobD, knobD, knobColor, knobColor);

    state->registerHitBox(rc, controlId);
}

static void drawSoundActivityCard(HDC hdc, SettingsState* state, const ThemePalette& pal, const RECT& rc,
                                  const std::wstring& title, const std::wstring& sub,
                                  bool enabled, int toggleId, int testBtnId) {
    bool cardHovered = (state->hoveredControlId == toggleId);
    COLORREF border = cardHovered ? pal.accent : pal.cardBorder;
    COLORREF fill = cardHovered ? pal.btnHover : pal.cardBg;
    drawGlassCard(hdc, rc.left, rc.top, rc.right, rc.bottom, state->scaleDpi(8), fill, border, pal.cardHighlight);

    drawTextWithFont(hdc, title, rc.left + state->scaleDpi(16), rc.top + state->scaleDpi(8), pal.textMain, state->fontBodyBold);
    drawTextWithFont(hdc, sub, rc.left + state->scaleDpi(16), rc.top + state->scaleDpi(26), pal.textSub, state->fontSmall);

    // Pill Toggle Switch on the far right
    int pillW = state->scaleDpi(44);
    int pillH = state->scaleDpi(22);
    int pillX = rc.right - pillW - state->scaleDpi(16);
    int pillY = rc.top + (rc.bottom - rc.top - pillH) / 2;

    COLORREF trackColor = enabled ? pal.accent : pal.btnBorder;
    drawRoundedBox(hdc, pillX, pillY, pillX + pillW, pillY + pillH, pillH, trackColor, trackColor);

    int knobD = pillH - state->scaleDpi(6);
    int knobX = enabled ? (pillX + pillW - knobD - state->scaleDpi(3)) : (pillX + state->scaleDpi(3));
    int knobY = pillY + state->scaleDpi(3);
    COLORREF knobColor = enabled ? 0x00FFFFFF : pal.textSub;
    drawRoundedBox(hdc, knobX, knobY, knobX + knobD, knobY + knobD, knobD, knobColor, knobColor);

    // Mini "▶ Test" button to the left of the pill toggle
    int btnW = state->scaleDpi(72);
    int btnH = state->scaleDpi(24);
    int btnX = pillX - btnW - state->scaleDpi(12);
    int btnY = rc.top + (rc.bottom - rc.top - btnH) / 2;
    RECT rcTest = { btnX, btnY, btnX + btnW, btnY + btnH };

    bool testHovered = (state->hoveredControlId == testBtnId);
    COLORREF tBg = testHovered ? pal.accent : pal.btnBg;
    COLORREF tBorder = testHovered ? pal.accentHover : pal.btnBorder;
    COLORREF tText = testHovered ? 0x00FFFFFF : pal.textMain;

    drawRoundedBox(hdc, rcTest.left, rcTest.top, rcTest.right, rcTest.bottom, state->scaleDpi(5), tBg, tBorder);
    int tTx = rcTest.left + state->scaleDpi(12);
    int tTy = rcTest.top + (btnH - state->scaleDpi(14)) / 2;
    drawTextWithFont(hdc, L"\u25B6 Test", tTx, tTy, tText, state->fontSmall);

    // Hitboxes
    RECT rcCard = { rc.left, rc.top, btnX - state->scaleDpi(4), rc.bottom };
    state->registerHitBox(rcCard, toggleId);
    RECT rcPill = { pillX, pillY, pillX + pillW, pillY + pillH };
    state->registerHitBox(rcPill, toggleId);
    state->registerHitBox(rcTest, testBtnId);
}

static void drawFieldCard(HDC hdc, SettingsState* state, const ThemePalette& pal, const RECT& rc,
                          const std::wstring& label, const std::wstring& val, bool isDropdown, int controlId, RECT* outBoxRc = nullptr) {
    bool hovered = (state->hoveredControlId == controlId);
    COLORREF border = hovered ? pal.accent : pal.cardBorder;
    COLORREF fill = hovered ? pal.btnHover : pal.cardBg;
    drawGlassCard(hdc, rc.left, rc.top, rc.right, rc.bottom, state->scaleDpi(8), fill, border, pal.cardHighlight);

    drawTextWithFont(hdc, label, rc.left + state->scaleDpi(16), rc.top + (rc.bottom - rc.top - state->scaleDpi(16)) / 2, pal.textMain, state->fontBodyBold);

    int boxW = state->scaleDpi(180);
    int boxH = state->scaleDpi(32);
    int boxX = rc.right - boxW - state->scaleDpi(16);
    int boxY = rc.top + (rc.bottom - rc.top - boxH) / 2;
    RECT boxRc = { boxX, boxY, boxX + boxW, boxY + boxH };

    if (outBoxRc) *outBoxRc = boxRc;

    COLORREF boxBg = hovered ? pal.btnHover : pal.btnBg;
    COLORREF boxBorder = hovered ? pal.accent : pal.btnBorder;
    drawRoundedBox(hdc, boxX, boxY, boxX + boxW, boxY + boxH, state->scaleDpi(6), boxBg, boxBorder);

    std::wstring dispVal = val;
    if (dispVal.size() > 16) dispVal = dispVal.substr(0, 14) + L"..";
    drawTextWithFont(hdc, dispVal, boxX + state->scaleDpi(12), boxY + (boxH - state->scaleDpi(15)) / 2, pal.textMain, state->fontBody);

    if (isDropdown) {
        drawTextWithFont(hdc, L"\u25BE", boxX + boxW - state->scaleDpi(18), boxY + (boxH - state->scaleDpi(16)) / 2, pal.textSub, state->fontBody);
    }

    state->registerHitBox(rc, controlId);
}

static void drawSegmentedButton(HDC hdc, SettingsState* state, const ThemePalette& pal, const RECT& rc,
                                const std::wstring& label, bool active, int controlId) {
    bool hovered = (state->hoveredControlId == controlId);
    COLORREF fill = active ? pal.accent : (hovered ? pal.btnHover : pal.btnBg);
    COLORREF border = active ? pal.accent : (hovered ? pal.accent : pal.btnBorder);
    COLORREF textColor = active ? 0x00FFFFFF : (hovered ? pal.textMain : pal.textSub);

    drawGlassCard(hdc, rc.left, rc.top, rc.right, rc.bottom, state->scaleDpi(6), fill, border, active ? pal.accentHover : pal.cardHighlight);

    HFONT oldFont = (HFONT)SelectObject(hdc, active ? state->fontBodyBold : state->fontBody);
    SetTextColor(hdc, textColor);
    SetBkMode(hdc, TRANSPARENT);
    RECT textRc = { rc.left + state->scaleDpi(4), rc.top, rc.right - state->scaleDpi(4), rc.bottom };
    DrawTextW(hdc, label.c_str(), -1, &textRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(hdc, oldFont);

    state->registerHitBox(rc, controlId);
}

static void drawActionButton(HDC hdc, SettingsState* state, const ThemePalette& pal, const RECT& rc,
                             const std::wstring& label, bool primary, int controlId) {
    bool hovered = (state->hoveredControlId == controlId);
    COLORREF fill = primary ? (hovered ? pal.accentHover : pal.accent) : (hovered ? pal.btnHover : pal.btnBg);
    COLORREF border = primary ? pal.accentHover : (hovered ? pal.accent : pal.btnBorder);
    COLORREF textColor = primary ? 0x00FFFFFF : pal.textMain;

    drawGlassCard(hdc, rc.left, rc.top, rc.right, rc.bottom, state->scaleDpi(6), fill, border, primary ? pal.accentHover : pal.cardHighlight);

    HFONT oldFont = (HFONT)SelectObject(hdc, primary ? state->fontBodyBold : state->fontBody);
    SetTextColor(hdc, textColor);
    SetBkMode(hdc, TRANSPARENT);
    RECT textRc = { rc.left + state->scaleDpi(6), rc.top, rc.right - state->scaleDpi(6), rc.bottom };
    DrawTextW(hdc, label.c_str(), -1, &textRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(hdc, oldFont);

    state->registerHitBox(rc, controlId);
}

void SettingsWindow::show(HWND parent, ConfigChangeCallback onConfigChange, ActionCallback onAction, int initialTab) {
    (void)parent;
    if (g_hwndSettings && IsWindow(g_hwndSettings)) {
        if (initialTab >= 0 && initialTab <= 10) {
            SettingsState* state = (SettingsState*)GetWindowLongPtrW(g_hwndSettings, GWLP_USERDATA);
            if (state) {
                state->activeTab = (SettingsTab)initialTab;
                state->setScrollImmediate(0);
                InvalidateRect(g_hwndSettings, NULL, FALSE);
            }
        }
        if (IsIconic(g_hwndSettings)) {
            ShowWindow(g_hwndSettings, SW_RESTORE);
        }
        ShowWindow(g_hwndSettings, SW_SHOW);
        SetForegroundWindow(g_hwndSettings);
        return;
    }

    HINSTANCE hInst = GetModuleHandleW(NULL);
    // Use LR_SHARED so repeated opens never leak HICON handles
    HICON hIconBig = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED);
    HICON hIconSm = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    if (!hIconBig) hIconBig = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!hIconSm) hIconSm = hIconBig;

    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hInst;
    wc.hIcon = hIconBig;
    wc.hIconSm = hIconSm;
    wc.lpszClassName = L"CatoModernSettingsClass";
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    RegisterClassExW(&wc);

    SettingsState* state = new SettingsState();
    state->config = AppConfig::load();
    state->refreshDiscoveredSkins();
    state->onConfigChange = onConfigChange;
    state->onAction = onAction;
    if (initialTab >= 0 && initialTab <= 10) {
        state->activeTab = (SettingsTab)initialTab;
    }

    HDC screen = GetDC(NULL);
    int dpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(NULL, screen);
    state->dpiScale = (float)dpi / 96.0f;
    if (state->dpiScale < 0.5f) state->dpiScale = 1.0f;

    state->updateFonts();
    state->updateBrushes(getThemePalette(state->config.theme));

    int winW = state->scaleDpi(840);
    int winH = state->scaleDpi(620);
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int x = (screenW - winW) / 2;
    int y = (screenH - winH) / 2;

    HWND hwnd = CreateWindowExW(
        WS_EX_APPWINDOW,
        L"CatoModernSettingsClass",
        L"Cato Settings \u2014 v1.3.2 Complete Control Center",
        WS_OVERLAPPEDWINDOW,
        x, y, winW, winH,
        NULL, NULL, hInst, state
    );

    if (!hwnd) {
        DWORD err = GetLastError();
        Logger::logError("[SettingsWindow] CreateWindowExW failed! Error: " + std::to_string(err));
        state->cleanup();
        delete state;
    } else {
        Logger::logInfo("[SettingsWindow] Settings window created successfully: HWND " + std::to_string((uintptr_t)hwnd));
        g_hwndSettings = hwnd;
        state->hwnd = hwnd;

        applyWindowDarkTitleBar(hwnd, state->config.theme);

#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef DWMSBT_TRANSIENTWINDOW
#define DWMSBT_TRANSIENTWINDOW 3
#endif
        int backdrop = DWMSBT_TRANSIENTWINDOW;
        DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));

        if (hIconBig) SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hIconBig);
        if (hIconSm) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIconSm);
        SetTimer(hwnd, 202, 120, NULL);
        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);
    }
}

LRESULT CALLBACK SettingsWindow::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    SettingsState* state = (SettingsState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_NCCREATE: {
            CREATESTRUCTW* cs = (CREATESTRUCTW*)lParam;
            state = (SettingsState*)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)state);
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_TIMER: {
            if (wParam == 202) {
                if (state && (state->activeTab == SettingsTab::Updates || state->activeTab == SettingsTab::Appearance)) {
                    state->previewTick++;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (wParam == 203 && state) {
                state->targetScrollY = std::clamp(state->targetScrollY, 0, state->maxScrollY);
                float diff = (float)state->targetScrollY - state->smoothScrollY;
                if (std::abs(diff) <= 0.8f) {
                    state->smoothScrollY = (float)state->targetScrollY;
                    state->scrollY = state->targetScrollY;
                    KillTimer(hwnd, 203);
                    state->scrollAnimActive = false;
                } else {
                    state->smoothScrollY += diff * 0.34f;
                    state->scrollY = std::clamp((int)std::lround(state->smoothScrollY), 0, state->maxScrollY);
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            break;
        }

        case WM_GETMINMAXINFO: {
            MINMAXINFO* mmi = (MINMAXINFO*)lParam;
            if (state) {
                mmi->ptMinTrackSize.x = state->scaleDpi(740);
                mmi->ptMinTrackSize.y = state->scaleDpi(560);
            }
            return 0;
        }

        case WM_SETCURSOR: {
            if (LOWORD(lParam) == HTCLIENT && state && (state->hoveredControlId != ID_NONE || state->isDraggingScrollbar)) {
                SetCursor(LoadCursorW(NULL, IDC_HAND));
                return TRUE;
            }
            break;
        }

        case WM_KEYDOWN: {
            if (state && !state->hwndEdit) {
                int step = state->scaleDpi(48);
                int page = state->scaleDpi(240);
                int nextTarget = state->targetScrollY;
                if (wParam == VK_DOWN) nextTarget += step;
                else if (wParam == VK_UP) nextTarget -= step;
                else if (wParam == VK_NEXT) nextTarget += page;
                else if (wParam == VK_PRIOR) nextTarget -= page;
                else if (wParam == VK_HOME) nextTarget = 0;
                else if (wParam == VK_END) nextTarget = state->maxScrollY;
                else break;
                nextTarget = std::clamp(nextTarget, 0, state->maxScrollY);
                if (nextTarget != state->targetScrollY || nextTarget != state->scrollY) {
                    state->scrollToSmooth(nextTarget);
                    return 0;
                }
            }
            break;
        }

        case WM_DPICHANGED: {
            RECT* prc = (RECT*)lParam;
            SetWindowPos(hwnd, NULL, prc->left, prc->top, prc->right - prc->left, prc->bottom - prc->top, SWP_NOZORDER | SWP_NOACTIVATE);
            if (state) {
                state->dpiScale = std::max(0.75f, (float)LOWORD(wParam) / 96.0f);
                if (state->hIconAvatar) {
                    if (state->hIconAvatarOwned) DestroyIcon(state->hIconAvatar);
                    state->hIconAvatar = NULL;
                    state->hIconAvatarOwned = false;
                }
                state->updateFonts();
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_SIZE: {
            if (state && state->hwndEdit) {
                closeInlineEdit(hwnd, state, false);
            }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }

        case WM_CTLCOLOREDIT: {
            if (state) {
                ThemePalette pal = getThemePalette(state->config.theme);
                HDC hdcEdit = (HDC)wParam;
                SetTextColor(hdcEdit, pal.textMain);
                SetBkColor(hdcEdit, pal.btnBg);
                return (LRESULT)state->hbrBtnBg;
            }
            break;
        }

        case WM_COMMAND: {
            if (LOWORD(wParam) == IDC_INLINE_EDIT && state) {
                if (HIWORD(wParam) == EN_KILLFOCUS) {
                    closeInlineEdit(hwnd, state, true);
                }
            }
            return 0;
        }

        case WM_USER + 100: { // Cancel inline edit cleanly without committing
            if (state && state->hwndEdit) {
                closeInlineEdit(hwnd, state, false);
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            if (state) {
                if (state->hwndEdit) {
                    closeInlineEdit(hwnd, state, true);
                }
                int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                int baseTarget = state->scrollAnimActive ? state->targetScrollY : state->scrollY;
                int deltaPx = (int)std::lround(((float)delta / (float)WHEEL_DELTA) * state->scaleDpi(64));
                state->scrollToSmooth(baseTarget - deltaPx);
            }
            return 0;
        }

        case WM_MOUSEMOVE: {
            if (!state) return 0;
            int mx = GET_X_LPARAM(lParam);
            int my = GET_Y_LPARAM(lParam);

            if (!state->trackingMouse) {
                TRACKMOUSEEVENT tme = { sizeof(TRACKMOUSEEVENT), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                state->trackingMouse = true;
            }

            if (state->isDraggingScrollbar) {
                int dy = my - state->scrollDragStartY;
                int travel = std::max(1, state->maxThumbTravel);
                int nextScroll = state->scrollDragStartScrollY + (int)((float)dy / (float)travel * (float)state->maxScrollY);
                state->setScrollImmediate(nextScroll);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }

            int hitId = ID_NONE;
            for (const auto& hb : state->hitBoxes) {
                if (PtInRect(&hb.rc, { mx, my })) {
                    hitId = hb.controlId;
                    break;
                }
            }

            if (hitId != state->hoveredControlId) {
                state->hoveredControlId = hitId;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_MOUSELEAVE: {
            if (state) {
                state->trackingMouse = false;
                state->hoveredControlId = ID_NONE;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            if (state && state->isDraggingScrollbar) {
                state->isDraggingScrollbar = false;
                ReleaseCapture();
            }
            return 0;
        }

        case WM_CAPTURECHANGED: {
            if (state && state->isDraggingScrollbar) {
                state->isDraggingScrollbar = false;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            if (!state) return 0;
            int mx = GET_X_LPARAM(lParam);
            int my = GET_Y_LPARAM(lParam);

            // Check scrollbar thumb click or track jump
            if (PtInRect(&state->scrollThumbRc, { mx, my })) {
                if (state->hwndEdit) closeInlineEdit(hwnd, state, true);
                state->setScrollImmediate(state->scrollY);
                state->isDraggingScrollbar = true;
                state->scrollDragStartY = my;
                state->scrollDragStartScrollY = state->scrollY;
                SetCapture(hwnd);
                return 0;
            }
            if (state->maxScrollY > 0 && PtInRect(&state->scrollTrackRc, { mx, my })) {
                if (state->hwndEdit) closeInlineEdit(hwnd, state, true);
                int trackH = std::max(1, (int)(state->scrollTrackRc.bottom - state->scrollTrackRc.top));
                float frac = std::clamp((float)(my - state->scrollTrackRc.top) / (float)trackH, 0.0f, 1.0f);
                state->scrollToSmooth((int)(frac * state->maxScrollY));
                return 0;
            }

            int clickedId = ID_NONE;
            RECT clickedRc = {0};
            for (const auto& hb : state->hitBoxes) {
                if (PtInRect(&hb.rc, { mx, my })) {
                    clickedId = hb.controlId;
                    clickedRc = hb.rc;
                    break;
                }
            }

            if (clickedId == ID_NONE) return 0;

            auto saveAndNotify = [&](const std::wstring& msg) {
                state->config.save();
                if (state->onConfigChange) state->onConfigChange(state->config);
                state->statusMessage = msg;
                InvalidateRect(hwnd, NULL, FALSE);
            };

            // Sidebar Tabs
            if (clickedId >= ID_TAB_GENERAL && clickedId <= ID_TAB_ADVANCED) {
                if (state->hwndEdit) {
                    closeInlineEdit(hwnd, state, false);
                }
                state->activeTab = (SettingsTab)(clickedId - ID_TAB_GENERAL);
                state->setScrollImmediate(0);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }

            // Custom Skin Dynamic Buttons
            if (clickedId >= ID_APP_CUSTOM_SKIN_BASE && clickedId < ID_APP_CUSTOM_SKIN_BASE + 32) {
                size_t idx = (size_t)(clickedId - ID_APP_CUSTOM_SKIN_BASE);
                if (idx < state->discoveredSkins.size()) {
                    state->config.custom_skins_enabled = true;
                    state->config.active_custom_skin = state->discoveredSkins[idx];
                    saveAndNotify(L"Custom skin activated: " + utf8ToWideUi(state->config.active_custom_skin));
                }
                return 0;
            }

            // General Controls
            switch (clickedId) {
                case ID_GEN_START_WINDOWS:
                    state->config.start_with_windows = !state->config.start_with_windows;
                    state->config.updateStartWithWindows();
                    saveAndNotify(state->config.start_with_windows ? L"Start with Windows enabled" : L"Start with Windows disabled");
                    break;
                case ID_GEN_KEEP_ON_TOP:
                    state->config.keep_on_top = !state->config.keep_on_top;
                    saveAndNotify(state->config.keep_on_top ? L"Keep on Top enabled" : L"Keep on Top disabled");
                    break;
                case ID_GEN_WINDOW_SITTING:
                    state->config.window_sitting_enabled = !state->config.window_sitting_enabled;
                    saveAndNotify(state->config.window_sitting_enabled ? L"Window Sitting enabled" : L"Window Sitting disabled");
                    break;
                case ID_GEN_PET_NAME_FIELD: {
                    if (state->hwndEdit) closeInlineEdit(hwnd, state, false);
                    int boxW = state->scaleDpi(160);
                    int boxH = state->scaleDpi(26);
                    int boxX = clickedRc.right - boxW - state->scaleDpi(20);
                    int boxY = clickedRc.top + (clickedRc.bottom - clickedRc.top - boxH) / 2;
                    state->editingFieldId = ID_GEN_PET_NAME_FIELD;
                    state->hwndEdit = CreateWindowExW(
                        WS_EX_CLIENTEDGE, L"EDIT",
                        utf8ToWideUi(state->config.pet_name).c_str(),
                        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                        boxX, boxY, boxW, boxH, hwnd, (HMENU)IDC_INLINE_EDIT, GetModuleHandleW(NULL), NULL
                    );
                    if (state->hwndEdit) {
                        SendMessageW(state->hwndEdit, WM_SETFONT, (WPARAM)state->fontBody, TRUE);
                        SendMessageW(state->hwndEdit, EM_SETSEL, 0, -1);
                        SetFocus(state->hwndEdit);
                        g_oldEditProc = (WNDPROC)SetWindowLongPtrW(state->hwndEdit, GWLP_WNDPROC, (LONG_PTR)petNameEditSubclass);
                    }
                    break;
                }
                case ID_GEN_THEME_FIELD: {
                    if (state->config.theme == "Pixel Dark") state->config.theme = "Pixel Light";
                    else if (state->config.theme == "Pixel Light") state->config.theme = "Midnight Blue";
                    else if (state->config.theme == "Midnight Blue") state->config.theme = "Cyberpunk Neon";
                    else state->config.theme = "Pixel Dark";
                    state->updateBrushes(getThemePalette(state->config.theme));
                    applyWindowDarkTitleBar(hwnd, state->config.theme);
                    saveAndNotify(L"Theme changed to " + utf8ToWideUi(state->config.theme));
                    break;
                }
                case ID_GEN_LANGUAGE_FIELD:
                    state->statusMessage = L"Language: English (Built-in)";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_GEN_RESET:
                    state->config.start_with_windows = false;
                    state->config.updateStartWithWindows();
                    state->config.keep_on_top = true;
                    state->config.window_sitting_enabled = true;
                    state->config.pet_name = "Cato";
                    state->config.theme = "Pixel Dark";
                    state->updateBrushes(getThemePalette(state->config.theme));
                    applyWindowDarkTitleBar(hwnd, state->config.theme);
                    saveAndNotify(L"General settings reset to defaults!");
                    break;

                // Behavior Controls
                case ID_BEH_AUTONOMOUS_MASTER:
                    state->config.autonomous_enabled = !state->config.autonomous_enabled;
                    saveAndNotify(state->config.autonomous_enabled ? L"Autonomous behaviour resumed!" : L"Autonomous behaviour paused (stationary)");
                    break;
                case ID_BEH_MOV_DESKTOP:
                    state->config.movement_mode = MovementMode::DesktopOnly;
                    saveAndNotify(L"Movement Mode: Desktop Only");
                    break;
                case ID_BEH_MOV_SITTING:
                    state->config.movement_mode = MovementMode::WindowSitting;
                    saveAndNotify(L"Movement Mode: Window Sitting");
                    break;
                case ID_BEH_MOV_ROAM:
                    state->config.movement_mode = MovementMode::RoamEverywhere;
                    saveAndNotify(L"Movement Mode: Roam Everywhere");
                    break;
                case ID_BEH_MODE_BALANCED:
                    state->config.mode = PetMode::Balanced;
                    saveAndNotify(L"Personality: Balanced Mode (Autonomous Active)");
                    break;
                case ID_BEH_MODE_PLAYFUL:
                    state->config.mode = PetMode::Playful;
                    saveAndNotify(L"Personality: Play Mode (High Energy)");
                    break;
                case ID_BEH_MODE_SLEEPING:
                    state->config.mode = PetMode::Sleeping;
                    saveAndNotify(L"Personality: Sleeping Mode");
                    break;
                case ID_BEH_AUTO_WALK:
                    state->config.automatic_walking_enabled = !state->config.automatic_walking_enabled;
                    saveAndNotify(state->config.automatic_walking_enabled ? L"Automatic walking enabled" : L"Automatic walking disabled");
                    break;
                case ID_BEH_RANDOM_ACT:
                    state->config.random_activities_enabled = !state->config.random_activities_enabled;
                    saveAndNotify(state->config.random_activities_enabled ? L"Random activities enabled" : L"Random activities disabled");
                    break;
                case ID_BEH_AUTO_JUMP:
                    state->config.automatic_jumping_enabled = !state->config.automatic_jumping_enabled;
                    saveAndNotify(state->config.automatic_jumping_enabled ? L"Automatic jumping enabled" : L"Automatic jumping disabled");
                    break;
                case ID_BEH_PARACHUTE_TOGGLE:
                    state->config.parachute_jump_enabled = !state->config.parachute_jump_enabled;
                    saveAndNotify(state->config.parachute_jump_enabled ? L"Parachute jump enabled" : L"Parachute jump disabled");
                    break;
                case ID_BEH_IDLE_ANIM:
                    state->config.idle_animations_enabled = !state->config.idle_animations_enabled;
                    saveAndNotify(state->config.idle_animations_enabled ? L"Idle animations enabled" : L"Idle animations disabled");
                    break;
                case ID_BEH_DESKTOP_ROAM:
                    state->config.desktop_roaming_enabled = !state->config.desktop_roaming_enabled;
                    saveAndNotify(state->config.desktop_roaming_enabled ? L"Desktop roaming enabled" : L"Desktop roaming disabled");
                    break;
                case ID_BEH_SPD_07: state->config.speed_multiplier = 0.7f; saveAndNotify(L"Speed set to 0.7x"); break;
                case ID_BEH_SPD_10: state->config.speed_multiplier = 1.0f; saveAndNotify(L"Speed set to 1.0x (Normal)"); break;
                case ID_BEH_SPD_15: state->config.speed_multiplier = 1.5f; saveAndNotify(L"Speed set to 1.5x"); break;
                case ID_BEH_SPD_20: state->config.speed_multiplier = 2.0f; saveAndNotify(L"Speed set to 2.0x (Agile)"); break;
                case ID_BEH_ROAM_05: state->config.roam_frequency = 0.5f; saveAndNotify(L"Roaming frequency: Calm (0.5x)"); break;
                case ID_BEH_ROAM_10: state->config.roam_frequency = 1.0f; saveAndNotify(L"Roaming frequency: Normal (1.0x)"); break;
                case ID_BEH_ROAM_20: state->config.roam_frequency = 2.0f; saveAndNotify(L"Roaming frequency: Active (2.0x)"); break;
                case ID_BEH_JUMP_05: state->config.jump_frequency = 0.5f; saveAndNotify(L"Jump frequency: Rare (0.5x)"); break;
                case ID_BEH_JUMP_10: state->config.jump_frequency = 1.0f; saveAndNotify(L"Jump frequency: Normal (1.0x)"); break;
                case ID_BEH_JUMP_20: state->config.jump_frequency = 2.0f; saveAndNotify(L"Jump frequency: Frequent (2.0x)"); break;
                case ID_BEH_PARACHUTE_TRIGGER:
                    if (state->onAction) state->onAction("parachute_jump");
                    state->statusMessage = L"Parachute jump deployed!";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_BEH_RESET:
                    state->config.autonomous_enabled = true;
                    state->config.movement_mode = MovementMode::RoamEverywhere;
                    state->config.mode = PetMode::Balanced;
                    state->config.speed_multiplier = 1.0f;
                    state->config.roam_frequency = 1.0f;
                    state->config.jump_frequency = 1.0f;
                    state->config.automatic_walking_enabled = true;
                    state->config.random_activities_enabled = true;
                    state->config.automatic_jumping_enabled = true;
                    state->config.parachute_jump_enabled = true;
                    state->config.idle_animations_enabled = true;
                    state->config.desktop_roaming_enabled = true;
                    saveAndNotify(L"Behavior settings reset to defaults!");
                    break;

                // Cursor Controls
                case ID_CUR_MASTER:
                    state->config.cursor_interaction_enabled = !state->config.cursor_interaction_enabled;
                    saveAndNotify(state->config.cursor_interaction_enabled ? L"Cursor interaction enabled" : L"Cursor interaction disabled");
                    break;
                case ID_CUR_MODE_DISABLED: state->config.cursor_mode = 0; saveAndNotify(L"Cursor Mode: Disabled"); break;
                case ID_CUR_MODE_LOOK: state->config.cursor_mode = 1; saveAndNotify(L"Cursor Mode: Look at Cursor (Default)"); break;
                case ID_CUR_MODE_FOLLOW: state->config.cursor_mode = 2; saveAndNotify(L"Cursor Mode: Follow Cursor"); break;
                case ID_CUR_MODE_CHASE: state->config.cursor_mode = 3; saveAndNotify(L"Cursor Mode: Playful Chase"); break;
                case ID_CUR_MODE_INSTANT: state->config.cursor_mode = 4; saveAndNotify(L"Cursor Mode: Full Instant Tracking \u26A1"); break;
                case ID_CUR_DIST_TIGHT: state->config.cursor_min_distance = 25.0f; saveAndNotify(L"Distance: Tight (25px) \u2014 Instant real-time follow"); break;
                case ID_CUR_DIST_CLOSE: state->config.cursor_min_distance = 60.0f; saveAndNotify(L"Distance: Close (60px)"); break;
                case ID_CUR_DIST_SAFE: state->config.cursor_min_distance = 100.0f; saveAndNotify(L"Distance: Safe (100px)"); break;
                case ID_CUR_DIST_FAR: state->config.cursor_min_distance = 150.0f; saveAndNotify(L"Distance: Far (150px)"); break;
                case ID_CUR_SPD_GENTLE: state->config.cursor_follow_speed = 0.7f; saveAndNotify(L"Follow Speed: Gentle (0.7x)"); break;
                case ID_CUR_SPD_NORMAL: state->config.cursor_follow_speed = 1.0f; saveAndNotify(L"Follow Speed: Normal (1.0x)"); break;
                case ID_CUR_SPD_AGILE: state->config.cursor_follow_speed = 1.5f; saveAndNotify(L"Follow Speed: Agile (1.5x)"); break;
                case ID_CUR_SPD_INSTANT: state->config.cursor_follow_speed = 3.0f; saveAndNotify(L"Follow Speed: Instant Sprint (3.0x)"); break;
                case ID_CUR_ONLY_VISIBLE:
                    state->config.cursor_only_when_visible = !state->config.cursor_only_when_visible;
                    saveAndNotify(L"Cursor visibility constraint toggled");
                    break;
                case ID_CUR_RESET:
                    state->config.cursor_interaction_enabled = true;
                    state->config.cursor_mode = 1;
                    state->config.cursor_min_distance = 100.0f;
                    state->config.cursor_follow_speed = 1.0f;
                    state->config.cursor_only_when_visible = true;
                    saveAndNotify(L"Cursor settings reset to defaults!");
                    break;

                // Toy Controls
                case ID_TOY_MASTER:
                    state->config.toy_interaction_enabled = !state->config.toy_interaction_enabled;
                    saveAndNotify(state->config.toy_interaction_enabled ? L"Toy interaction enabled" : L"Toy interaction disabled");
                    break;
                case ID_TOY_TYPE_NONE: state->config.active_toy_type = 0; saveAndNotify(L"No toy active"); break;
                case ID_TOY_TYPE_YARN: state->config.active_toy_type = 1; saveAndNotify(L"Active toy: Yarn Ball"); break;
                case ID_TOY_TYPE_RED: state->config.active_toy_type = 2; saveAndNotify(L"Active toy: Red Ball"); break;
                case ID_TOY_TYPE_FEATHER: state->config.active_toy_type = 3; saveAndNotify(L"Active toy: Feather Wand"); break;
                case ID_TOY_TYPE_LASER: state->config.active_toy_type = 4; saveAndNotify(L"Active toy: Laser Dot"); break;
                case ID_TOY_AUTO_PLAY:
                    state->config.auto_toy_interaction = !state->config.auto_toy_interaction;
                    saveAndNotify(state->config.auto_toy_interaction ? L"Auto toy interaction enabled" : L"Auto toy interaction disabled");
                    break;
                case ID_TOY_PHYSICS:
                    state->config.toy_physics_enabled = !state->config.toy_physics_enabled;
                    saveAndNotify(state->config.toy_physics_enabled ? L"Toy physics enabled" : L"Toy physics disabled");
                    break;
                case ID_TOY_BOUNCE_LOW: state->config.toy_bounce_intensity = 0.45f; saveAndNotify(L"Bounce: Low (0.45x)"); break;
                case ID_TOY_BOUNCE_MED: state->config.toy_bounce_intensity = 0.65f; saveAndNotify(L"Bounce: Medium (0.65x)"); break;
                case ID_TOY_BOUNCE_HIGH: state->config.toy_bounce_intensity = 0.85f; saveAndNotify(L"Bounce: High (0.85x)"); break;
                case ID_TOY_FREQ_RELAXED: state->config.toy_interaction_frequency = 0.5f; saveAndNotify(L"Toy Frequency: Relaxed (0.5x)"); break;
                case ID_TOY_FREQ_NORMAL: state->config.toy_interaction_frequency = 1.0f; saveAndNotify(L"Toy Frequency: Normal (1.0x)"); break;
                case ID_TOY_FREQ_ACTIVE: state->config.toy_interaction_frequency = 1.5f; saveAndNotify(L"Toy Frequency: Active (1.5x)"); break;
                case ID_TOY_BTN_SPAWN:
                    if (state->onAction) state->onAction("spawn_toy");
                    state->statusMessage = L"Toy spawned at screen center!";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_TOY_BTN_CLEAR:
                    if (state->onAction) state->onAction("clear_toys");
                    state->statusMessage = L"All active toys removed.";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_TOY_RESET:
                    state->config.toy_interaction_enabled = true;
                    state->config.active_toy_type = 0; // Default: No toy auto-spawned
                    state->config.auto_toy_interaction = true;
                    state->config.toy_physics_enabled = true;
                    state->config.toy_bounce_intensity = 0.65f;
                    state->config.toy_interaction_frequency = 1.0f;
                    saveAndNotify(L"Toy settings reset to defaults!");
                    break;

                // Emotions Controls
                case ID_EMO_MASTER:
                    state->config.emotions_enabled = !state->config.emotions_enabled;
                    saveAndNotify(state->config.emotions_enabled ? L"Emotion system enabled" : L"Emotion system disabled");
                    break;
                case ID_EMO_INTENSITY_SUBTLE: state->config.emotion_intensity = 0; saveAndNotify(L"Intensity: Subtle"); break;
                case ID_EMO_INTENSITY_NORMAL: state->config.emotion_intensity = 1; saveAndNotify(L"Intensity: Normal"); break;
                case ID_EMO_INTENSITY_EXPRESSIVE: state->config.emotion_intensity = 2; saveAndNotify(L"Intensity: Expressive"); break;
                case ID_EMO_AUTO_CHANGE:
                    state->config.auto_emotions_enabled = !state->config.auto_emotions_enabled;
                    saveAndNotify(state->config.auto_emotions_enabled ? L"Auto mood transitions enabled" : L"Auto mood transitions disabled");
                    break;
                case ID_EMO_DUR_2S: state->config.emotion_duration_secs = 2; saveAndNotify(L"Display duration: 2s"); break;
                case ID_EMO_DUR_3S: state->config.emotion_duration_secs = 3; saveAndNotify(L"Display duration: 3s"); break;
                case ID_EMO_DUR_5S: state->config.emotion_duration_secs = 5; saveAndNotify(L"Display duration: 5s"); break;
                case ID_EMO_TRIGGER_HAPPY: if (state->onAction) state->onAction("trigger_emotion_happy"); saveAndNotify(L"Triggered: Happy (\u2665)"); break;
                case ID_EMO_TRIGGER_CURIOUS: if (state->onAction) state->onAction("trigger_emotion_curious"); saveAndNotify(L"Triggered: Curious (?)"); break;
                case ID_EMO_TRIGGER_SLEEPY: if (state->onAction) state->onAction("trigger_emotion_sleepy"); saveAndNotify(L"Triggered: Sleepy (Zzz)"); break;
                case ID_EMO_TRIGGER_EXCITED: if (state->onAction) state->onAction("trigger_emotion_excited"); saveAndNotify(L"Triggered: Excited (\u2728)"); break;
                case ID_EMO_TRIGGER_ANNOYED: if (state->onAction) state->onAction("trigger_emotion_annoyed"); saveAndNotify(L"Triggered: Annoyed (!!)"); break;
                case ID_EMO_TRIGGER_RELAXED: if (state->onAction) state->onAction("trigger_emotion_relaxed"); saveAndNotify(L"Triggered: Relaxed (~) "); break;
                case ID_EMO_TRIGGER_SURPRISED: if (state->onAction) state->onAction("trigger_emotion_surprised"); saveAndNotify(L"Triggered: Surprised (!)"); break;
                case ID_EMO_RESET:
                    state->config.emotions_enabled = true;
                    state->config.emotion_intensity = 1;
                    state->config.auto_emotions_enabled = true;
                    state->config.emotion_duration_secs = 3;
                    saveAndNotify(L"Emotion settings reset to defaults!");
                    break;

                // Appearance & Skin Controls
                case ID_APP_MASTER:
                    state->config.custom_skins_enabled = !state->config.custom_skins_enabled;
                    saveAndNotify(state->config.custom_skins_enabled ? L"Custom skins enabled" : L"Custom skins disabled");
                    break;
                case ID_APP_BREED_CLASSIC: state->config.cat_breed = CatBreed::ClassicCato; state->config.active_custom_skin.clear(); saveAndNotify(L"Skin: Classic Cato"); break;
                case ID_APP_BREED_GINGER: state->config.cat_breed = CatBreed::GingerTabby; state->config.active_custom_skin.clear(); saveAndNotify(L"Skin: Ginger Tabby"); break;
                case ID_APP_BREED_TUXEDO: state->config.cat_breed = CatBreed::Tuxedo; state->config.active_custom_skin.clear(); saveAndNotify(L"Skin: Tuxedo"); break;
                case ID_APP_BREED_CALICO: state->config.cat_breed = CatBreed::Calico; state->config.active_custom_skin.clear(); saveAndNotify(L"Skin: Calico"); break;
                case ID_APP_BREED_BLACK: state->config.cat_breed = CatBreed::MidnightBlack; state->config.active_custom_skin.clear(); saveAndNotify(L"Skin: Midnight Black"); break;
                case ID_APP_BREED_SIAMESE: state->config.cat_breed = CatBreed::Siamese; state->config.active_custom_skin.clear(); saveAndNotify(L"Skin: Siamese"); break;
                case ID_APP_ACC_NONE: state->config.active_accessory = CatAccessory::None; saveAndNotify(L"Accessory: None (Natural)"); break;
                case ID_APP_ACC_TOPHAT: state->config.active_accessory = CatAccessory::TopHat; saveAndNotify(L"Accessory: Top Hat equipped"); break;
                case ID_APP_ACC_SUNGLASSES: state->config.active_accessory = CatAccessory::Sunglasses; saveAndNotify(L"Accessory: Sunglasses equipped"); break;
                case ID_APP_ACC_PARTYHAT: state->config.active_accessory = CatAccessory::PartyHat; saveAndNotify(L"Accessory: Party Hat equipped"); break;
                case ID_APP_ACC_BEANIE: state->config.active_accessory = CatAccessory::WinterBeanie; saveAndNotify(L"Accessory: Winter Beanie equipped"); break;
                case ID_APP_ACC_BOWTIE: state->config.active_accessory = CatAccessory::Bowtie; saveAndNotify(L"Accessory: Bowtie equipped"); break;
                case ID_APP_ACC_CROWN: state->config.active_accessory = CatAccessory::Crown; saveAndNotify(L"Accessory: Royal Crown equipped"); break;
                case ID_APP_SCALE_1: state->config.scale = 1.0f; saveAndNotify(L"Scale: 1.0x (Original)"); break;
                case ID_APP_SCALE_2: state->config.scale = 2.0f; saveAndNotify(L"Scale: 2.0x (Crisp Pixel)"); break;
                case ID_APP_SCALE_3: state->config.scale = 3.0f; saveAndNotify(L"Scale: 3.0x"); break;
                case ID_APP_SCALE_4: state->config.scale = 4.0f; saveAndNotify(L"Scale: 4.0x (Extra Large)"); break;
                case ID_APP_QUAL_60: state->config.anim_quality = "High (60 FPS)"; saveAndNotify(L"Quality: High (60 FPS)"); break;
                case ID_APP_QUAL_30: state->config.anim_quality = "Retro (30 FPS)"; saveAndNotify(L"Quality: Retro (30 FPS)"); break;
                case ID_APP_OPAC_100: state->config.opacity = 1.0f; saveAndNotify(L"Opacity: 100%"); break;
                case ID_APP_OPAC_90: state->config.opacity = 0.90f; saveAndNotify(L"Opacity: 90%"); break;
                case ID_APP_OPAC_75: state->config.opacity = 0.75f; saveAndNotify(L"Opacity: 75%"); break;
                case ID_APP_OPAC_60: state->config.opacity = 0.60f; saveAndNotify(L"Opacity: 60%"); break;
                case ID_APP_BTN_OPEN_SKINS:
                    if (state->onAction) state->onAction("open_skins_dir");
                    state->statusMessage = L"Opening skins directory in Explorer...";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_APP_BTN_REFRESH_SKINS:
                    state->refreshDiscoveredSkins();
                    if (state->onAction) state->onAction("refresh_skins");
                    state->statusMessage = L"Found " + std::to_wstring(state->discoveredSkins.size()) + L" custom skin(s) in %APPDATA%\\Cato\\skins\\";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_APP_BTN_RESTORE_DEFAULT_SKIN:
                    state->config.active_custom_skin.clear();
                    state->config.cat_breed = CatBreed::ClassicCato;
                    saveAndNotify(L"Restored default Classic Cato skin!");
                    break;
                case ID_APP_RESET:
                    state->config.cat_breed = CatBreed::ClassicCato;
                    state->config.active_accessory = CatAccessory::None;
                    state->config.scale = 2.0f;
                    state->config.opacity = 1.0f;
                    state->config.anim_quality = "High (60 FPS)";
                    state->config.custom_skins_enabled = true;
                    state->config.active_custom_skin.clear();
                    saveAndNotify(L"Appearance settings reset to defaults!");
                    break;

                // Day & Night Controls
                case ID_DN_MASTER:
                    state->config.day_night_enabled = !state->config.day_night_enabled;
                    saveAndNotify(state->config.day_night_enabled ? L"Day/Night cycle enabled" : L"Day/Night cycle disabled");
                    break;
                case ID_DN_MODE_NORMAL: state->config.day_night_mode = 0; saveAndNotify(L"Mode: Normal (Static)"); break;
                case ID_DN_MODE_AUTO: state->config.day_night_mode = 1; saveAndNotify(L"Mode: Automatic (System Clock)"); break;
                case ID_DN_MODE_DAY: state->config.day_night_mode = 2; saveAndNotify(L"Mode: Always Day"); break;
                case ID_DN_MODE_NIGHT: state->config.day_night_mode = 3; saveAndNotify(L"Mode: Always Night"); break;
                case ID_DN_START_DAY_6: state->config.day_start_hour = 6; saveAndNotify(L"Day start: 06:00"); break;
                case ID_DN_START_DAY_7: state->config.day_start_hour = 7; saveAndNotify(L"Day start: 07:00"); break;
                case ID_DN_START_DAY_8: state->config.day_start_hour = 8; saveAndNotify(L"Day start: 08:00"); break;
                case ID_DN_START_NIGHT_19: state->config.night_start_hour = 19; saveAndNotify(L"Night start: 19:00"); break;
                case ID_DN_START_NIGHT_20: state->config.night_start_hour = 20; saveAndNotify(L"Night start: 20:00"); break;
                case ID_DN_START_NIGHT_21: state->config.night_start_hour = 21; saveAndNotify(L"Night start: 21:00"); break;
                case ID_DN_START_NIGHT_22: state->config.night_start_hour = 22; saveAndNotify(L"Night start: 22:00"); break;
                case ID_DN_BEHAVIOR_ADJUST:
                    state->config.night_behavior_adjustments = !state->config.night_behavior_adjustments;
                    saveAndNotify(state->config.night_behavior_adjustments ? L"Night calm behavior enabled" : L"Night calm behavior disabled");
                    break;
                case ID_DN_SLEEP_BEHAVIOR:
                    state->config.night_sleep_behavior = !state->config.night_sleep_behavior;
                    saveAndNotify(state->config.night_sleep_behavior ? L"Night auto-sleep enabled" : L"Night auto-sleep disabled");
                    break;
                case ID_DN_VISUAL_EFFECTS:
                    state->config.night_visual_effects = !state->config.night_visual_effects;
                    saveAndNotify(state->config.night_visual_effects ? L"Night visual tint enabled" : L"Night visual tint disabled");
                    break;
                case ID_DN_RESET:
                    state->config.day_night_enabled = true;
                    state->config.day_night_mode = 1;
                    state->config.day_start_hour = 6;
                    state->config.night_start_hour = 20;
                    state->config.night_behavior_adjustments = true;
                    state->config.night_sleep_behavior = false;
                    state->config.night_visual_effects = true;
                    saveAndNotify(L"Day/Night settings reset to defaults!");
                    break;

                // Sounds Controls
                case ID_SND_ENABLE:
                    state->config.sound_enabled = !state->config.sound_enabled;
                    saveAndNotify(state->config.sound_enabled ? L"Sound effects enabled" : L"Sound effects muted");
                    break;
                case ID_SND_VOL_0: state->config.volume = 0; saveAndNotify(L"Volume: Mute (0%)"); break;
                case ID_SND_VOL_30: state->config.volume = 30; saveAndNotify(L"Volume: 30%"); break;
                case ID_SND_VOL_70: state->config.volume = 70; saveAndNotify(L"Volume: 70%"); break;
                case ID_SND_VOL_100: state->config.volume = 100; saveAndNotify(L"Volume: 100%"); break;

                case ID_SND_TOGGLE_MEOW:
                    state->config.sound_meow_enabled = !state->config.sound_meow_enabled;
                    saveAndNotify(state->config.sound_meow_enabled ? L"Meow vocalization enabled" : L"Meow vocalization disabled");
                    break;
                case ID_SND_TOGGLE_PURR:
                    state->config.sound_purr_enabled = !state->config.sound_purr_enabled;
                    saveAndNotify(state->config.sound_purr_enabled ? L"Purring sound enabled" : L"Purring sound disabled");
                    break;
                case ID_SND_TOGGLE_CHIRP:
                    state->config.sound_playful_enabled = !state->config.sound_playful_enabled;
                    saveAndNotify(state->config.sound_playful_enabled ? L"Playful chirps enabled" : L"Playful chirps disabled");
                    break;
                case ID_SND_TOGGLE_JUMP:
                    state->config.sound_jump_enabled = !state->config.sound_jump_enabled;
                    saveAndNotify(state->config.sound_jump_enabled ? L"Jump leap sound enabled" : L"Jump leap sound disabled");
                    break;
                case ID_SND_TOGGLE_SNORE:
                    state->config.sound_sleep_enabled = !state->config.sound_sleep_enabled;
                    saveAndNotify(state->config.sound_sleep_enabled ? L"Sleep breathing sound enabled" : L"Sleep breathing sound disabled");
                    break;
                case ID_SND_TOGGLE_HISS:
                    state->config.sound_annoyed_enabled = !state->config.sound_annoyed_enabled;
                    saveAndNotify(state->config.sound_annoyed_enabled ? L"Annoyed grumble enabled" : L"Annoyed grumble disabled");
                    break;
                case ID_SND_TOGGLE_REMINDER:
                    state->config.sound_reminder_enabled = !state->config.sound_reminder_enabled;
                    saveAndNotify(state->config.sound_reminder_enabled ? L"Reminder chime enabled" : L"Reminder chime disabled");
                    break;

                case ID_SND_TEST_MEOW:
                    if (state->onAction) state->onAction("test_sound_meow");
                    state->statusMessage = L"\U0001F431 Playing Meow preview...";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_SND_TEST_PURR:
                    if (state->onAction) state->onAction("test_sound_purr");
                    state->statusMessage = L"\U0001F408 Playing Purr preview...";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_SND_TEST_CHIRP:
                    if (state->onAction) state->onAction("test_sound_chirp");
                    state->statusMessage = L"\U0001F3BE Playing Playful Chirp preview...";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_SND_TEST_JUMP:
                    if (state->onAction) state->onAction("test_sound_jump");
                    state->statusMessage = L"\U0001F43E Playing Jump Swoosh preview...";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_SND_TEST_SNORE:
                    if (state->onAction) state->onAction("test_sound_snore");
                    state->statusMessage = L"\U0001F4A4 Playing Sleep Snore preview...";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_SND_TEST_HISS:
                    if (state->onAction) state->onAction("test_sound_hiss");
                    state->statusMessage = L"\U0001F63E Playing Annoyed Grumble preview...";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_SND_TEST_REMINDER:
                    if (state->onAction) state->onAction("test_sound_reminder");
                    state->statusMessage = L"\U0001F514 Playing Reminder Chime preview...";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;

                case ID_SND_OPEN_DIR:
                    if (state->onAction) state->onAction("open_sounds_dir");
                    break;

                case ID_SND_RESET:
                    state->config.sound_enabled = true;
                    state->config.volume = 70;
                    state->config.sound_meow_enabled = true;
                    state->config.sound_purr_enabled = true;
                    state->config.sound_playful_enabled = true;
                    state->config.sound_jump_enabled = true;
                    state->config.sound_annoyed_enabled = true;
                    state->config.sound_sleep_enabled = true;
                    state->config.sound_reminder_enabled = true;
                    saveAndNotify(L"All sound settings reset to defaults!");
                    break;

                // Reminders Controls
                case ID_REM_ENABLE:
                    state->config.eye_breaks_enabled = !state->config.eye_breaks_enabled;
                    saveAndNotify(state->config.eye_breaks_enabled ? L"Break reminders enabled" : L"Break reminders disabled");
                    break;
                case ID_REM_PROFILE_2020:
                    state->config.eye_break_interval_secs = 1200;
                    state->config.eye_break_duration_secs = 20;
                    saveAndNotify(L"Profile: 20-20-20 Rule (20m rest / 20s glance)");
                    break;
                case ID_REM_PROFILE_POMODORO:
                    state->config.eye_break_interval_secs = 1500;
                    state->config.eye_break_duration_secs = 300;
                    saveAndNotify(L"Profile: Pomodoro (25m focus / 5m break)");
                    break;
                case ID_REM_PROFILE_SPRINT:
                    state->config.eye_break_interval_secs = 900;
                    state->config.eye_break_duration_secs = 30;
                    saveAndNotify(L"Profile: Sprint (15m work / 30s rest)");
                    break;
                case ID_REM_PROFILE_HOURLY:
                    state->config.eye_break_interval_secs = 3600;
                    state->config.eye_break_duration_secs = 60;
                    saveAndNotify(L"Profile: Hourly (60m work / 1m stretch)");
                    break;
                case ID_REM_INT_M5:
                    state->config.eye_break_interval_secs = (state->config.eye_break_interval_secs > 360) ? (state->config.eye_break_interval_secs - 300) : 60u;
                    saveAndNotify(L"Interval: " + std::to_wstring(state->config.eye_break_interval_secs / 60) + L"m");
                    break;
                case ID_REM_INT_M1:
                    state->config.eye_break_interval_secs = (state->config.eye_break_interval_secs > 120) ? (state->config.eye_break_interval_secs - 60) : 60u;
                    saveAndNotify(L"Interval: " + std::to_wstring(state->config.eye_break_interval_secs / 60) + L"m");
                    break;
                case ID_REM_INT_P1:
                    state->config.eye_break_interval_secs = std::min(14400u, state->config.eye_break_interval_secs + 60u);
                    saveAndNotify(L"Interval: " + std::to_wstring(state->config.eye_break_interval_secs / 60) + L"m");
                    break;
                case ID_REM_INT_P5:
                    state->config.eye_break_interval_secs = std::min(14400u, state->config.eye_break_interval_secs + 300u);
                    saveAndNotify(L"Interval: " + std::to_wstring(state->config.eye_break_interval_secs / 60) + L"m");
                    break;
                case ID_REM_INT_EDIT: {
                    if (state->hwndEdit) closeInlineEdit(hwnd, state, false);
                    int pad = state->scaleDpi(4);
                    int boxX = clickedRc.left + pad;
                    int boxY = clickedRc.top + pad;
                    int boxW = std::max(state->scaleDpi(60), (int)(clickedRc.right - clickedRc.left - pad * 2));
                    int boxH = std::max(state->scaleDpi(22), (int)(clickedRc.bottom - clickedRc.top - pad * 2));
                    state->editingFieldId = ID_REM_INT_EDIT;
                    std::wstring curVal = std::to_wstring(state->config.eye_break_interval_secs / 60);
                    state->hwndEdit = CreateWindowExW(
                        WS_EX_CLIENTEDGE, L"EDIT", curVal.c_str(),
                        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_NUMBER | ES_CENTER,
                        boxX, boxY, boxW, boxH, hwnd, (HMENU)IDC_INLINE_EDIT, GetModuleHandleW(NULL), NULL
                    );
                    if (state->hwndEdit) {
                        SendMessageW(state->hwndEdit, WM_SETFONT, (WPARAM)state->fontBodyBold, TRUE);
                        SendMessageW(state->hwndEdit, EM_SETSEL, 0, -1);
                        SetFocus(state->hwndEdit);
                        g_oldEditProc = (WNDPROC)SetWindowLongPtrW(state->hwndEdit, GWLP_WNDPROC, (LONG_PTR)petNameEditSubclass);
                    }
                    break;
                }
                case ID_REM_DUR_M5:
                    state->config.eye_break_duration_secs = (state->config.eye_break_duration_secs > 10) ? (state->config.eye_break_duration_secs - 5) : 5u;
                    saveAndNotify(L"Duration: " + std::to_wstring(state->config.eye_break_duration_secs) + L"s");
                    break;
                case ID_REM_DUR_M1:
                    state->config.eye_break_duration_secs = (state->config.eye_break_duration_secs > 5) ? (state->config.eye_break_duration_secs - 1) : 5u;
                    saveAndNotify(L"Duration: " + std::to_wstring(state->config.eye_break_duration_secs) + L"s");
                    break;
                case ID_REM_DUR_P1:
                    state->config.eye_break_duration_secs = std::min(1800u, state->config.eye_break_duration_secs + 1u);
                    saveAndNotify(L"Duration: " + std::to_wstring(state->config.eye_break_duration_secs) + L"s");
                    break;
                case ID_REM_DUR_P5:
                    state->config.eye_break_duration_secs = std::min(1800u, state->config.eye_break_duration_secs + 5u);
                    saveAndNotify(L"Duration: " + std::to_wstring(state->config.eye_break_duration_secs) + L"s");
                    break;
                case ID_REM_DUR_EDIT: {
                    if (state->hwndEdit) closeInlineEdit(hwnd, state, false);
                    int pad = state->scaleDpi(4);
                    int boxX = clickedRc.left + pad;
                    int boxY = clickedRc.top + pad;
                    int boxW = std::max(state->scaleDpi(60), (int)(clickedRc.right - clickedRc.left - pad * 2));
                    int boxH = std::max(state->scaleDpi(22), (int)(clickedRc.bottom - clickedRc.top - pad * 2));
                    state->editingFieldId = ID_REM_DUR_EDIT;
                    std::wstring curVal = std::to_wstring(state->config.eye_break_duration_secs);
                    state->hwndEdit = CreateWindowExW(
                        WS_EX_CLIENTEDGE, L"EDIT", curVal.c_str(),
                        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_NUMBER | ES_CENTER,
                        boxX, boxY, boxW, boxH, hwnd, (HMENU)IDC_INLINE_EDIT, GetModuleHandleW(NULL), NULL
                    );
                    if (state->hwndEdit) {
                        SendMessageW(state->hwndEdit, WM_SETFONT, (WPARAM)state->fontBodyBold, TRUE);
                        SendMessageW(state->hwndEdit, EM_SETSEL, 0, -1);
                        SetFocus(state->hwndEdit);
                        g_oldEditProc = (WNDPROC)SetWindowLongPtrW(state->hwndEdit, GWLP_WNDPROC, (LONG_PTR)petNameEditSubclass);
                    }
                    break;
                }
                case ID_REM_TEST:
                    if (state->onAction) state->onAction("test_break");
                    state->statusMessage = L"Break bubble displayed on desktop!";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_REM_RESET:
                    state->config.eye_breaks_enabled = true;
                    state->config.eye_break_interval_secs = 1200;
                    state->config.eye_break_duration_secs = 20;
                    saveAndNotify(L"Reminder settings reset to defaults!");
                    break;

                // Updates Controls
                case ID_UPD_MASTER_AUTO:
                    state->config.auto_update_check = !state->config.auto_update_check;
                    saveAndNotify(state->config.auto_update_check ? L"Auto update checks enabled" : L"Auto update checks disabled");
                    break;
                case ID_UPD_NOTIFY:
                    state->config.notify_on_update = !state->config.notify_on_update;
                    saveAndNotify(state->config.notify_on_update ? L"Update notifications enabled" : L"Update notifications disabled");
                    break;
                case ID_UPD_AUTO_DOWNLOAD:
                    state->config.auto_download_updates = !state->config.auto_download_updates;
                    saveAndNotify(state->config.auto_download_updates ? L"Auto download updates enabled" : L"Auto download updates disabled");
                    break;
                case ID_UPD_AUTO_INSTALL:
                    state->config.auto_install_updates = !state->config.auto_install_updates;
                    saveAndNotify(state->config.auto_install_updates ? L"Auto install updates enabled" : L"Auto install updates disabled");
                    break;
                case ID_UPD_BTN_CHECK_NOW:
                    if (state->onAction) state->onAction("check_update");
                    state->statusMessage = L"Checking official GitHub releases...";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_UPD_BTN_INSTALL_NOW:
                    if (state->onAction) state->onAction("install_update");
                    state->statusMessage = state->updateReadyToInstall
                        ? L"Launching verified update installer..."
                        : (state->updateAvailable ? L"Starting update download & SHA-256 verification..." : L"Checking update availability...");
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_UPD_RESET:
                    state->config.auto_update_check = true;
                    state->config.notify_on_update = true;
                    state->config.auto_download_updates = false;
                    state->config.auto_install_updates = false;
                    state->config.update_channel = "stable";
                    saveAndNotify(L"Update settings reset to defaults!");
                    break;

                // Advanced Controls
                case ID_ADV_VIEW_LOGS:
                    if (state->onAction) state->onAction("view_logs");
                    state->statusMessage = L"Diagnostic logs opened.";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_ADV_OPEN_APPDATA:
                    if (state->onAction) state->onAction("open_appdata_dir");
                    state->statusMessage = L"Application folder opened.";
                    InvalidateRect(hwnd, NULL, FALSE);
                    break;
                case ID_ADV_RESET_DEFAULTS: {
                    if (MessageBoxW(hwnd, L"Reset ALL Cato settings to factory defaults?\n\nThis will reset behaviors, appearance, and timer configurations.", L"Reset All Settings", MB_YESNO | MB_ICONWARNING) == IDYES) {
                        state->config = AppConfig();
                        state->config.config_version = 4;
                        state->config.mode = PetMode::Balanced;
                        state->config.updateStartWithWindows();
                        state->updateBrushes(getThemePalette(state->config.theme));
                        applyWindowDarkTitleBar(hwnd, state->config.theme);
                        saveAndNotify(L"All settings restored to factory defaults!");
                    }
                    break;
                }
            }
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            if (!state) {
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

            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBM = CreateCompatibleBitmap(hdc, width, height);
            HBITMAP oldBM = (HBITMAP)SelectObject(memDC, memBM);

            ThemePalette pal = getThemePalette(state->config.theme);
            state->hitBoxes.clear();

            // Background
            drawSolidRect(memDC, clientRc, pal.bg);

            // Left Sidebar
            int sbW = state->scaleDpi(196);
            RECT sbRc = { 0, 0, sbW, height };
            drawSolidRect(memDC, sbRc, pal.sidebar);

            RECT sbBorderRc = { sbW - 1, 0, sbW, height };
            drawSolidRect(memDC, sbBorderRc, pal.sidebarBorder);

            // Sidebar Header (Avatar + Title)
            int avX = state->scaleDpi(16);
            int avY = state->scaleDpi(16);
            drawAvatar(memDC, state, avX, avY);

            std::wstring petTitle = utf8ToWideUi(state->config.pet_name);
            if (petTitle.size() > 10) petTitle = petTitle.substr(0, 9) + L"..";
            drawTextWithFont(memDC, petTitle, avX + state->scaleDpi(48), avY + state->scaleDpi(2), pal.textMain, state->fontTitle);
            drawTextWithFont(memDC, L"Desktop Pet", avX + state->scaleDpi(48), avY + state->scaleDpi(22), pal.accent, state->fontSub);

            // Sidebar Tabs (All 11 Dedicated Sections)
            struct TabDef {
                SettingsTab tab;
                const wchar_t* icon;
                const wchar_t* label;
                int controlId;
            } tabs[] = {
                { SettingsTab::General,    L"\u2699",  L"General",        ID_TAB_GENERAL },
                { SettingsTab::Behavior,   L"\U0001F43E", L"Behavior",       ID_TAB_BEHAVIOR },
                { SettingsTab::Cursor,     L"\U0001F5B1", L"Cursor Chase",   ID_TAB_CURSOR },
                { SettingsTab::Toys,       L"\U0001F9F6", L"Toy Play",       ID_TAB_TOYS },
                { SettingsTab::Emotions,   L"\u2764",  L"Emotions",       ID_TAB_EMOTIONS },
                { SettingsTab::Appearance, L"\U0001F3A8", L"Skins & Looks",  ID_TAB_APPEARANCE },
                { SettingsTab::DayNight,   L"\U0001F319", L"Day & Night",    ID_TAB_DAYNIGHT },
                { SettingsTab::Sounds,     L"\U0001F514", L"Sounds",         ID_TAB_SOUNDS },
                { SettingsTab::Reminders,  L"\u23F1",  L"Timer & Breaks", ID_TAB_REMINDERS },
                { SettingsTab::Updates,    L"\u2B06",  L"Update Center",  ID_TAB_UPDATES },
                { SettingsTab::Advanced,   L"\u26A1",  L"Advanced",       ID_TAB_ADVANCED }
            };

            int tabY = state->scaleDpi(68);
            int tabH = state->scaleDpi(30);
            int tabSpacing = state->scaleDpi(4);
            int tabMargin = state->scaleDpi(10);

            for (const auto& item : tabs) {
                bool isActive = (state->activeTab == item.tab);
                bool isHovered = (state->hoveredControlId == item.controlId);
                RECT tabRc = { tabMargin, tabY, sbW - tabMargin, tabY + tabH };

                if (isActive) {
                    drawGlassCard(memDC, tabRc.left, tabRc.top, tabRc.right, tabRc.bottom, state->scaleDpi(10), pal.accent, pal.accentHover, pal.accentHover);
                    // Glowing left pill accent bar
                    RECT barRc = { tabRc.left + state->scaleDpi(4), tabRc.top + state->scaleDpi(6), tabRc.left + state->scaleDpi(7), tabRc.bottom - state->scaleDpi(6) };
                    drawRoundedBox(memDC, barRc.left, barRc.top, barRc.right, barRc.bottom, state->scaleDpi(3), 0x00FFFFFF, 0x00FFFFFF);
                } else if (isHovered) {
                    drawRoundedBox(memDC, tabRc.left, tabRc.top, tabRc.right, tabRc.bottom, state->scaleDpi(10), pal.cardBg, pal.cardBorder);
                }

                COLORREF textColor = isActive ? 0x00FFFFFF : (isHovered ? pal.textMain : pal.textSub);
                std::wstring tabText = std::wstring(item.icon) + L"  " + item.label;
                drawTextWithFont(memDC, tabText, tabRc.left + state->scaleDpi(15), tabRc.top + (tabH - state->scaleDpi(15)) / 2, textColor, state->fontTab);

                state->registerHitBox(tabRc, item.controlId);
                tabY += tabH + tabSpacing;
            }

            // Sidebar Footer with crisp hairline divider (never overlaps tab 11)
            int footerTop = std::max(tabY + state->scaleDpi(8), height - state->scaleDpi(44));
            RECT footSep = { state->scaleDpi(14), footerTop, sbW - state->scaleDpi(14), footerTop + 1 };
            drawSolidRect(memDC, footSep, pal.sidebarBorder);
            drawTextWithFont(memDC, L"Play & be happy :)", state->scaleDpi(16), footerTop + state->scaleDpi(8), pal.accent, state->fontSmall);
            drawTextWithFont(memDC, L"v1.3.2 \u2022 Smooth Glass", state->scaleDpi(16), footerTop + state->scaleDpi(24), pal.textSub, state->fontSmall);

            // Right Content Area Viewport
            int contentX = sbW + state->scaleDpi(24);
            int contentW = width - contentX - state->scaleDpi(28);
            int viewportY = state->scaleDpi(16);
            int viewportBottom = height - state->scaleDpi(44);
            int viewportH = viewportBottom - viewportY;

            HRGN hClip = CreateRectRgn(contentX - 4, viewportY, width - state->scaleDpi(14), viewportBottom);
            SelectClipRgn(memDC, hClip);

            state->clipHitBoxesToViewport = true;
            state->contentViewportRc = { contentX - 4, viewportY, width - state->scaleDpi(14), viewportBottom };

            int virtualY = viewportY - state->scrollY;
            int cardW = contentW;
            int tH = state->scaleDpi(50);
            int sp = state->scaleDpi(10);
            int btnGap = state->scaleDpi(6);

            // Render Content per Active Tab
            switch (state->activeTab) {
                case SettingsTab::General: {
                    drawTextWithFont(memDC, L"General Settings", contentX, virtualY, pal.textMain, state->fontTitle);
                    drawTextWithFont(memDC, L"Startup behavior, window perching, and personalization", contentX, virtualY + state->scaleDpi(26), pal.textSub, state->fontSub);
                    virtualY += state->scaleDpi(56);

                    RECT rcT1 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcT1, L"Start with Windows", L"Automatically launch Cato when Windows boots up", state->config.start_with_windows, ID_GEN_START_WINDOWS);
                    virtualY += tH + sp;

                    RECT rcT2 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcT2, L"Keep on Top", L"Keep Cato floating above ordinary desktop windows", state->config.keep_on_top, ID_GEN_KEEP_ON_TOP);
                    virtualY += tH + sp;

                    RECT rcT3 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcT3, L"Window Sitting", L"Detect active application windows and perch on top ledge", state->config.window_sitting_enabled, ID_GEN_WINDOW_SITTING);
                    virtualY += tH + state->scaleDpi(16);

                    int fH = state->scaleDpi(46);
                    std::wstring nameW = utf8ToWideUi(state->config.pet_name);
                    std::wstring themeW = utf8ToWideUi(state->config.theme);
                    std::wstring langW = utf8ToWideUi(state->config.language);

                    RECT rcF1 = { contentX, virtualY, contentX + cardW, virtualY + fH };
                    drawFieldCard(memDC, state, pal, rcF1, L"Pet Name (Click to Rename)", nameW, false, ID_GEN_PET_NAME_FIELD);
                    virtualY += fH + sp;

                    RECT rcF2 = { contentX, virtualY, contentX + cardW, virtualY + fH };
                    drawFieldCard(memDC, state, pal, rcF2, L"Color Theme", themeW, true, ID_GEN_THEME_FIELD);
                    virtualY += fH + sp;

                    RECT rcF3 = { contentX, virtualY, contentX + cardW, virtualY + fH };
                    drawFieldCard(memDC, state, pal, rcF3, L"Language", langW, true, ID_GEN_LANGUAGE_FIELD);
                    virtualY += fH + state->scaleDpi(18);

                    RECT rcReset = { contentX, virtualY, contentX + state->scaleDpi(200), virtualY + state->scaleDpi(32) };
                    drawActionButton(memDC, state, pal, rcReset, L"\u21BA Reset General to Defaults", false, ID_GEN_RESET);
                    virtualY += state->scaleDpi(40);
                    break;
                }

                case SettingsTab::Behavior: {
                    drawTextWithFont(memDC, L"Autonomous Behavior & Movement", contentX, virtualY, pal.textMain, state->fontTitle);
                    drawTextWithFont(memDC, L"Granular controls for wandering, activities, and personality modes", contentX, virtualY + state->scaleDpi(26), pal.textSub, state->fontSub);
                    virtualY += state->scaleDpi(56);

                    // Master Toggle
                    RECT rcMaster = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcMaster, L"Master Toggle: Enable Autonomous Behaviour", L"Cato explores, wanders, and performs activities on desktop", state->config.autonomous_enabled, ID_BEH_AUTONOMOUS_MASTER);
                    virtualY += tH + state->scaleDpi(16);

                    if (!state->config.autonomous_enabled) {
                        RECT rcNotice = { contentX, virtualY, contentX + cardW, virtualY + state->scaleDpi(44) };
                        drawRoundedBox(memDC, rcNotice.left, rcNotice.top, rcNotice.right, rcNotice.bottom, state->scaleDpi(8), pal.cardBg, pal.cardBorder);
                        drawTextWithFont(memDC, L"\u2139 Autonomous movement is currently paused. Cato rests peacefully in place.", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(14), pal.accent, state->fontBodyBold);
                        virtualY += state->scaleDpi(56);
                    } else {
                        // Movement Mode
                        drawTextWithFont(memDC, L"Surface Movement Mode:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        int bW3 = (cardW - 2 * btnGap) / 3;
                        int bH = state->scaleDpi(34);

                        RECT rcM1 = { contentX, virtualY, contentX + bW3, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcM1, L"Desktop Only", state->config.movement_mode == MovementMode::DesktopOnly, ID_BEH_MOV_DESKTOP);
                        RECT rcM2 = { contentX + bW3 + btnGap, virtualY, contentX + 2 * bW3 + btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcM2, L"Window Sitting", state->config.movement_mode == MovementMode::WindowSitting, ID_BEH_MOV_SITTING);
                        RECT rcM3 = { contentX + 2 * (bW3 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcM3, L"Roam Everywhere", state->config.movement_mode == MovementMode::RoamEverywhere, ID_BEH_MOV_ROAM);
                        virtualY += bH + state->scaleDpi(16);

                        // Personality Mode
                        drawTextWithFont(memDC, L"Pet Personality Mode:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        RECT rcP1 = { contentX, virtualY, contentX + bW3, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcP1, L"Balanced (Recommended)", state->config.mode == PetMode::Balanced, ID_BEH_MODE_BALANCED);
                        RECT rcP2 = { contentX + bW3 + btnGap, virtualY, contentX + 2 * bW3 + btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcP2, L"Playful Mode", state->config.mode == PetMode::Playful, ID_BEH_MODE_PLAYFUL);
                        RECT rcP3 = { contentX + 2 * (bW3 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcP3, L"Sleeping Mode", state->config.mode == PetMode::Sleeping, ID_BEH_MODE_SLEEPING);
                        virtualY += bH + state->scaleDpi(16);

                        // Granular Toggles
                        RECT rcG1 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                        drawToggleCard(memDC, state, pal, rcG1, L"Automatic Walking", L"Allow Cato to walk along the desktop floor and ledges", state->config.automatic_walking_enabled, ID_BEH_AUTO_WALK);
                        virtualY += tH + sp;

                        RECT rcG2 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                        drawToggleCard(memDC, state, pal, rcG2, L"Random Activities", L"Scratching, grooming paws, stretching, and yawning", state->config.random_activities_enabled, ID_BEH_RANDOM_ACT);
                        virtualY += tH + sp;

                        RECT rcG3 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                        drawToggleCard(memDC, state, pal, rcG3, L"Automatic Jumping", L"Allow spontaneous leaping and climbing", state->config.automatic_jumping_enabled, ID_BEH_AUTO_JUMP);
                        virtualY += tH + sp;

                        RECT rcG4 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                        drawToggleCard(memDC, state, pal, rcG4, L"Parachute Jump Enabled", L"Equip Cato with a parachute for dramatic aerial leaps", state->config.parachute_jump_enabled, ID_BEH_PARACHUTE_TOGGLE);
                        virtualY += tH + sp;

                        RECT rcG4b = { contentX, virtualY, contentX + cardW, virtualY + tH };
                        drawToggleCard(memDC, state, pal, rcG4b, L"Idle Animations", L"Enable grooming, scratching, and resting idle animations", state->config.idle_animations_enabled, ID_BEH_IDLE_ANIM);
                        virtualY += tH + sp;

                        RECT rcG5 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                        drawToggleCard(memDC, state, pal, rcG5, L"Desktop Roaming", L"Allow Cato to wander freely across your entire monitor", state->config.desktop_roaming_enabled, ID_BEH_DESKTOP_ROAM);
                        virtualY += tH + sp;

                        // Multipliers
                        drawTextWithFont(memDC, L"Movement Speed Multiplier:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        int bW4 = (cardW - 3 * btnGap) / 4;
                        std::pair<std::wstring, int> spds[] = { {L"0.7x", ID_BEH_SPD_07}, {L"1.0x (Normal)", ID_BEH_SPD_10}, {L"1.5x", ID_BEH_SPD_15}, {L"2.0x (Fast)", ID_BEH_SPD_20} };
                        float spdVals[] = { 0.7f, 1.0f, 1.5f, 2.0f };
                        for (int i = 0; i < 4; i++) {
                            RECT rcB = { contentX + i * (bW4 + btnGap), virtualY, contentX + i * (bW4 + btnGap) + bW4, virtualY + bH };
                            drawSegmentedButton(memDC, state, pal, rcB, spds[i].first, std::abs(state->config.speed_multiplier - spdVals[i]) < 0.1f, spds[i].second);
                        }
                        virtualY += bH + state->scaleDpi(16);

                        drawTextWithFont(memDC, L"Roaming Frequency:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        std::pair<std::wstring, int> roams[] = { {L"0.5x (Calm)", ID_BEH_ROAM_05}, {L"1.0x (Normal)", ID_BEH_ROAM_10}, {L"2.0x (Active)", ID_BEH_ROAM_20} };
                        float roamVals[] = { 0.5f, 1.0f, 2.0f };
                        for (int i = 0; i < 3; i++) {
                            RECT rcB = { contentX + i * (bW3 + btnGap), virtualY, contentX + i * (bW3 + btnGap) + bW3, virtualY + bH };
                            drawSegmentedButton(memDC, state, pal, rcB, roams[i].first, std::abs(state->config.roam_frequency - roamVals[i]) < 0.1f, roams[i].second);
                        }
                        virtualY += bH + state->scaleDpi(16);

                        drawTextWithFont(memDC, L"Jump Frequency:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        std::pair<std::wstring, int> jumps[] = { {L"0.5x (Rare)", ID_BEH_JUMP_05}, {L"1.0x (Normal)", ID_BEH_JUMP_10}, {L"2.0x (Frequent)", ID_BEH_JUMP_20} };
                        float jumpVals[] = { 0.5f, 1.0f, 2.0f };
                        for (int i = 0; i < 3; i++) {
                            RECT rcB = { contentX + i * (bW3 + btnGap), virtualY, contentX + i * (bW3 + btnGap) + bW3, virtualY + bH };
                            drawSegmentedButton(memDC, state, pal, rcB, jumps[i].first, std::abs(state->config.jump_frequency - jumpVals[i]) < 0.1f, jumps[i].second);
                        }
                        virtualY += bH + state->scaleDpi(16);

                        RECT rcParachute = { contentX, virtualY, contentX + state->scaleDpi(220), virtualY + state->scaleDpi(34) };
                        drawActionButton(memDC, state, pal, rcParachute, L"\U0001FA82 Deploy Parachute Jump Now", true, ID_BEH_PARACHUTE_TRIGGER);
                        virtualY += state->scaleDpi(34) + state->scaleDpi(16);
                    }

                    RECT rcReset = { contentX, virtualY, contentX + state->scaleDpi(210), virtualY + state->scaleDpi(32) };
                    drawActionButton(memDC, state, pal, rcReset, L"\u21BA Reset Behavior to Defaults", false, ID_BEH_RESET);
                    virtualY += state->scaleDpi(40);
                    break;
                }

                case SettingsTab::Cursor: {
                    drawTextWithFont(memDC, L"Cursor Interaction & Chasing", contentX, virtualY, pal.textMain, state->fontTitle);
                    drawTextWithFont(memDC, L"Non-intrusive cursor tracking, head gaze, following, and playful pouncing", contentX, virtualY + state->scaleDpi(26), pal.textSub, state->fontSub);
                    virtualY += state->scaleDpi(56);

                    RECT rcMaster = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcMaster, L"Master Toggle: Cursor Interaction", L"Allows Cato to acknowledge and interact with your cursor", state->config.cursor_interaction_enabled, ID_CUR_MASTER);
                    virtualY += tH + state->scaleDpi(16);

                    if (!state->config.cursor_interaction_enabled) {
                        RECT rcNotice = { contentX, virtualY, contentX + cardW, virtualY + state->scaleDpi(44) };
                        drawRoundedBox(memDC, rcNotice.left, rcNotice.top, rcNotice.right, rcNotice.bottom, state->scaleDpi(8), pal.cardBg, pal.cardBorder);
                        drawTextWithFont(memDC, L"\u2139 Cursor tracking is disabled. Cato ignores mouse pointer movements.", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(14), pal.accent, state->fontBodyBold);
                        virtualY += state->scaleDpi(56);
                    } else {
                        drawTextWithFont(memDC, L"Cursor Interaction Mode:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        int bW3 = (cardW - 2 * btnGap) / 3;
                        int bH = state->scaleDpi(34);

                        // Row 1: Basic Modes
                        RECT rcC1 = { contentX, virtualY, contentX + bW3, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcC1, L"Disabled", state->config.cursor_mode == 0, ID_CUR_MODE_DISABLED);
                        RECT rcC2 = { contentX + bW3 + btnGap, virtualY, contentX + 2 * bW3 + btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcC2, L"Look at Cursor (Default)", state->config.cursor_mode == 1, ID_CUR_MODE_LOOK);
                        RECT rcC3 = { contentX + 2 * (bW3 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcC3, L"Follow Cursor", state->config.cursor_mode == 2, ID_CUR_MODE_FOLLOW);
                        virtualY += bH + state->scaleDpi(10);

                        // Row 2: Chase & Instant Tracking
                        int bW2 = (cardW - btnGap) / 2;
                        RECT rcC4 = { contentX, virtualY, contentX + bW2, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcC4, L"Playful Chase", state->config.cursor_mode == 3, ID_CUR_MODE_CHASE);
                        RECT rcC5 = { contentX + bW2 + btnGap, virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcC5, L"\u26A1 Full Instant Tracking (Fast)", state->config.cursor_mode == 4, ID_CUR_MODE_INSTANT);
                        virtualY += bH + state->scaleDpi(16);

                        drawTextWithFont(memDC, L"Safe Follow Distance:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        int bW4 = (cardW - 3 * btnGap) / 4;
                        RECT rcD0 = { contentX, virtualY, contentX + bW4, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcD0, L"Tight (25px)", std::abs(state->config.cursor_min_distance - 25.0f) < 5.0f, ID_CUR_DIST_TIGHT);
                        RECT rcD1 = { contentX + bW4 + btnGap, virtualY, contentX + 2 * bW4 + btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcD1, L"Close (60px)", std::abs(state->config.cursor_min_distance - 60.0f) < 5.0f, ID_CUR_DIST_CLOSE);
                        RECT rcD2 = { contentX + 2 * (bW4 + btnGap), virtualY, contentX + 3 * bW4 + 2 * btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcD2, L"Safe (100px)", std::abs(state->config.cursor_min_distance - 100.0f) < 5.0f, ID_CUR_DIST_SAFE);
                        RECT rcD3 = { contentX + 3 * (bW4 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcD3, L"Spacious (150px)", std::abs(state->config.cursor_min_distance - 150.0f) < 5.0f, ID_CUR_DIST_FAR);
                        virtualY += bH + state->scaleDpi(16);

                        drawTextWithFont(memDC, L"Following Speed Multiplier:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        RECT rcS1 = { contentX, virtualY, contentX + bW4, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcS1, L"Gentle (0.7x)", std::abs(state->config.cursor_follow_speed - 0.7f) < 0.1f, ID_CUR_SPD_GENTLE);
                        RECT rcS2 = { contentX + bW4 + btnGap, virtualY, contentX + 2 * bW4 + btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcS2, L"Normal (1.0x)", std::abs(state->config.cursor_follow_speed - 1.0f) < 0.1f, ID_CUR_SPD_NORMAL);
                        RECT rcS3 = { contentX + 2 * (bW4 + btnGap), virtualY, contentX + 3 * bW4 + 2 * btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcS3, L"Agile (1.5x)", std::abs(state->config.cursor_follow_speed - 1.5f) < 0.1f, ID_CUR_SPD_AGILE);
                        RECT rcS4 = { contentX + 3 * (bW4 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcS4, L"Sprint (3.0x)", std::abs(state->config.cursor_follow_speed - 3.0f) < 0.1f, ID_CUR_SPD_INSTANT);
                        virtualY += bH + state->scaleDpi(16);

                        RECT rcOnlyVis = { contentX, virtualY, contentX + cardW, virtualY + tH };
                        drawToggleCard(memDC, state, pal, rcOnlyVis, L"Only Track When Cato Is Visible", L"Pause cursor tracking automatically whenever Cato is hidden", state->config.cursor_only_when_visible, ID_CUR_ONLY_VISIBLE);
                        virtualY += tH + state->scaleDpi(14);

                        RECT rcReassure = { contentX, virtualY, contentX + cardW, virtualY + state->scaleDpi(44) };
                        drawRoundedBox(memDC, rcReassure.left, rcReassure.top, rcReassure.right, rcReassure.bottom, state->scaleDpi(8), pal.cardBg, pal.cardBorder);
                        drawTextWithFont(memDC, L"\U0001F6E1 Full tracking matches cursor motion instantly across dual monitors without blocking clicks.", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(14), pal.textSub, state->fontSmall);
                        virtualY += state->scaleDpi(56);
                    }

                    RECT rcReset = { contentX, virtualY, contentX + state->scaleDpi(210), virtualY + state->scaleDpi(32) };
                    drawActionButton(memDC, state, pal, rcReset, L"\u21BA Reset Cursor to Defaults", false, ID_CUR_RESET);
                    virtualY += state->scaleDpi(40);
                    break;
                }

                case SettingsTab::Toys: {
                    drawTextWithFont(memDC, L"Desktop Toy Interaction", contentX, virtualY, pal.textMain, state->fontTitle);
                    drawTextWithFont(memDC, L"Physical desktop toys for Cato to swat, bat, and pounce across the screen", contentX, virtualY + state->scaleDpi(26), pal.textSub, state->fontSub);
                    virtualY += state->scaleDpi(56);

                    RECT rcMaster = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcMaster, L"Master Toggle: Toy Interaction", L"Spawn and play with desktop toys", state->config.toy_interaction_enabled, ID_TOY_MASTER);
                    virtualY += tH + state->scaleDpi(16);

                    if (!state->config.toy_interaction_enabled) {
                        RECT rcNotice = { contentX, virtualY, contentX + cardW, virtualY + state->scaleDpi(44) };
                        drawRoundedBox(memDC, rcNotice.left, rcNotice.top, rcNotice.right, rcNotice.bottom, state->scaleDpi(8), pal.cardBg, pal.cardBorder);
                        drawTextWithFont(memDC, L"\u2139 Toy interaction is disabled. Active toys are hidden and physics stopped.", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(14), pal.accent, state->fontBodyBold);
                        virtualY += state->scaleDpi(56);
                    } else {
                        drawTextWithFont(memDC, L"Active Desktop Toy:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        int bW5 = (cardW - 4 * btnGap) / 5;
                        int bH = state->scaleDpi(34);

                        RECT rcTy1 = { contentX, virtualY, contentX + bW5, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcTy1, L"Yarn Ball", state->config.active_toy_type == 1, ID_TOY_TYPE_YARN);
                        RECT rcTy2 = { contentX + bW5 + btnGap, virtualY, contentX + 2 * bW5 + btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcTy2, L"Red Ball", state->config.active_toy_type == 2, ID_TOY_TYPE_RED);
                        RECT rcTy3 = { contentX + 2 * (bW5 + btnGap), virtualY, contentX + 3 * bW5 + 2 * btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcTy3, L"Feather Toy", state->config.active_toy_type == 3, ID_TOY_TYPE_FEATHER);
                        RECT rcTy4 = { contentX + 3 * (bW5 + btnGap), virtualY, contentX + 4 * bW5 + 3 * btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcTy4, L"Laser Dot", state->config.active_toy_type == 4, ID_TOY_TYPE_LASER);
                        RECT rcTy5 = { contentX + 4 * (bW5 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcTy5, L"No Toy", state->config.active_toy_type == 0, ID_TOY_TYPE_NONE);
                        virtualY += bH + state->scaleDpi(16);

                        RECT rcT1 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                        drawToggleCard(memDC, state, pal, rcT1, L"Automatic Toy Interaction", L"Cato stalks, swats, and bats toys autonomously", state->config.auto_toy_interaction, ID_TOY_AUTO_PLAY);
                        virtualY += tH + sp;

                        RECT rcT2 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                        drawToggleCard(memDC, state, pal, rcT2, L"Toy Floor Gravity & Physics", L"Enables realistic floor bouncing and screen-edge collisions", state->config.toy_physics_enabled, ID_TOY_PHYSICS);
                        virtualY += tH + state->scaleDpi(16);

                        int bW3_toy = (cardW - 2 * btnGap) / 3;
                        drawTextWithFont(memDC, L"Toy Bounce Intensity:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        RECT rcBo1 = { contentX, virtualY, contentX + bW3_toy, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcBo1, L"Low (Soft)", std::abs(state->config.toy_bounce_intensity - 0.45f) < 0.08f, ID_TOY_BOUNCE_LOW);
                        RECT rcBo2 = { contentX + bW3_toy + btnGap, virtualY, contentX + 2 * bW3_toy + btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcBo2, L"Medium (Normal)", std::abs(state->config.toy_bounce_intensity - 0.65f) < 0.08f, ID_TOY_BOUNCE_MED);
                        RECT rcBo3 = { contentX + 2 * (bW3_toy + btnGap), virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcBo3, L"High (Bouncy)", std::abs(state->config.toy_bounce_intensity - 0.85f) < 0.08f, ID_TOY_BOUNCE_HIGH);
                        virtualY += bH + state->scaleDpi(16);

                        drawTextWithFont(memDC, L"Toy Interaction Frequency:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        RECT rcFr1 = { contentX, virtualY, contentX + bW3_toy, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcFr1, L"Relaxed (0.5x)", std::abs(state->config.toy_interaction_frequency - 0.5f) < 0.1f, ID_TOY_FREQ_RELAXED);
                        RECT rcFr2 = { contentX + bW3_toy + btnGap, virtualY, contentX + 2 * bW3_toy + btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcFr2, L"Normal (1.0x)", std::abs(state->config.toy_interaction_frequency - 1.0f) < 0.1f, ID_TOY_FREQ_NORMAL);
                        RECT rcFr3 = { contentX + 2 * (bW3_toy + btnGap), virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcFr3, L"Active (1.5x)", std::abs(state->config.toy_interaction_frequency - 1.5f) < 0.1f, ID_TOY_FREQ_ACTIVE);
                        virtualY += bH + state->scaleDpi(16);

                        int bW2 = (cardW - btnGap) / 2;
                        RECT rcBtnSpawn = { contentX, virtualY, contentX + bW2, virtualY + state->scaleDpi(34) };
                        drawActionButton(memDC, state, pal, rcBtnSpawn, L"\U0001F3B3 Spawn Toy at Center", true, ID_TOY_BTN_SPAWN);

                        RECT rcBtnClear = { contentX + bW2 + btnGap, virtualY, contentX + cardW, virtualY + state->scaleDpi(34) };
                        drawActionButton(memDC, state, pal, rcBtnClear, L"\u274C Remove All Active Toys", false, ID_TOY_BTN_CLEAR);
                        virtualY += state->scaleDpi(34) + state->scaleDpi(18);
                    }

                    RECT rcReset = { contentX, virtualY, contentX + state->scaleDpi(200), virtualY + state->scaleDpi(32) };
                    drawActionButton(memDC, state, pal, rcReset, L"\u21BA Reset Toys to Defaults", false, ID_TOY_RESET);
                    virtualY += state->scaleDpi(40);
                    break;
                }

                case SettingsTab::Emotions: {
                    drawTextWithFont(memDC, L"Emotion & Expression System", contentX, virtualY, pal.textMain, state->fontTitle);
                    drawTextWithFont(memDC, L"Facial expressions and floating mood particles responding to interactions", contentX, virtualY + state->scaleDpi(26), pal.textSub, state->fontSub);
                    virtualY += state->scaleDpi(56);

                    RECT rcMaster = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcMaster, L"Master Toggle: Emotion System", L"Enables expressive emotion reactions and mood particles", state->config.emotions_enabled, ID_EMO_MASTER);
                    virtualY += tH + state->scaleDpi(16);

                    if (!state->config.emotions_enabled) {
                        RECT rcNotice = { contentX, virtualY, contentX + cardW, virtualY + state->scaleDpi(44) };
                        drawRoundedBox(memDC, rcNotice.left, rcNotice.top, rcNotice.right, rcNotice.bottom, state->scaleDpi(8), pal.cardBg, pal.cardBorder);
                        drawTextWithFont(memDC, L"\u2139 Emotion system disabled. Cato displays standard peaceful animations.", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(14), pal.accent, state->fontBodyBold);
                        virtualY += state->scaleDpi(56);
                    } else {
                        drawTextWithFont(memDC, L"Emotion Intensity:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        int bW3 = (cardW - 2 * btnGap) / 3;
                        int bH = state->scaleDpi(34);

                        RECT rcI1 = { contentX, virtualY, contentX + bW3, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcI1, L"Subtle", state->config.emotion_intensity == 0, ID_EMO_INTENSITY_SUBTLE);
                        RECT rcI2 = { contentX + bW3 + btnGap, virtualY, contentX + 2 * bW3 + btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcI2, L"Normal (Default)", state->config.emotion_intensity == 1, ID_EMO_INTENSITY_NORMAL);
                        RECT rcI3 = { contentX + 2 * (bW3 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcI3, L"Expressive", state->config.emotion_intensity == 2, ID_EMO_INTENSITY_EXPRESSIVE);
                        virtualY += bH + state->scaleDpi(16);

                        RECT rcAuto = { contentX, virtualY, contentX + cardW, virtualY + tH };
                        drawToggleCard(memDC, state, pal, rcAuto, L"Automatic Mood Transitions", L"Adapts naturally to petting, dragging, toys, and night time", state->config.auto_emotions_enabled, ID_EMO_AUTO_CHANGE);
                        virtualY += tH + state->scaleDpi(16);

                        drawTextWithFont(memDC, L"Emotion Display Duration:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        RECT rcED1 = { contentX, virtualY, contentX + bW3, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcED1, L"Brief (2s)", state->config.emotion_duration_secs == 2, ID_EMO_DUR_2S);
                        RECT rcED2 = { contentX + bW3 + btnGap, virtualY, contentX + 2 * bW3 + btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcED2, L"Normal (3s)", state->config.emotion_duration_secs == 3, ID_EMO_DUR_3S);
                        RECT rcED3 = { contentX + 2 * (bW3 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcED3, L"Extended (5s)", state->config.emotion_duration_secs == 5, ID_EMO_DUR_5S);
                        virtualY += bH + state->scaleDpi(16);

                        drawTextWithFont(memDC, L"Test Expression Reaction (Click to Trigger):", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        int bW7 = (cardW - 6 * btnGap) / 7;
                        struct EmoBtnDef {
                            const wchar_t* label;
                            int id;
                        } emoBtns[7] = {
                            { L"Happy \u2665", ID_EMO_TRIGGER_HAPPY },
                            { L"Curious ?", ID_EMO_TRIGGER_CURIOUS },
                            { L"Sleepy Zzz", ID_EMO_TRIGGER_SLEEPY },
                            { L"Excited \u2728", ID_EMO_TRIGGER_EXCITED },
                            { L"Annoyed !!", ID_EMO_TRIGGER_ANNOYED },
                            { L"Relaxed ~", ID_EMO_TRIGGER_RELAXED },
                            { L"Surprise !", ID_EMO_TRIGGER_SURPRISED }
                        };
                        for (int i = 0; i < 7; i++) {
                            RECT rcEB = { contentX + i * (bW7 + btnGap), virtualY, contentX + i * (bW7 + btnGap) + bW7, virtualY + bH };
                            drawSegmentedButton(memDC, state, pal, rcEB, emoBtns[i].label, false, emoBtns[i].id);
                        }
                        virtualY += bH + state->scaleDpi(18);
                    }

                    RECT rcReset = { contentX, virtualY, contentX + state->scaleDpi(200), virtualY + state->scaleDpi(32) };
                    drawActionButton(memDC, state, pal, rcReset, L"\u21BA Reset Emotions to Defaults", false, ID_EMO_RESET);
                    virtualY += state->scaleDpi(40);
                    break;
                }

                case SettingsTab::Appearance: {
                    drawTextWithFont(memDC, L"Appearance & Skin Manager", contentX, virtualY, pal.textMain, state->fontTitle);
                    drawTextWithFont(memDC, L"Choose built-in handcrafted breeds, accessories, or import custom PNG spritesheets", contentX, virtualY + state->scaleDpi(26), pal.textSub, state->fontSub);
                    virtualY += state->scaleDpi(54);

                    // Live Animated Companion Preview Card
                    int previewH = state->scaleDpi(126);
                    RECT rcPreview = { contentX, virtualY, contentX + cardW, virtualY + previewH };
                    drawLiveCatPreview(memDC, state, pal, rcPreview);
                    virtualY += previewH + state->scaleDpi(16);

                    // Master Toggle
                    RECT rcMaster = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcMaster, L"Enable Custom Skins Support", L"Import PNG spritesheets from %APPDATA%\\Cato\\skins\\", state->config.custom_skins_enabled, ID_APP_MASTER);
                    virtualY += tH + state->scaleDpi(16);

                    drawTextWithFont(memDC, L"Select Built-in Breed:", contentX, virtualY, pal.textMain, state->fontSection);
                    virtualY += state->scaleDpi(22);
                    int bW3 = (cardW - 2 * btnGap) / 3;
                    int bH = state->scaleDpi(34);

                    RECT rcB1 = { contentX, virtualY, contentX + bW3, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcB1, L"Classic Cato (Tabby)", state->config.cat_breed == CatBreed::ClassicCato, ID_APP_BREED_CLASSIC);
                    RECT rcB2 = { contentX + bW3 + btnGap, virtualY, contentX + 2 * bW3 + btnGap, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcB2, L"Ginger Tabby", state->config.cat_breed == CatBreed::GingerTabby, ID_APP_BREED_GINGER);
                    RECT rcB3 = { contentX + 2 * (bW3 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcB3, L"Tuxedo", state->config.cat_breed == CatBreed::Tuxedo, ID_APP_BREED_TUXEDO);
                    virtualY += bH + btnGap;

                    RECT rcB4 = { contentX, virtualY, contentX + bW3, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcB4, L"Calico", state->config.cat_breed == CatBreed::Calico, ID_APP_BREED_CALICO);
                    RECT rcB5 = { contentX + bW3 + btnGap, virtualY, contentX + 2 * bW3 + btnGap, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcB5, L"Midnight Black", state->config.cat_breed == CatBreed::MidnightBlack, ID_APP_BREED_BLACK);
                    RECT rcB6 = { contentX + 2 * (bW3 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcB6, L"Siamese", state->config.cat_breed == CatBreed::Siamese, ID_APP_BREED_SIAMESE);
                    virtualY += bH + state->scaleDpi(16);

                    // Custom Wearable Accessories (Hats & Glasses)
                    drawTextWithFont(memDC, L"Custom Wearable Accessories (Hats & Glasses):", contentX, virtualY, pal.textMain, state->fontSection);
                    virtualY += state->scaleDpi(22);
                    int bW4_acc = (cardW - 3 * btnGap) / 4;
                    int bW3_acc = (cardW - 2 * btnGap) / 3;

                    RECT rcA0 = { contentX, virtualY, contentX + bW4_acc, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcA0, L"None (Natural)", state->config.active_accessory == CatAccessory::None, ID_APP_ACC_NONE);
                    RECT rcA1 = { contentX + bW4_acc + btnGap, virtualY, contentX + 2 * bW4_acc + btnGap, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcA1, L"\U0001F3A9 Top Hat", state->config.active_accessory == CatAccessory::TopHat, ID_APP_ACC_TOPHAT);
                    RECT rcA2 = { contentX + 2 * (bW4_acc + btnGap), virtualY, contentX + 3 * bW4_acc + 2 * btnGap, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcA2, L"\U0001F576\uFE0F Sunglasses", state->config.active_accessory == CatAccessory::Sunglasses, ID_APP_ACC_SUNGLASSES);
                    RECT rcA3 = { contentX + 3 * (bW4_acc + btnGap), virtualY, contentX + cardW, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcA3, L"\U0001F973 Party Hat", state->config.active_accessory == CatAccessory::PartyHat, ID_APP_ACC_PARTYHAT);
                    virtualY += bH + btnGap;

                    RECT rcA4 = { contentX, virtualY, contentX + bW3_acc, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcA4, L"\u2744\uFE0F Winter Beanie", state->config.active_accessory == CatAccessory::WinterBeanie, ID_APP_ACC_BEANIE);
                    RECT rcA5 = { contentX + bW3_acc + btnGap, virtualY, contentX + 2 * bW3_acc + btnGap, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcA5, L"\U0001F380 Bowtie", state->config.active_accessory == CatAccessory::Bowtie, ID_APP_ACC_BOWTIE);
                    RECT rcA6 = { contentX + 2 * (bW3_acc + btnGap), virtualY, contentX + cardW, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcA6, L"\U0001F451 Royal Crown", state->config.active_accessory == CatAccessory::Crown, ID_APP_ACC_CROWN);
                    virtualY += bH + state->scaleDpi(16);

                    // Scale
                    drawTextWithFont(memDC, L"Pet Display Scale:", contentX, virtualY, pal.textMain, state->fontSection);
                    virtualY += state->scaleDpi(22);
                    int bW4 = (cardW - 3 * btnGap) / 4;
                    RECT rcS1 = { contentX, virtualY, contentX + bW4, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcS1, L"1.0x (Original)", std::abs(state->config.scale - 1.0f) < 0.1f, ID_APP_SCALE_1);
                    RECT rcS2 = { contentX + bW4 + btnGap, virtualY, contentX + 2 * bW4 + btnGap, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcS2, L"2.0x (Crisp Pixel)", std::abs(state->config.scale - 2.0f) < 0.1f, ID_APP_SCALE_2);
                    RECT rcS3 = { contentX + 2 * (bW4 + btnGap), virtualY, contentX + 3 * bW4 + 2 * btnGap, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcS3, L"3.0x", std::abs(state->config.scale - 3.0f) < 0.1f, ID_APP_SCALE_3);
                    RECT rcS4 = { contentX + 3 * (bW4 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcS4, L"4.0x (Extra Large)", std::abs(state->config.scale - 4.0f) < 0.1f, ID_APP_SCALE_4);
                    virtualY += bH + state->scaleDpi(16);

                    // Opacity
                    drawTextWithFont(memDC, L"Window Opacity:", contentX, virtualY, pal.textMain, state->fontSection);
                    virtualY += state->scaleDpi(22);
                    RECT rcO1 = { contentX, virtualY, contentX + bW4, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcO1, L"100% Solid", std::abs(state->config.opacity - 1.0f) < 0.05f, ID_APP_OPAC_100);
                    RECT rcO2 = { contentX + bW4 + btnGap, virtualY, contentX + 2 * bW4 + btnGap, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcO2, L"90%", std::abs(state->config.opacity - 0.90f) < 0.05f, ID_APP_OPAC_90);
                    RECT rcO3 = { contentX + 2 * (bW4 + btnGap), virtualY, contentX + 3 * bW4 + 2 * btnGap, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcO3, L"75%", std::abs(state->config.opacity - 0.75f) < 0.05f, ID_APP_OPAC_75);
                    RECT rcO4 = { contentX + 3 * (bW4 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcO4, L"60% Translucent", std::abs(state->config.opacity - 0.60f) < 0.05f, ID_APP_OPAC_60);
                    virtualY += bH + state->scaleDpi(16);

                    // Animation Frame Rate Quality
                    drawTextWithFont(memDC, L"Animation Frame Rate:", contentX, virtualY, pal.textMain, state->fontSection);
                    virtualY += state->scaleDpi(22);
                    int bW2 = (cardW - btnGap) / 2;
                    bool is30Fps = (state->config.anim_quality.find("30") != std::string::npos);
                    RECT rcQ1 = { contentX, virtualY, contentX + bW2, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcQ1, L"High (60 FPS Smooth)", !is30Fps, ID_APP_QUAL_60);
                    RECT rcQ2 = { contentX + bW2 + btnGap, virtualY, contentX + cardW, virtualY + bH };
                    drawSegmentedButton(memDC, state, pal, rcQ2, L"Retro (30 FPS Low CPU)", is30Fps, ID_APP_QUAL_30);
                    virtualY += bH + state->scaleDpi(16);

                    // Installed Custom Skins Selector
                    if (state->config.custom_skins_enabled) {
                        drawTextWithFont(memDC, L"Installed Custom Skins (%APPDATA%\\Cato\\skins\\):", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        if (state->discoveredSkins.empty()) {
                            RECT rcEmpty = { contentX, virtualY, contentX + cardW, virtualY + state->scaleDpi(38) };
                            drawRoundedBox(memDC, rcEmpty.left, rcEmpty.top, rcEmpty.right, rcEmpty.bottom, state->scaleDpi(8), pal.cardBg, pal.cardBorder);
                            drawTextWithFont(memDC, L"No custom skin folders found yet. Add a folder with skin.json + sprites.png and click Refresh.", contentX + state->scaleDpi(12), virtualY + state->scaleDpi(11), pal.textSub, state->fontSmall);
                            virtualY += state->scaleDpi(46);
                        } else {
                            int cols = 3;
                            int skW = (cardW - (cols - 1) * btnGap) / cols;
                            for (size_t i = 0; i < state->discoveredSkins.size(); ++i) {
                                int col = (int)(i % cols);
                                int rowX = contentX + col * (skW + btnGap);
                                int rowR = (col == cols - 1) ? (contentX + cardW) : (rowX + skW);
                                RECT rcSk = { rowX, virtualY, rowR, virtualY + bH };
                                bool isSel = (state->config.active_custom_skin == state->discoveredSkins[i]);
                                drawSegmentedButton(memDC, state, pal, rcSk, utf8ToWideUi(state->discoveredSkins[i]), isSel, ID_APP_CUSTOM_SKIN_BASE + (int)i);
                                if (col == cols - 1 || i + 1 == state->discoveredSkins.size()) {
                                    virtualY += bH + btnGap;
                                }
                            }
                            virtualY += state->scaleDpi(8);
                        }
                    }

                    int bW3_sk = (cardW - 2 * btnGap) / 3;
                    RECT rcBtnSkins = { contentX, virtualY, contentX + bW3_sk, virtualY + state->scaleDpi(34) };
                    drawActionButton(memDC, state, pal, rcBtnSkins, L"\U0001F4C2 Open Skins Folder", true, ID_APP_BTN_OPEN_SKINS);

                    RECT rcBtnRef = { contentX + bW3_sk + btnGap, virtualY, contentX + 2 * bW3_sk + btnGap, virtualY + state->scaleDpi(34) };
                    drawActionButton(memDC, state, pal, rcBtnRef, L"\u21BB Refresh Skins", false, ID_APP_BTN_REFRESH_SKINS);

                    RECT rcBtnDefSkin = { contentX + 2 * (bW3_sk + btnGap), virtualY, contentX + cardW, virtualY + state->scaleDpi(34) };
                    drawActionButton(memDC, state, pal, rcBtnDefSkin, L"\u21BA Default Built-in", false, ID_APP_BTN_RESTORE_DEFAULT_SKIN);
                    virtualY += state->scaleDpi(34) + state->scaleDpi(16);

                    RECT rcReset = { contentX, virtualY, contentX + state->scaleDpi(210), virtualY + state->scaleDpi(32) };
                    drawActionButton(memDC, state, pal, rcReset, L"\u21BA Reset Appearance to Defaults", false, ID_APP_RESET);
                    virtualY += state->scaleDpi(40);
                    break;
                }

                case SettingsTab::DayNight: {
                    drawTextWithFont(memDC, L"Day & Night Diurnal Cycle", contentX, virtualY, pal.textMain, state->fontTitle);
                    drawTextWithFont(memDC, L"Synchronize Cato's energy, sleep schedule, and lighting with your local clock", contentX, virtualY + state->scaleDpi(26), pal.textSub, state->fontSub);
                    virtualY += state->scaleDpi(56);

                    RECT rcMaster = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcMaster, L"Master Toggle: Day/Night Cycle", L"Enables time-of-day behavioral and visual ambiance adjustments", state->config.day_night_enabled, ID_DN_MASTER);
                    virtualY += tH + state->scaleDpi(16);

                    if (!state->config.day_night_enabled) {
                        RECT rcNotice = { contentX, virtualY, contentX + cardW, virtualY + state->scaleDpi(44) };
                        drawRoundedBox(memDC, rcNotice.left, rcNotice.top, rcNotice.right, rcNotice.bottom, state->scaleDpi(8), pal.cardBg, pal.cardBorder);
                        drawTextWithFont(memDC, L"\u2139 Day/Night cycle is disabled. Cato remains in Normal Mode at all hours.", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(14), pal.accent, state->fontBodyBold);
                        virtualY += state->scaleDpi(56);
                    } else {
                        drawTextWithFont(memDC, L"Cycle Mode:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        int bW4 = (cardW - 3 * btnGap) / 4;
                        int bH = state->scaleDpi(34);

                        RECT rcD1 = { contentX, virtualY, contentX + bW4, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcD1, L"Normal (Static)", state->config.day_night_mode == 0, ID_DN_MODE_NORMAL);
                        RECT rcD2 = { contentX + bW4 + btnGap, virtualY, contentX + 2 * bW4 + btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcD2, L"Automatic (Clock)", state->config.day_night_mode == 1, ID_DN_MODE_AUTO);
                        RECT rcD3 = { contentX + 2 * (bW4 + btnGap), virtualY, contentX + 3 * bW4 + 2 * btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcD3, L"Always Day", state->config.day_night_mode == 2, ID_DN_MODE_DAY);
                        RECT rcD4 = { contentX + 3 * (bW4 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcD4, L"Always Night", state->config.day_night_mode == 3, ID_DN_MODE_NIGHT);
                        virtualY += bH + state->scaleDpi(16);

                        // Day & Night Automatic Schedule Hours
                        int bW3_dn = (cardW - 2 * btnGap) / 3;
                        drawTextWithFont(memDC, L"Daytime Start Hour:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        RECT rcDH1 = { contentX, virtualY, contentX + bW3_dn, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcDH1, L"06:00 AM", state->config.day_start_hour == 6, ID_DN_START_DAY_6);
                        RECT rcDH2 = { contentX + bW3_dn + btnGap, virtualY, contentX + 2 * bW3_dn + btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcDH2, L"07:00 AM", state->config.day_start_hour == 7, ID_DN_START_DAY_7);
                        RECT rcDH3 = { contentX + 2 * (bW3_dn + btnGap), virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcDH3, L"08:00 AM", state->config.day_start_hour == 8, ID_DN_START_DAY_8);
                        virtualY += bH + state->scaleDpi(16);

                        drawTextWithFont(memDC, L"Nighttime Start Hour:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);
                        RECT rcNH1 = { contentX, virtualY, contentX + bW4, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcNH1, L"19:00", state->config.night_start_hour == 19, ID_DN_START_NIGHT_19);
                        RECT rcNH2 = { contentX + bW4 + btnGap, virtualY, contentX + 2 * bW4 + btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcNH2, L"20:00", state->config.night_start_hour == 20, ID_DN_START_NIGHT_20);
                        RECT rcNH3 = { contentX + 2 * (bW4 + btnGap), virtualY, contentX + 3 * bW4 + 2 * btnGap, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcNH3, L"21:00", state->config.night_start_hour == 21, ID_DN_START_NIGHT_21);
                        RECT rcNH4 = { contentX + 3 * (bW4 + btnGap), virtualY, contentX + cardW, virtualY + bH };
                        drawSegmentedButton(memDC, state, pal, rcNH4, L"22:00", state->config.night_start_hour == 22, ID_DN_START_NIGHT_22);
                        virtualY += bH + state->scaleDpi(16);

                        RECT rcT1 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                        drawToggleCard(memDC, state, pal, rcT1, L"Nighttime Behavior Adjustments", L"Cato takes longer naps and calmer walks after sunset", state->config.night_behavior_adjustments, ID_DN_BEHAVIOR_ADJUST);
                        virtualY += tH + sp;

                        RECT rcT2 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                        drawToggleCard(memDC, state, pal, rcT2, L"Nighttime Visual Effects", L"Applies subtle cool nocturnal ambient lighting", state->config.night_visual_effects, ID_DN_VISUAL_EFFECTS);
                        virtualY += tH + sp;

                        RECT rcT3 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                        drawToggleCard(memDC, state, pal, rcT3, L"Night Auto-Sleep Behavior", L"Cato curls up to sleep automatically during nighttime hours", state->config.night_sleep_behavior, ID_DN_SLEEP_BEHAVIOR);
                        virtualY += tH + state->scaleDpi(16);
                    }

                    RECT rcReset = { contentX, virtualY, contentX + state->scaleDpi(210), virtualY + state->scaleDpi(32) };
                    drawActionButton(memDC, state, pal, rcReset, L"\u21BA Reset Day/Night to Defaults", false, ID_DN_RESET);
                    virtualY += state->scaleDpi(40);
                    break;
                }

                case SettingsTab::Sounds: {
                    drawTextWithFont(memDC, L"Audio & Feline Sound Effects", contentX, virtualY, pal.textMain, state->fontTitle);
                    drawTextWithFont(memDC, L"Authentic cat vocalizations, purrs, chirps, swat sounds, and focus alerts", contentX, virtualY + state->scaleDpi(26), pal.textSub, state->fontSub);
                    virtualY += state->scaleDpi(56);

                    RECT rcSnd = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcSnd, L"Master Toggle: Audio Effects", L"Enable or mute all companion sound effects", state->config.sound_enabled, ID_SND_ENABLE);
                    virtualY += tH + state->scaleDpi(16);

                    if (!state->config.sound_enabled) {
                        RECT rcNotice = { contentX, virtualY, contentX + cardW, virtualY + state->scaleDpi(44) };
                        drawRoundedBox(memDC, rcNotice.left, rcNotice.top, rcNotice.right, rcNotice.bottom, state->scaleDpi(8), pal.cardBg, pal.cardBorder);
                        drawTextWithFont(memDC, L"\U0001F507 Audio effects are muted. Cato will be completely silent.", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(14), pal.accent, state->fontBodyBold);
                        virtualY += state->scaleDpi(56);
                    } else {
                        drawTextWithFont(memDC, L"Master Volume Level:", contentX, virtualY, pal.textMain, state->fontSection);
                        virtualY += state->scaleDpi(22);

                        int bW4 = (cardW - 3 * btnGap) / 4;
                        int bH = state->scaleDpi(34);
                        std::pair<std::wstring, int> volBtns[] = {
                            { L"Mute (0%)", ID_SND_VOL_0 },
                            { L"30%", ID_SND_VOL_30 },
                            { L"70%", ID_SND_VOL_70 },
                            { L"100%", ID_SND_VOL_100 }
                        };
                        int curVol = (state->config.volume == 0) ? 0 : ((state->config.volume <= 40) ? 1 : ((state->config.volume <= 80) ? 2 : 3));
                        for (int i = 0; i < 4; i++) {
                            RECT rcB = { contentX + i * (bW4 + btnGap), virtualY, contentX + i * (bW4 + btnGap) + bW4, virtualY + bH };
                            drawSegmentedButton(memDC, state, pal, rcB, volBtns[i].first, i == curVol, volBtns[i].second);
                        }
                        virtualY += bH + state->scaleDpi(20);

                        drawTextWithFont(memDC, L"Feline Activity Sound Controls:", contentX, virtualY, pal.textMain, state->fontSection);
                        drawTextWithFont(memDC, L"Turn specific cat sounds on or off, or press Test to preview each audio effect", contentX, virtualY + state->scaleDpi(20), pal.textSub, state->fontSmall);
                        virtualY += state->scaleDpi(42);

                        int actH = state->scaleDpi(46);
                        int actGap = state->scaleDpi(8);

                        struct SndItem {
                            std::wstring title;
                            std::wstring sub;
                            bool enabled;
                            int toggleId;
                            int testId;
                        } items[] = {
                            { L"\U0001F431 Petting & Click Meow", L"Plays a cute meow when clicking or petting Cato", state->config.sound_meow_enabled, ID_SND_TOGGLE_MEOW, ID_SND_TEST_MEOW },
                            { L"\U0001F408 Content Purring", L"Rhythmic soothing purr when hovering or relaxing", state->config.sound_purr_enabled, ID_SND_TOGGLE_PURR, ID_SND_TEST_PURR },
                            { L"\U0001F3BE Playful Chirps & Swats", L"Playful trills when chasing cursor or batting desktop toys", state->config.sound_playful_enabled, ID_SND_TOGGLE_CHIRP, ID_SND_TEST_CHIRP },
                            { L"\U0001F43E Agile Jumps & Leaps", L"Cute swoosh when Cato leaps toward cursor or jumps", state->config.sound_jump_enabled, ID_SND_TOGGLE_JUMP, ID_SND_TEST_JUMP },
                            { L"\U0001F4A4 Sleep Breathing & Snores", L"Peaceful soft breathing sounds while Cato naps", state->config.sound_sleep_enabled, ID_SND_TOGGLE_SNORE, ID_SND_TEST_SNORE },
                            { L"\U0001F63E Annoyed Grumble (Fast Drag)", L"Cute grumble when dragged abruptly across the screen", state->config.sound_annoyed_enabled, ID_SND_TOGGLE_HISS, ID_SND_TEST_HISS },
                            { L"\U0001F514 20-20-20 Reminder Chime", L"Harmonic alert chime when eye break reminders appear", state->config.sound_reminder_enabled, ID_SND_TOGGLE_REMINDER, ID_SND_TEST_REMINDER },
                        };

                        for (const auto& item : items) {
                            RECT rcItem = { contentX, virtualY, contentX + cardW, virtualY + actH };
                            drawSoundActivityCard(memDC, state, pal, rcItem, item.title, item.sub, item.enabled, item.toggleId, item.testId);
                            virtualY += actH + actGap;
                        }
                        virtualY += state->scaleDpi(10);

                        RECT rcOpenDir = { contentX, virtualY, contentX + state->scaleDpi(240), virtualY + state->scaleDpi(32) };
                        drawActionButton(memDC, state, pal, rcOpenDir, L"\U0001F4C1 Open Custom Sounds Folder", false, ID_SND_OPEN_DIR);
                        virtualY += state->scaleDpi(40);
                    }

                    RECT rcReset = { contentX, virtualY, contentX + state->scaleDpi(210), virtualY + state->scaleDpi(32) };
                    drawActionButton(memDC, state, pal, rcReset, L"\u21BA Reset Sounds to Defaults", false, ID_SND_RESET);
                    virtualY += state->scaleDpi(40);
                    break;
                }

                case SettingsTab::Reminders: {
                    drawTextWithFont(memDC, L"Reminder & Focus Timer", contentX, virtualY, pal.textMain, state->fontTitle);
                    drawTextWithFont(memDC, L"Set custom timer intervals and break durations tailored to your personal workflow", contentX, virtualY + state->scaleDpi(26), pal.textSub, state->fontSub);
                    virtualY += state->scaleDpi(56);

                    RECT rcRem = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcRem, L"Enable Timer Reminders", L"Show companion speech bubble to rest vision or take a break", state->config.eye_breaks_enabled, ID_REM_ENABLE);
                    virtualY += tH + state->scaleDpi(18);

                    drawTextWithFont(memDC, L"Quick Focus Profiles (1-Click Setup):", contentX, virtualY, pal.textMain, state->fontSection);
                    virtualY += state->scaleDpi(22);

                    int profBtnH = state->scaleDpi(34);
                    int profW = (cardW - 3 * btnGap) / 4;

                    bool is2020 = (state->config.eye_break_interval_secs == 1200 && state->config.eye_break_duration_secs == 20);
                    bool isPomo = (state->config.eye_break_interval_secs == 1500 && state->config.eye_break_duration_secs == 300);
                    bool isSprint = (state->config.eye_break_interval_secs == 900 && state->config.eye_break_duration_secs == 30);
                    bool isHourly = (state->config.eye_break_interval_secs == 3600 && state->config.eye_break_duration_secs == 60);

                    std::pair<std::wstring, int> profiles[] = {
                        { L"20-20-20 (20m/20s)", ID_REM_PROFILE_2020 },
                        { L"Pomodoro (25m/5m)",  ID_REM_PROFILE_POMODORO },
                        { L"Sprint (15m/30s)",   ID_REM_PROFILE_SPRINT },
                        { L"Hourly (60m/1m)",    ID_REM_PROFILE_HOURLY }
                    };
                    bool profAct[] = { is2020, isPomo, isSprint, isHourly };
                    for (int i = 0; i < 4; i++) {
                        int bx = contentX + i * (profW + btnGap);
                        RECT rcP = { bx, virtualY, bx + profW, virtualY + profBtnH };
                        drawSegmentedButton(memDC, state, pal, rcP, profiles[i].first, profAct[i], profiles[i].second);
                    }
                    virtualY += profBtnH + state->scaleDpi(18);

                    // Steppers
                    int curMins = (int)(state->config.eye_break_interval_secs / 60);
                    std::wstring intTitle = L"Reminder Interval: " + std::to_wstring(curMins) + L" Minutes (Between Breaks)";
                    drawTextWithFont(memDC, intTitle, contentX, virtualY, pal.textMain, state->fontSection);
                    virtualY += state->scaleDpi(22);

                    int stepBtnW = state->scaleDpi(52);
                    int stepBtnH = state->scaleDpi(34);
                    int displayW = cardW - (4 * stepBtnW + 4 * btnGap);

                    int curX = contentX;
                    RECT rcM5 = { curX, virtualY, curX + stepBtnW, virtualY + stepBtnH };
                    drawSegmentedButton(memDC, state, pal, rcM5, L"-5m", false, ID_REM_INT_M5);
                    curX += stepBtnW + btnGap;

                    RECT rcM1 = { curX, virtualY, curX + stepBtnW, virtualY + stepBtnH };
                    drawSegmentedButton(memDC, state, pal, rcM1, L"-1m", false, ID_REM_INT_M1);
                    curX += stepBtnW + btnGap;

                    RECT rcIntBox = { curX, virtualY, curX + displayW, virtualY + stepBtnH };
                    bool isHoverInt = (state->hoveredControlId == ID_REM_INT_EDIT);
                    drawRoundedBox(memDC, rcIntBox.left, rcIntBox.top, rcIntBox.right, rcIntBox.bottom, state->scaleDpi(8), isHoverInt ? pal.btnHover : pal.cardBg, pal.accent, 2);
                    std::wstring dispIntStr = L"\u23F1 " + std::to_wstring(curMins) + L" Minutes";
                    drawTextWithFont(memDC, dispIntStr, rcIntBox.left + state->scaleDpi(12), rcIntBox.top + (stepBtnH - state->scaleDpi(16)) / 2, pal.accent, state->fontBodyBold);
                    state->registerHitBox(rcIntBox, ID_REM_INT_EDIT);
                    curX += displayW + btnGap;

                    RECT rcP1 = { curX, virtualY, curX + stepBtnW, virtualY + stepBtnH };
                    drawSegmentedButton(memDC, state, pal, rcP1, L"+1m", false, ID_REM_INT_P1);
                    curX += stepBtnW + btnGap;

                    RECT rcP5 = { curX, virtualY, curX + stepBtnW, virtualY + stepBtnH };
                    drawSegmentedButton(memDC, state, pal, rcP5, L"+5m", false, ID_REM_INT_P5);
                    virtualY += stepBtnH + state->scaleDpi(18);

                    int curSecs = (int)state->config.eye_break_duration_secs;
                    std::wstring durTitle = L"Break Duration: " + std::to_wstring(curSecs) + L" Seconds (Looking Away / Rest)";
                    drawTextWithFont(memDC, durTitle, contentX, virtualY, pal.textMain, state->fontSection);
                    virtualY += state->scaleDpi(22);

                    curX = contentX;
                    RECT rcDurM5 = { curX, virtualY, curX + stepBtnW, virtualY + stepBtnH };
                    drawSegmentedButton(memDC, state, pal, rcDurM5, L"-5s", false, ID_REM_DUR_M5);
                    curX += stepBtnW + btnGap;

                    RECT rcDurM1 = { curX, virtualY, curX + stepBtnW, virtualY + stepBtnH };
                    drawSegmentedButton(memDC, state, pal, rcDurM1, L"-1s", false, ID_REM_DUR_M1);
                    curX += stepBtnW + btnGap;

                    RECT rcDurBox = { curX, virtualY, curX + displayW, virtualY + stepBtnH };
                    bool isHoverDur = (state->hoveredControlId == ID_REM_DUR_EDIT);
                    drawRoundedBox(memDC, rcDurBox.left, rcDurBox.top, rcDurBox.right, rcDurBox.bottom, state->scaleDpi(8), isHoverDur ? pal.btnHover : pal.cardBg, pal.accent, 2);
                    std::wstring dispDurStr = L"\u23F3 " + std::to_wstring(curSecs) + L" Seconds";
                    drawTextWithFont(memDC, dispDurStr, rcDurBox.left + state->scaleDpi(12), rcDurBox.top + (stepBtnH - state->scaleDpi(16)) / 2, pal.accent, state->fontBodyBold);
                    state->registerHitBox(rcDurBox, ID_REM_DUR_EDIT);
                    curX += displayW + btnGap;

                    RECT rcDurP1 = { curX, virtualY, curX + stepBtnW, virtualY + stepBtnH };
                    drawSegmentedButton(memDC, state, pal, rcDurP1, L"+1s", false, ID_REM_DUR_P1);
                    curX += stepBtnW + btnGap;

                    RECT rcDurP5 = { curX, virtualY, curX + stepBtnW, virtualY + stepBtnH };
                    drawSegmentedButton(memDC, state, pal, rcDurP5, L"+5s", false, ID_REM_DUR_P5);
                    virtualY += stepBtnH + state->scaleDpi(18);

                    RECT rcTest = { contentX, virtualY, contentX + state->scaleDpi(220), virtualY + state->scaleDpi(34) };
                    drawActionButton(memDC, state, pal, rcTest, L"\U0001F4AC Test Speech Bubble Now", true, ID_REM_TEST);
                    virtualY += state->scaleDpi(34) + state->scaleDpi(16);

                    RECT rcReset = { contentX, virtualY, contentX + state->scaleDpi(210), virtualY + state->scaleDpi(32) };
                    drawActionButton(memDC, state, pal, rcReset, L"\u21BA Reset Reminders to Defaults", false, ID_REM_RESET);
                    virtualY += state->scaleDpi(40);
                    break;
                }

                case SettingsTab::Updates: {
                    drawTextWithFont(memDC, L"Update Center & Release Management", contentX, virtualY, pal.textMain, state->fontTitle);
                    drawTextWithFont(memDC, L"Check official GitHub releases, inspect release notes, and install updates safely", contentX, virtualY + state->scaleDpi(26), pal.textSub, state->fontSub);
                    virtualY += state->scaleDpi(56);

                    RECT rcMaster = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcMaster, L"Automatic Update Checks", L"Silently query official GitHub Releases in the background", state->config.auto_update_check, ID_UPD_MASTER_AUTO);
                    virtualY += tH + sp;

                    RECT rcT1 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcT1, L"Notify About New Updates", L"Show a friendly notification when a new version is detected", state->config.notify_on_update, ID_UPD_NOTIFY);
                    virtualY += tH + sp;

                    RECT rcT2 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcT2, L"Download Updates Automatically", L"Stage release packages in %APPDATA%\\Cato\\updates\\", state->config.auto_download_updates, ID_UPD_AUTO_DOWNLOAD);
                    virtualY += tH + sp;

                    RECT rcT3 = { contentX, virtualY, contentX + cardW, virtualY + tH };
                    drawToggleCard(memDC, state, pal, rcT3, L"Install Updates Automatically", L"Prompt and install verified releases automatically when ready", state->config.auto_install_updates, ID_UPD_AUTO_INSTALL);
                    virtualY += tH + state->scaleDpi(16);

                    // LIVE STATUS & PROGRESS CARD
                    int statusCardH = state->scaleDpi(state->updateProgress > 0 ? 84 : 64);
                    RECT rcStatus = { contentX, virtualY, contentX + cardW, virtualY + statusCardH };
                    COLORREF statusBorder = state->updateAvailable ? pal.accent : pal.cardBorder;
                    drawGlassCard(memDC, rcStatus.left, rcStatus.top, rcStatus.right, rcStatus.bottom, state->scaleDpi(8), pal.cardBg, statusBorder, pal.cardHighlight);

                    std::wstring statusPrefix = state->updateAvailable ? L"\u2605 " : (state->isCheckingUpdate ? L"\u27F3 " : L"\u2713 ");
                    drawTextWithFont(memDC, statusPrefix + state->updateStatusMsg, contentX + state->scaleDpi(16), virtualY + state->scaleDpi(14), state->updateAvailable ? pal.accent : pal.textMain, state->fontBodyBold);

                    if (state->updateProgress > 0) {
                        int pbX = contentX + state->scaleDpi(16);
                        int pbY = virtualY + state->scaleDpi(44);
                        int pbW = cardW - state->scaleDpi(32);
                        int pbH = state->scaleDpi(10);
                        drawRoundedBox(memDC, pbX, pbY, pbX + pbW, pbY + pbH, pbH, pal.btnBg, pal.btnBorder);
                        int fillW = (int)((pbW * std::clamp(state->updateProgress, 0, 100)) / 100.0f);
                        if (fillW > 0) {
                            drawRoundedBox(memDC, pbX, pbY, pbX + fillW, pbY + pbH, pbH, pal.accent, pal.accent);
                        }
                    } else {
                        drawTextWithFont(memDC, L"Latest Online Tag: " + utf8ToWideUi(state->latestUpdateTag) + L" \u2022 Official Release Channel", contentX + state->scaleDpi(16), virtualY + state->scaleDpi(36), pal.textSub, state->fontSmall);
                    }
                    virtualY += statusCardH + state->scaleDpi(16);

                    // Version card
                    RECT rcCard = { contentX, virtualY, contentX + cardW, virtualY + state->scaleDpi(90) };
                    drawGlassCard(memDC, rcCard.left, rcCard.top, rcCard.right, rcCard.bottom, state->scaleDpi(8), pal.cardBg, pal.cardBorder, pal.cardHighlight);
                    drawTextWithFont(memDC, L"Installed Version: v1.3.2 (Official Stable Release)", contentX + state->scaleDpi(16), virtualY + state->scaleDpi(14), pal.textMain, state->fontBodyBold);
                    drawTextWithFont(memDC, L"Release Channel: Stable Production \u2022 Verified SHA-256 Checksums", contentX + state->scaleDpi(16), virtualY + state->scaleDpi(36), pal.textSub, state->fontSmall);
                    drawTextWithFont(memDC, L"Repository: https://github.com/cathaxor/cato", contentX + state->scaleDpi(16), virtualY + state->scaleDpi(56), pal.accent, state->fontSmall);
                    virtualY += state->scaleDpi(90) + state->scaleDpi(16);

                    int bW2 = (cardW - btnGap) / 2;
                    RECT rcCheck = { contentX, virtualY, contentX + bW2, virtualY + state->scaleDpi(36) };
                    drawActionButton(memDC, state, pal, rcCheck, L"\u2B06 Check for Updates Now", true, ID_UPD_BTN_CHECK_NOW);

                    RECT rcInstall = { contentX + bW2 + btnGap, virtualY, contentX + cardW, virtualY + state->scaleDpi(36) };
                    std::wstring installBtnLabel = state->updateReadyToInstall
                        ? L"\u2713 Install Verified Update"
                        : (state->updateAvailable ? L"\u2913 Download & Verify Update" : L"\u2713 Up to Date");
                    drawActionButton(memDC, state, pal, rcInstall, installBtnLabel, state->updateAvailable || state->updateReadyToInstall, ID_UPD_BTN_INSTALL_NOW);
                    virtualY += state->scaleDpi(36) + state->scaleDpi(18);

                    // Release notes card (renders live GitHub release notes when an update is available)
                    int notesCardH = state->scaleDpi(176);
                    RECT rcNotes = { contentX, virtualY, contentX + cardW, virtualY + notesCardH };
                    drawGlassCard(memDC, rcNotes.left, rcNotes.top, rcNotes.right, rcNotes.bottom, state->scaleDpi(8), pal.cardBg, pal.cardBorder, pal.cardHighlight);
                    if (state->updateAvailable && !state->liveReleaseNotes.empty()) {
                        drawTextWithFont(memDC, L"Release Notes for " + utf8ToWideUi(state->latestUpdateTag) + L":", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(12), pal.accent, state->fontBodyBold);
                        std::stringstream noteSs(state->liveReleaseNotes);
                        std::string nLine;
                        int rowIdx = 0;
                        while (std::getline(noteSs, nLine) && rowIdx < 7) {
                            if (nLine.empty()) continue;
                            std::wstring wLine = utf8ToWideUi(nLine);
                            if (wLine.size() > 86) wLine = wLine.substr(0, 83) + L"...";
                            drawTextWithFont(memDC, wLine, contentX + state->scaleDpi(14), virtualY + state->scaleDpi(32 + rowIdx * 18), pal.textMain, state->fontSmall);
                            rowIdx++;
                        }
                    } else {
                        drawTextWithFont(memDC, L"What's New in Cato v1.3.2 \u2014 Smooth Glass UI & Final Hardening Release:", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(12), pal.accent, state->fontBodyBold);
                        drawTextWithFont(memDC, L"\u2022 1 ms Precision Frame Pacing: Silky-smooth 60 FPS desktop movement, rounded multi-monitor rendering & reduced DWM churn", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(32), pal.textMain, state->fontSmall);
                        drawTextWithFont(memDC, L"\u2022 Modern Glass UI Overhaul: True RGB themes, live animated Cato + Custom Skin preview, & smooth inertia scrolling", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(50), pal.textMain, state->fontSmall);
                        drawTextWithFont(memDC, L"\u2022 Complete Settings & About Polish: Every control rendered, theme-synced About dialog, keyboard nav & hover cursors", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(68), pal.textMain, state->fontSmall);
                        drawTextWithFont(memDC, L"\u2022 Software Renderer Fallback: Automatic CPU fallback keeps Cato visible even on RDP/VM machines without WGL", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(86), pal.textMain, state->fontSmall);
                        drawTextWithFont(memDC, L"\u2022 Atomic Config & Hardened Updater: Crash-safe atomic saves, HTTP status validation, & safe batch updater paths", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(104), pal.textMain, state->fontSmall);
                        drawTextWithFont(memDC, L"\u2022 Physics & Gravity Polish: Smooth dismount gravity, zero-warning MSVC /W4 + /analyze clean compilation", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(122), pal.textMain, state->fontSmall);
                        drawTextWithFont(memDC, L"\u2022 6 Breeds, 6 Accessories, Parachute Escape, 8 Procedural Cat Sounds & Real-Clock 20-20-20 Vision Breaks", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(140), pal.textMain, state->fontSmall);
                    }
                    virtualY += notesCardH + state->scaleDpi(16);

                    RECT rcReset = { contentX, virtualY, contentX + state->scaleDpi(200), virtualY + state->scaleDpi(32) };
                    drawActionButton(memDC, state, pal, rcReset, L"\u21BA Reset Update Settings", false, ID_UPD_RESET);
                    virtualY += state->scaleDpi(40);
                    break;
                }

                case SettingsTab::Advanced: {
                    drawTextWithFont(memDC, L"Advanced & Diagnostic Controls", contentX, virtualY, pal.textMain, state->fontTitle);
                    drawTextWithFont(memDC, L"Storage paths, log inspecting, and global factory reset", contentX, virtualY + state->scaleDpi(26), pal.textSub, state->fontSub);
                    virtualY += state->scaleDpi(56);

                    RECT rcDirCard = { contentX, virtualY, contentX + cardW, virtualY + state->scaleDpi(72) };
                    drawRoundedBox(memDC, rcDirCard.left, rcDirCard.top, rcDirCard.right, rcDirCard.bottom, state->scaleDpi(8), pal.cardBg, pal.cardBorder);
                    drawTextWithFont(memDC, L"Configuration & User Data Directory:", contentX + state->scaleDpi(14), virtualY + state->scaleDpi(12), pal.textMain, state->fontBodyBold);
                    std::wstring cfgPath = AppConfig::getConfigFilePath();
                    drawTextWithFont(memDC, cfgPath, contentX + state->scaleDpi(14), virtualY + state->scaleDpi(34), pal.textSub, state->fontSmall);
                    virtualY += state->scaleDpi(72) + state->scaleDpi(16);

                    int bW2 = (cardW - btnGap) / 2;
                    RECT rcOpenApp = { contentX, virtualY, contentX + bW2, virtualY + state->scaleDpi(34) };
                    drawActionButton(memDC, state, pal, rcOpenApp, L"\U0001F4C2 Open User Data Folder", true, ID_ADV_OPEN_APPDATA);

                    RECT rcLog = { contentX + bW2 + btnGap, virtualY, contentX + cardW, virtualY + state->scaleDpi(34) };
                    drawActionButton(memDC, state, pal, rcLog, L"\U0001F4C4 View Diagnostic Log", false, ID_ADV_VIEW_LOGS);
                    virtualY += state->scaleDpi(34) + state->scaleDpi(24);

                    RECT rcFullReset = { contentX, virtualY, contentX + cardW, virtualY + state->scaleDpi(40) };
                    drawActionButton(memDC, state, pal, rcFullReset, L"\u26A0 Reset ALL Settings to Factory Defaults", false, ID_ADV_RESET_DEFAULTS);
                    virtualY += state->scaleDpi(40) + state->scaleDpi(20);
                    break;
                }
            }

            // Calculate maxScrollY & disable viewport clipping
            state->clipHitBoxesToViewport = false;
            int totalContentH = virtualY + state->scrollY - viewportY;
            state->maxScrollY = std::max(0, totalContentH - viewportH);
            bool needClampRepaint = false;
            if (state->scrollY > state->maxScrollY) {
                state->scrollY = state->maxScrollY;
                state->targetScrollY = std::min(state->targetScrollY, state->maxScrollY);
                state->smoothScrollY = (float)state->scrollY;
                needClampRepaint = true;
            }

            SelectClipRgn(memDC, NULL);
            DeleteObject(hClip);

            // Modern Rounded Scrollbar (visible & draggable when content overflows)
            if (state->maxScrollY > 0 && viewportH > 40) {
                int sbTrackW = state->scaleDpi(8);
                int sbX = width - sbTrackW - state->scaleDpi(6);
                int sbTop = viewportY + state->scaleDpi(2);
                int sbBot = viewportBottom - state->scaleDpi(2);
                int trackH = sbBot - sbTop;

                drawRoundedBox(memDC, sbX, sbTop, sbX + sbTrackW, sbBot, sbTrackW, pal.sidebar, pal.sidebarBorder);

                float ratio = (float)viewportH / (float)std::max(1, totalContentH);
                int thumbH = std::max(state->scaleDpi(32), (int)(trackH * ratio));
                int maxThumbTravel = std::max(1, trackH - thumbH);
                state->maxThumbTravel = maxThumbTravel;
                int thumbTop = sbTop + (int)((float)state->scrollY / (float)state->maxScrollY * maxThumbTravel);

                state->scrollTrackRc = { sbX - state->scaleDpi(4), sbTop, sbX + sbTrackW + state->scaleDpi(4), sbBot };
                state->scrollThumbRc = { sbX - state->scaleDpi(4), thumbTop, sbX + sbTrackW + state->scaleDpi(4), thumbTop + thumbH };
                COLORREF thumbCol = state->isDraggingScrollbar ? pal.accentHover : pal.accent;
                drawRoundedBox(memDC, sbX, thumbTop, sbX + sbTrackW, thumbTop + thumbH, sbTrackW, thumbCol, thumbCol);
            } else {
                state->scrollTrackRc = {0, 0, 0, 0};
                state->scrollThumbRc = {0, 0, 0, 0};
            }

            // Bottom Status Bar with live emerald status dot & active theme pill
            int sbBarTop = height - state->scaleDpi(38);
            RECT statRc = { sbW, sbBarTop, width, height };
            drawSolidRect(memDC, statRc, pal.sidebar);
            RECT statBorderRc = { sbW, sbBarTop, width, sbBarTop + 1 };
            drawSolidRect(memDC, statBorderRc, pal.sidebarBorder);

            int dotSz = state->scaleDpi(8);
            int dotX = sbW + state->scaleDpi(18);
            int dotY = sbBarTop + (state->scaleDpi(38) - dotSz) / 2;
            drawRoundedBox(memDC, dotX, dotY, dotX + dotSz, dotY + dotSz, dotSz, RGB(16, 185, 129), RGB(16, 185, 129));
            drawTextWithFont(memDC, state->statusMessage, dotX + dotSz + state->scaleDpi(10), sbBarTop + state->scaleDpi(12), pal.textMain, state->fontSmall);

            std::wstring rightPill = utf8ToWideUi(state->config.theme) + L" \u2022 " + ((state->config.anim_quality.find("30") != std::string::npos) ? L"30 FPS" : L"60 FPS");
            RECT pillRc = { width - state->scaleDpi(176), sbBarTop + state->scaleDpi(8), width - state->scaleDpi(14), height - state->scaleDpi(8) };
            drawRoundedBox(memDC, pillRc.left, pillRc.top, pillRc.right, pillRc.bottom, state->scaleDpi(10), pal.cardBg, pal.cardBorder);
            HFONT oldPf = (HFONT)SelectObject(memDC, state->fontSmall);
            SetTextColor(memDC, pal.textSub);
            SetBkMode(memDC, TRANSPARENT);
            DrawTextW(memDC, rightPill.c_str(), -1, &pillRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            SelectObject(memDC, oldPf);

            // Blit double buffer to screen
            BitBlt(hdc, 0, 0, width, height, memDC, 0, 0, SRCCOPY);

            SelectObject(memDC, oldBM);
            DeleteObject(memBM);
            DeleteDC(memDC);

            EndPaint(hwnd, &ps);
            if (needClampRepaint) {
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_DESTROY: {
            KillTimer(hwnd, 202);
            KillTimer(hwnd, 203);
            if (state) {
                state->cleanup();
                delete state;
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            }
            g_hwndSettings = NULL;
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void SettingsWindow::syncConfig(const AppConfig& cfg) {
    if (g_hwndSettings && IsWindow(g_hwndSettings)) {
        SettingsState* state = (SettingsState*)GetWindowLongPtrW(g_hwndSettings, GWLP_USERDATA);
        if (state) {
            bool themeChanged = (state->config.theme != cfg.theme);
            state->config = cfg;
            if (themeChanged) {
                state->updateBrushes(getThemePalette(state->config.theme));
                applyWindowDarkTitleBar(g_hwndSettings, state->config.theme);
            }
            InvalidateRect(g_hwndSettings, NULL, FALSE);
        }
    }
}

void SettingsWindow::setUpdateInfo(
    const std::wstring& statusMsg,
    int progressPct,
    bool isChecking,
    bool updateAvailable,
    bool readyToInstall,
    const std::string& latestTag,
    const std::string& releaseNotes
) {
    if (g_hwndSettings && IsWindow(g_hwndSettings)) {
        SettingsState* state = (SettingsState*)GetWindowLongPtrW(g_hwndSettings, GWLP_USERDATA);
        if (state) {
            state->updateStatusMsg = statusMsg;
            state->updateProgress = progressPct;
            state->isCheckingUpdate = isChecking;
            state->updateAvailable = updateAvailable;
            state->updateReadyToInstall = readyToInstall;
            if (!latestTag.empty()) state->latestUpdateTag = latestTag;
            if (!releaseNotes.empty()) state->liveReleaseNotes = releaseNotes;
            if (state->activeTab == SettingsTab::Updates) {
                InvalidateRect(g_hwndSettings, NULL, FALSE);
            }
        }
    }
}

HWND SettingsWindow::getOpenHwnd() {
    return (g_hwndSettings && IsWindow(g_hwndSettings)) ? g_hwndSettings : NULL;
}

} // namespace cato
