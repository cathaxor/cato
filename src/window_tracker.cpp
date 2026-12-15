#include "window_tracker.h"
#include "log.h"
#include <dwmapi.h>
#include <algorithm>
#include <sstream>

#ifndef DWMWA_EXTENDED_FRAME_BOUNDS
#define DWMWA_EXTENDED_FRAME_BOUNDS 9
#endif

#ifndef DWMWA_CLOAKED
#define DWMWA_CLOAKED 14
#endif

namespace cato {

static HWND g_lastLoggedTarget = NULL;
static HWND g_lastLoggedRejected = NULL;
static HWINEVENTHOOK g_hHookForeground = NULL;
static HWINEVENTHOOK g_hHookMinimize = NULL;
static HWINEVENTHOOK g_hHookMoveSize = NULL;
static HWND g_notifyHwnd = NULL;
static UINT g_notifyMsg = 0;

static void CALLBACK WinEventCallback(
    HWINEVENTHOOK,
    DWORD event,
    HWND hwnd,
    LONG idObject,
    LONG idChild,
    DWORD,
    DWORD
) {
    if (idObject != OBJID_WINDOW || idChild != CHILDID_SELF) return;
    if (g_notifyHwnd && IsWindow(g_notifyHwnd)) {
        PostMessageW(g_notifyHwnd, g_notifyMsg, (WPARAM)hwnd, (LPARAM)event);
    }
}

void WindowTracker::initHooks(HWND notifyHwnd, UINT notifyMsg) {
    g_notifyHwnd = notifyHwnd;
    g_notifyMsg = notifyMsg;

    // Track foreground window changes instantly
    g_hHookForeground = SetWinEventHook(
        EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
        NULL, WinEventCallback, 0, 0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS
    );

    // Track target window minimize/restore
    g_hHookMinimize = SetWinEventHook(
        EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND,
        NULL, WinEventCallback, 0, 0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS
    );

    // Track window move / resize completion
    g_hHookMoveSize = SetWinEventHook(
        EVENT_SYSTEM_MOVESIZEEND, EVENT_SYSTEM_MOVESIZEEND,
        NULL, WinEventCallback, 0, 0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS
    );

    Logger::logInfo("[WindowTracker] WinEventHooks registered successfully.");
}

void WindowTracker::cleanupHooks() {
    if (g_hHookForeground) {
        UnhookWinEvent(g_hHookForeground);
        g_hHookForeground = NULL;
    }
    if (g_hHookMinimize) {
        UnhookWinEvent(g_hHookMinimize);
        g_hHookMinimize = NULL;
    }
    if (g_hHookMoveSize) {
        UnhookWinEvent(g_hHookMoveSize);
        g_hHookMoveSize = NULL;
    }
    g_notifyHwnd = NULL;
    Logger::logInfo("[WindowTracker] WinEventHooks released.");
}

std::wstring WindowTracker::getProcessName(DWORD pid) {
    if (pid == 0) return L"system";
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (hProcess) {
        WCHAR path[MAX_PATH] = {0};
        DWORD size = MAX_PATH;
        if (QueryFullProcessImageNameW(hProcess, 0, path, &size)) {
            std::wstring fullPath(path);
            size_t slash = fullPath.find_last_of(L"\\/");
            CloseHandle(hProcess);
            return (slash != std::wstring::npos) ? fullPath.substr(slash + 1) : fullPath;
        }
        CloseHandle(hProcess);
    }
    return L"unknown";
}

bool WindowTracker::checkFullscreen(HWND hwnd, const RECT& rect) {
    HMONITOR hMon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    if (!hMon) return false;

    MONITORINFO mi = { sizeof(MONITORINFO) };
    if (!GetMonitorInfoW(hMon, &mi)) return false;

    // True fullscreen covers monitor rect
    bool coversMonitor = (rect.left <= mi.rcMonitor.left &&
                          rect.top <= mi.rcMonitor.top &&
                          rect.right >= mi.rcMonitor.right &&
                          rect.bottom >= mi.rcMonitor.bottom);
    if (coversMonitor) return true;

    // Borderless popup covering screen
    LONG style = GetWindowLongW(hwnd, GWL_STYLE);
    if ((style & WS_POPUP) && !(style & WS_CAPTION) &&
        (rect.bottom - rect.top >= mi.rcMonitor.bottom - mi.rcMonitor.top - 4)) {
        return true;
    }

    return false;
}

static bool isWindowCloaked(HWND hwnd) {
    DWORD cloaked = 0;
    HRESULT hr = DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
    return (SUCCEEDED(hr) && cloaked != 0);
}

bool WindowTracker::getWindowBounds(HWND hwnd, RECT& outRect) {
    if (!hwnd || !IsWindow(hwnd)) return false;

    RECT r = {0};
    HRESULT hr = DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof(r));
    if (SUCCEEDED(hr) && (r.right - r.left > 0) && (r.bottom - r.top > 0)) {
        outRect = r;
        return true;
    }

    if (GetWindowRect(hwnd, &r) && (r.right - r.left > 0)) {
        outRect = r;
        return true;
    }

    return false;
}

bool WindowTracker::evaluateCandidate(
    HWND hwnd,
    const std::vector<HWND>& excludeHwnds,
    WindowLedge& outLedge,
    std::string& outReason
) {
    if (!hwnd) {
        outReason = "Null HWND";
        return false;
    }

    if (!IsWindow(hwnd)) {
        outReason = "Invalid window handle";
        return false;
    }

    // Resolve top-level root application window
    HWND root = GetAncestor(hwnd, GA_ROOTOWNER);
    if (!root || !IsWindow(root)) {
        root = GetAncestor(hwnd, GA_ROOT);
    }
    HWND targetHwnd = (root && IsWindow(root)) ? root : hwnd;

    // Exclude Cato internal windows
    for (HWND ex : excludeHwnds) {
        if (ex == targetHwnd) {
            outReason = "Excluded internal Cato window";
            return false;
        }
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(targetHwnd, &pid);
    if (pid == GetCurrentProcessId()) {
        outReason = "Belongs to Cato process";
        return false;
    }

    std::wstring procName = getProcessName(pid);

    if (!IsWindowVisible(targetHwnd)) {
        outReason = "Window is hidden";
        return false;
    }

    if (IsIconic(targetHwnd)) {
        outReason = "Window is minimized";
        return false;
    }

    if (isWindowCloaked(targetHwnd)) {
        outReason = "Cloaked by DWM";
        return false;
    }

    LONG style = GetWindowLongW(targetHwnd, GWL_STYLE);
    LONG exStyle = GetWindowLongW(targetHwnd, GWL_EXSTYLE);

    if (style & WS_CHILD) {
        outReason = "Child window style";
        return false;
    }
    if ((exStyle & WS_EX_TOOLWINDOW) && !(exStyle & WS_EX_APPWINDOW)) {
        outReason = "Tool window style";
        return false;
    }

    RECT r;
    if (!getWindowBounds(targetHwnd, r)) {
        outReason = "Could not retrieve bounds";
        return false;
    }

    int width = r.right - r.left;
    int height = r.bottom - r.top;
    if (width < 160 || height < 100) {
        outReason = "Window too small for pet (width < 160 or height < 100)";
        return false;
    }

    WCHAR className[256] = {0};
    if (GetClassNameW(targetHwnd, className, 256) > 0) {
        const WCHAR* excluded[] = {
            L"Progman", L"WorkerW", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd",
            L"Windows.UI.Core.CoreWindow", L"DV2ControlHost", L"Button",
            L"SidecarWindow", L"tooltips_class32", L"#32768",
            L"Windows.UI.Input.InputSite.WindowClass"
        };
        for (const WCHAR* exc : excluded) {
            if (_wcsicmp(className, exc) == 0) {
                outReason = "Excluded OS or shell surface";
                return false;
            }
        }
    }

    WCHAR titleBuf[256] = {0};
    GetWindowTextW(targetHwnd, titleBuf, 256);

    bool isMax = (IsZoomed(targetHwnd) != 0);
    bool isFull = checkFullscreen(targetHwnd, r);

    outLedge.hwnd = targetHwnd;
    outLedge.rect = r;
    outLedge.title = titleBuf;
    outLedge.processName = procName;
    outLedge.isMaximized = isMax;
    outLedge.isFullscreen = isFull;
    outReason = "Eligible";
    return true;
}

static std::string wideToUtf8Log(const std::wstring& ws) {
    if (ws.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), NULL, 0, NULL, NULL);
    if (len <= 0) return "";
    std::string out(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), out.data(), len, NULL, NULL);
    return out;
}

bool WindowTracker::getActiveWindowLedge(const std::vector<HWND>& excludeHwnds, WindowLedge& outLedge) {
    HWND fg = GetForegroundWindow();
    std::string reason;
    if (evaluateCandidate(fg, excludeHwnds, outLedge, reason)) {
        if (g_lastLoggedTarget != outLedge.hwnd) {
            std::string pName = wideToUtf8Log(outLedge.processName);
            std::ostringstream ss;
            ss << "[WindowTracker] Active window acquired: HWND 0x" << std::hex << (uintptr_t)outLedge.hwnd
               << std::dec << " [" << pName << "] at [" << outLedge.rect.left << ", "
               << outLedge.rect.top << ", " << outLedge.rect.right << ", " << outLedge.rect.bottom
               << "] (Maximized: " << (outLedge.isMaximized ? "Yes" : "No")
               << ", Fullscreen: " << (outLedge.isFullscreen ? "Yes" : "No") << ")";
            Logger::logInfo(ss.str());
            g_lastLoggedTarget = outLedge.hwnd;
            g_lastLoggedRejected = NULL;
        }
        return true;
    } else {
        if (fg && g_lastLoggedRejected != fg) {
            DWORD pid = 0;
            GetWindowThreadProcessId(fg, &pid);
            std::wstring proc = getProcessName(pid);
            std::string pName = wideToUtf8Log(proc);
            std::ostringstream ss;
            ss << "[WindowTracker] Active window rejected: HWND 0x" << std::hex << (uintptr_t)fg
               << std::dec << " [" << pName << "]: " << reason;
            Logger::logInfo(ss.str());
            g_lastLoggedRejected = fg;
        }
        return false;
    }
}

struct EnumContext {
    const std::vector<HWND>* exclude;
    std::vector<WindowLedge>* ledges;
};

static BOOL CALLBACK EnumWindowsCallback(HWND hwnd, LPARAM lParam) {
    auto* ctx = reinterpret_cast<EnumContext*>(lParam);
    WindowLedge ledge;
    std::string reason;
    if (WindowTracker::evaluateCandidate(hwnd, *ctx->exclude, ledge, reason)) {
        ctx->ledges->push_back(ledge);
    }
    return TRUE;
}

std::vector<WindowLedge> WindowTracker::findEligibleWindows(const std::vector<HWND>& excludeHwnds) {
    std::vector<WindowLedge> result;
    EnumContext ctx = { &excludeHwnds, &result };
    EnumWindows(EnumWindowsCallback, reinterpret_cast<LPARAM>(&ctx));
    return result;
}

bool WindowTracker::isWindowValidAndVisible(HWND hwnd, RECT& outRect) {
    if (!hwnd || !IsWindow(hwnd) || !IsWindowVisible(hwnd) || IsIconic(hwnd)) return false;
    if (isWindowCloaked(hwnd)) return false;

    if (getWindowBounds(hwnd, outRect)) {
        int w = outRect.right - outRect.left;
        int h = outRect.bottom - outRect.top;
        return (w >= 120 && h >= 80);
    }
    return false;
}

} // namespace cato
