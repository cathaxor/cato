#pragma once
#include "config.h"
#include <windows.h>
#include <functional>
#include <string>

namespace cato {

class SettingsWindow {
public:
    static const int BASE_WIDTH = 780;
    static const int BASE_HEIGHT = 560;

    static const int TAB_GENERAL = 0;
    static const int TAB_BEHAVIOR = 1;
    static const int TAB_CURSOR = 2;
    static const int TAB_TOYS = 3;
    static const int TAB_EMOTIONS = 4;
    static const int TAB_APPEARANCE = 5;
    static const int TAB_DAYNIGHT = 6;
    static const int TAB_SOUNDS = 7;
    static const int TAB_REMINDERS = 8;
    static const int TAB_UPDATES = 9;
    static const int TAB_ADVANCED = 10;

    using ConfigChangeCallback = std::function<void(const AppConfig&)>;
    using ActionCallback = std::function<void(const std::string& action)>;

    static void show(HWND parent, ConfigChangeCallback onConfigChange, ActionCallback onAction = nullptr, int initialTab = 0);
    static void syncConfig(const AppConfig& cfg);
    static void setUpdateInfo(const std::wstring& statusMsg, int progressPct, bool isChecking, bool updateAvailable, bool readyToInstall, const std::string& latestTag, const std::string& releaseNotes);
    static HWND getOpenHwnd();

private:
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
};

} // namespace cato
