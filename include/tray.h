#pragma once
#include "config.h"
#include <windows.h>
#include <shellapi.h>
#include <string>

namespace cato {

#define WM_TRAYICON (WM_USER + 1)

enum TrayCommand {
    IDM_TOGGLE_SHOW = 1000,
    IDM_MODE_PLAYFUL = 1001,
    IDM_MODE_SLEEPING = 1002,
    IDM_MODE_BALANCED = 1003,
    IDM_MOV_DESKTOP = 1004,
    IDM_MOV_WINDOW = 1005,
    IDM_MOV_ROAM = 1006,
    IDM_TOGGLE_ON_TOP = 1007,

    IDM_CLIMB_WINDOW = 1008,
    IDM_JUMP = 1009,
    IDM_RUN = 1010,
    IDM_WALK_LEFT = 1011,
    IDM_WALK_RIGHT = 1012,
    IDM_SCRATCH = 1013,
    IDM_GROOM = 1014,
    IDM_PLAY = 1020,
    IDM_PARACHUTE_JUMP = 1025,

    IDM_TOGGLE_BREAKS = 1015,
    IDM_TEST_BREAK = 1016,

    IDM_SETTINGS = 1017,
    IDM_ABOUT = 1018,
    IDM_EXIT = 1019,

    // V1.2.0 Quick Actions
    IDM_UPDATE_CENTER = 1030,
    IDM_SPAWN_YARN = 1031,
    IDM_SPAWN_BALL = 1032,
    IDM_SPAWN_FEATHER = 1033,
    IDM_SPAWN_LASER = 1034,
    IDM_CLEAR_TOYS = 1035,
    IDM_CUR_LOOK = 1036,
    IDM_CUR_FOLLOW = 1037,
    IDM_CUR_CHASE = 1038,
    IDM_CUR_INSTANT = 1039,
    IDM_CUR_DISABLE = 1045,

    IDM_TOGGLE_AUTONOMOUS = 1040,
    IDM_TOGGLE_WINDOW_SITTING = 1041,
    IDM_PLAY_MEOW = 1046,
    IDM_PLAY_PURR = 1047,
    IDM_TOGGLE_SOUND = 1048,

    // Custom Accessories (Hats & Glasses)
    IDM_ACC_NONE = 1050,
    IDM_ACC_TOPHAT = 1051,
    IDM_ACC_SUNGLASSES = 1052,
    IDM_ACC_PARTYHAT = 1053,
    IDM_ACC_BEANIE = 1054,
    IDM_ACC_BOWTIE = 1055,
    IDM_ACC_CROWN = 1056
};

class TrayIcon {
public:
    TrayIcon(HWND hwnd, HICON icon, const std::wstring& tooltip);
    ~TrayIcon();

    void updateTooltip(const std::wstring& tooltip);
    void showNotification(const std::wstring& title, const std::wstring& message);
    void remove();

    static void showContextMenu(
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
        CatAccessory activeAccessory = CatAccessory::None,
        bool soundEnabled = true
    );

private:
    NOTIFYICONDATAW m_nid;
    bool m_added;
};

} // namespace cato
