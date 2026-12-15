#include "window_surface.h"
#include <cstring>

namespace cato {

LayeredSurface::LayeredSurface(int width, int height)
    : m_width(width), m_height(height), m_memDC(NULL), m_hBitmap(NULL), m_oldBitmap(NULL), m_bits(nullptr) {
    if (width <= 0 || height <= 0) {
        m_width = 0;
        m_height = 0;
        return;
    }

    HDC screenDC = GetDC(NULL);
    if (!screenDC) return;

    m_memDC = CreateCompatibleDC(screenDC);
    if (m_memDC) {
        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = width;
        bmi.bmiHeader.biHeight = -height; // Top-down
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        m_hBitmap = CreateDIBSection(m_memDC, &bmi, DIB_RGB_COLORS, (void**)&m_bits, NULL, 0);
        if (m_hBitmap && m_bits) {
            std::memset(m_bits, 0, (size_t)width * (size_t)height * sizeof(uint32_t));
            m_oldBitmap = (HBITMAP)SelectObject(m_memDC, m_hBitmap);
        } else {
            if (m_hBitmap) {
                DeleteObject(m_hBitmap);
                m_hBitmap = NULL;
            }
            m_bits = nullptr;
        }
    }

    ReleaseDC(NULL, screenDC);
}

LayeredSurface::~LayeredSurface() {
    if (m_memDC) {
        if (m_oldBitmap) {
            SelectObject(m_memDC, m_oldBitmap);
            m_oldBitmap = NULL;
        }
        DeleteDC(m_memDC);
        m_memDC = NULL;
    }
    if (m_hBitmap) {
        DeleteObject(m_hBitmap);
        m_hBitmap = NULL;
    }
    m_bits = nullptr;
}

void LayeredSurface::resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    if (m_width == width && m_height == height && m_hBitmap && m_bits) return;

    if (!m_memDC) {
        HDC screenDC = GetDC(NULL);
        if (screenDC) {
            m_memDC = CreateCompatibleDC(screenDC);
            ReleaseDC(NULL, screenDC);
        }
        if (!m_memDC) return;
    }

    if (m_oldBitmap) {
        SelectObject(m_memDC, m_oldBitmap);
        m_oldBitmap = NULL;
    }
    if (m_hBitmap) {
        DeleteObject(m_hBitmap);
        m_hBitmap = NULL;
    }
    m_bits = nullptr;

    m_width = width;
    m_height = height;

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    m_hBitmap = CreateDIBSection(m_memDC, &bmi, DIB_RGB_COLORS, (void**)&m_bits, NULL, 0);
    if (m_hBitmap && m_bits) {
        std::memset(m_bits, 0, (size_t)width * (size_t)height * sizeof(uint32_t));
        m_oldBitmap = (HBITMAP)SelectObject(m_memDC, m_hBitmap);
    } else {
        if (m_hBitmap) {
            DeleteObject(m_hBitmap);
            m_hBitmap = NULL;
        }
        m_bits = nullptr;
    }
}

void LayeredSurface::present(HWND hwnd, const uint32_t* pixelBuffer, int x, int y, uint8_t alpha) {
    if (!hwnd || !m_memDC || !m_hBitmap || !m_bits || !pixelBuffer || m_width <= 0 || m_height <= 0) return;

    // Copy rendered pixels into DIB section
    std::memcpy(m_bits, pixelBuffer, (size_t)m_width * (size_t)m_height * sizeof(uint32_t));

    POINT ptSrc = {0, 0};
    SIZE sizeWnd = {m_width, m_height};
    POINT ptDst = {x, y};

    BLENDFUNCTION blend = {};
    blend.BlendOp = AC_SRC_OVER;
    blend.BlendFlags = 0;
    blend.SourceConstantAlpha = alpha;
    blend.AlphaFormat = AC_SRC_ALPHA; // 32-bit premultiplied alpha

    HDC screenDC = GetDC(NULL);
    if (!screenDC) return;
    UpdateLayeredWindow(
        hwnd,
        screenDC,
        &ptDst,
        &sizeWnd,
        m_memDC,
        &ptSrc,
        0,
        &blend,
        ULW_ALPHA
    );
    ReleaseDC(NULL, screenDC);
}

} // namespace cato
