#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace cato {

#define WM_CATO_FOREGROUND_CHANGED (WM_USER + 2)

struct WindowLedge {
    HWND hwnd = NULL;
    RECT rect = {0};
    std::wstring title;
    std::wstring processName;
    bool isMaximized = false;
    bool isFullscreen = false;

    float topCenterX() const {
        return (rect.left + rect.right) / 2.0f;
    }

    float topY() const {
        return (float)rect.top;
    }
};

class WindowTracker {
public:
    static bool evaluateCandidate(HWND hwnd, const std::vector<HWND>& excludeHwnds, WindowLedge& outLedge, std::string& outReason);
    static bool getActiveWindowLedge(const std::vector<HWND>& excludeHwnds, WindowLedge& outLedge);
    static std::vector<WindowLedge> findEligibleWindows(const std::vector<HWND>& excludeHwnds);
    static bool isWindowValidAndVisible(HWND hwnd, RECT& outRect);
    static bool getWindowBounds(HWND hwnd, RECT& outRect);
    static std::wstring getProcessName(DWORD pid);
    static bool checkFullscreen(HWND hwnd, const RECT& rect);

    // Event-driven WinEventHook support
    static void initHooks(HWND notifyHwnd, UINT notifyMsg);
    static void cleanupHooks();
};

} // namespace cato
