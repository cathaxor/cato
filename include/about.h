#pragma once
#include <windows.h>

namespace cato {

class AboutWindow {
public:
    static const int WIDTH = 420;
    static const int HEIGHT = 320;

    static void show(HWND parent);

private:
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static void openUrl(HWND hwnd, const wchar_t* url);
};

} // namespace cato
