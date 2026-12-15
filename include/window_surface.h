#pragma once
#include <windows.h>
#include <vector>
#include <cstdint>

namespace cato {

class LayeredSurface {
public:
    LayeredSurface(int width, int height);
    ~LayeredSurface();

    void resize(int width, int height);
    void present(HWND hwnd, const uint32_t* pixelBuffer, int x, int y, uint8_t alpha = 255);

    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }
    HDC getDC() const { return m_memDC; }

private:
    int m_width;
    int m_height;
    HDC m_memDC;
    HBITMAP m_hBitmap;
    HBITMAP m_oldBitmap;
    uint32_t* m_bits;
};

} // namespace cato
