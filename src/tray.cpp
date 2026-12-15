#include "tray.h"
#include <cstring>

namespace cato {

TrayIcon::TrayIcon(HWND hwnd, HICON icon, const std::wstring& tooltip)
    : m_added(false) {
    std::memset(&m_nid, 0, sizeof(NOTIFYICONDATAW));
    m_nid.cbSize = sizeof(NOTIFYICONDATAW);
    m_nid.hWnd = hwnd;
    m_nid.uID = 1;
    m_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    m_nid.uCallbackMessage = WM_TRAYICON;
    m_nid.hIcon = icon;

    wcsncpy_s(m_nid.szTip, tooltip.c_str(), 127);
    m_added = Shell_NotifyIconW(NIM_ADD, &m_nid);
}

TrayIcon::~TrayIcon() {
    remove();
}

void TrayIcon::updateTooltip(const std::wstring& tooltip) {
    wcsncpy_s(m_nid.szTip, tooltip.c_str(), 127);
    m_nid.uFlags = NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &m_nid);
}

void TrayIcon::showNotification(const std::wstring& title, const std::wstring& message) {
    if (!m_added) return;
    m_nid.uFlags = NIF_INFO;
    m_nid.dwInfoFlags = NIIF_INFO;
    wcsncpy_s(m_nid.szInfoTitle, title.c_str(), _TRUNCATE);
    wcsncpy_s(m_nid.szInfo, message.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &m_nid);
}

void TrayIcon::remove() {
    if (m_added) {
        Shell_NotifyIconW(NIM_DELETE, &m_nid);
        m_added = false;
    }
}

void TrayIcon::showContextMenu(
    HWND hwnd,
    bool isVisible,
    PetMode mode,
    MovementMode movMode,
    bool stayOnTop,
    bool breaksEnabled,
    bool autonomousEnabled,
    bool windowSittingEnabled,
    bool cursorEnabled,
    int cursorMode,
    bool toyActive,
    int activeToyType,
    CatAccessory activeAccessory,
    bool soundEnabled
) {
    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;

    POINT pt;
    GetCursorPos(&pt);

    auto check = [](bool b) { return b ? MF_CHECKED : MF_UNCHECKED; };

    // 1. Show/Hide Cato
    AppendMenuW(hMenu, MF_STRING | check(isVisible), IDM_TOGGLE_SHOW, isVisible ? L"Hide Cato" : L"Show Cato");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);

    // 2. Core Autonomous Controls
    AppendMenuW(hMenu, MF_STRING | check(autonomousEnabled), IDM_TOGGLE_AUTONOMOUS, L"Autonomous Roaming");
    AppendMenuW(hMenu, MF_STRING | check(windowSittingEnabled), IDM_TOGGLE_WINDOW_SITTING, L"Window Sitting & Perching");
    AppendMenuW(hMenu, MF_STRING | check(stayOnTop), IDM_TOGGLE_ON_TOP, L"Stay on Top");
    AppendMenuW(hMenu, MF_STRING | check(soundEnabled), IDM_TOGGLE_SOUND, L"Sound Effects");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);

    // 3. Personality Modes
    HMENU hPersMenu = CreatePopupMenu();
    AppendMenuW(hPersMenu, MF_STRING | check(mode == PetMode::Balanced), IDM_MODE_BALANCED, L"Balanced Mode");
    AppendMenuW(hPersMenu, MF_STRING | check(mode == PetMode::Playful), IDM_MODE_PLAYFUL, L"Playful Mode");
    AppendMenuW(hPersMenu, MF_STRING | check(mode == PetMode::Sleeping), IDM_MODE_SLEEPING, L"Sleeping Mode");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hPersMenu, L"Personality Mode");

    // 4. Movement Surface Mode
    HMENU hMovMenu = CreatePopupMenu();
    AppendMenuW(hMovMenu, MF_STRING | check(movMode == MovementMode::DesktopOnly), IDM_MOV_DESKTOP, L"Desktop Only");
    AppendMenuW(hMovMenu, MF_STRING | check(movMode == MovementMode::WindowSitting), IDM_MOV_WINDOW, L"Window Sitting");
    AppendMenuW(hMovMenu, MF_STRING | check(movMode == MovementMode::RoamEverywhere), IDM_MOV_ROAM, L"Roam Everywhere");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hMovMenu, L"Movement Mode");

    // 5. Cursor Mode Submenu with Live Checkmarks
    HMENU hCurMenu = CreatePopupMenu();
    AppendMenuW(hCurMenu, MF_STRING | check(cursorEnabled && cursorMode == 1), IDM_CUR_LOOK, L"Look at Cursor (Default)");
    AppendMenuW(hCurMenu, MF_STRING | check(cursorEnabled && cursorMode == 2), IDM_CUR_FOLLOW, L"Follow Cursor");
    AppendMenuW(hCurMenu, MF_STRING | check(cursorEnabled && cursorMode == 3), IDM_CUR_CHASE, L"Playful Chase");
    AppendMenuW(hCurMenu, MF_STRING | check(cursorEnabled && cursorMode == 4), IDM_CUR_INSTANT, L"Full Instant Tracking");
    AppendMenuW(hCurMenu, MF_STRING | check(!cursorEnabled || cursorMode == 0), IDM_CUR_DISABLE, L"Disable Tracking");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hCurMenu, L"Cursor Mode");

    // 6. Toys Submenu with Live Checkmarks
    HMENU hToyMenu = CreatePopupMenu();
    AppendMenuW(hToyMenu, MF_STRING | check(!toyActive || activeToyType == 0), IDM_CLEAR_TOYS, L"No Toy (Disabled)");
    AppendMenuW(hToyMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hToyMenu, MF_STRING | check(toyActive && activeToyType == 1), IDM_SPAWN_YARN, L"Yarn Ball");
    AppendMenuW(hToyMenu, MF_STRING | check(toyActive && activeToyType == 2), IDM_SPAWN_BALL, L"Red Bouncy Ball");
    AppendMenuW(hToyMenu, MF_STRING | check(toyActive && activeToyType == 3), IDM_SPAWN_FEATHER, L"Feather Wand");
    AppendMenuW(hToyMenu, MF_STRING | check(toyActive && activeToyType == 4), IDM_SPAWN_LASER, L"Laser Dot");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hToyMenu, L"Toy Play");

    // 7. Custom Wearable Accessories Submenu (Hats & Glasses)
    HMENU hAccMenu = CreatePopupMenu();
    AppendMenuW(hAccMenu, MF_STRING | check(activeAccessory == CatAccessory::None), IDM_ACC_NONE, L"None (Natural)");
    AppendMenuW(hAccMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hAccMenu, MF_STRING | check(activeAccessory == CatAccessory::TopHat), IDM_ACC_TOPHAT, L"\U0001F3A9 Top Hat");
    AppendMenuW(hAccMenu, MF_STRING | check(activeAccessory == CatAccessory::Sunglasses), IDM_ACC_SUNGLASSES, L"\U0001F576\uFE0F Sunglasses");
    AppendMenuW(hAccMenu, MF_STRING | check(activeAccessory == CatAccessory::PartyHat), IDM_ACC_PARTYHAT, L"\U0001F973 Party Hat");
    AppendMenuW(hAccMenu, MF_STRING | check(activeAccessory == CatAccessory::WinterBeanie), IDM_ACC_BEANIE, L"\u2744\uFE0F Winter Beanie");
    AppendMenuW(hAccMenu, MF_STRING | check(activeAccessory == CatAccessory::Bowtie), IDM_ACC_BOWTIE, L"\U0001F380 Bowtie");
    AppendMenuW(hAccMenu, MF_STRING | check(activeAccessory == CatAccessory::Crown), IDM_ACC_CROWN, L"\U0001F451 Royal Crown");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hAccMenu, L"Accessories");

    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);

    // 8. Quick Cat Actions Submenu
    HMENU hActMenu = CreatePopupMenu();
    AppendMenuW(hActMenu, MF_STRING, IDM_CLIMB_WINDOW, L"Climb Active Window!");
    AppendMenuW(hActMenu, MF_STRING, IDM_PARACHUTE_JUMP, L"Parachute Jump");
    AppendMenuW(hActMenu, MF_STRING, IDM_JUMP, L"Jump!");
    AppendMenuW(hActMenu, MF_STRING, IDM_RUN, L"Run!");
    AppendMenuW(hActMenu, MF_STRING, IDM_WALK_LEFT, L"Walk Left");
    AppendMenuW(hActMenu, MF_STRING, IDM_WALK_RIGHT, L"Walk Right");
    AppendMenuW(hActMenu, MF_STRING, IDM_SCRATCH, L"Scratch!");
    AppendMenuW(hActMenu, MF_STRING, IDM_GROOM, L"Groom Paws");
    AppendMenuW(hActMenu, MF_STRING, IDM_PLAY, L"Play with Yarn");
    AppendMenuW(hActMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hActMenu, MF_STRING, IDM_PLAY_MEOW, L"Meow! (Sound)");
    AppendMenuW(hActMenu, MF_STRING, IDM_PLAY_PURR, L"Purr (Sound)");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hActMenu, L"Cat Actions");

    // 8. Eye Breaks
    AppendMenuW(hMenu, MF_STRING | check(breaksEnabled), IDM_TOGGLE_BREAKS, L"20-20-20 Eye Break Reminder");
    AppendMenuW(hMenu, MF_STRING, IDM_TEST_BREAK, L"Test Eye Break Now");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);

    // 9. Settings, Updates, About, Exit
    AppendMenuW(hMenu, MF_STRING, IDM_UPDATE_CENTER, L"Check for Updates...");
    AppendMenuW(hMenu, MF_STRING, IDM_SETTINGS, L"Settings...");
    AppendMenuW(hMenu, MF_STRING, IDM_ABOUT, L"About Cato...");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING, IDM_EXIT, L"Exit Cato");

    SetForegroundWindow(hwnd);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, NULL);
    PostMessageW(hwnd, WM_NULL, 0, 0); // Microsoft KB131845 fix for notification icon popup menus
    DestroyMenu(hMenu);
}

} // namespace cato
