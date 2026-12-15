#include "gl_renderer.h"
#include "log.h"
#include <cstring>
#include <algorithm>
#include <cmath>

#ifndef GL_BGRA_EXT
#define GL_BGRA_EXT 0x80E1
#endif

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

namespace cato {

static const int TEX_WIDTH = 64;
static const int TEX_HEIGHT = 64;

GLRenderer::GLRenderer(int width, int height)
    : m_width(width), m_height(height), m_dummyHwnd(NULL), m_hdc(NULL), m_hglrc(NULL), m_spriteTex(0) {
    m_frameBuffer.assign(width * height, 0);
}

GLRenderer::~GLRenderer() {
    if (m_hglrc) {
        if (m_spriteTex) {
            glDeleteTextures(1, &m_spriteTex);
            m_spriteTex = 0;
        }
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(m_hglrc);
        m_hglrc = NULL;
    }
    if (m_dummyHwnd && m_hdc) {
        ReleaseDC(m_dummyHwnd, m_hdc);
        m_hdc = NULL;
        DestroyWindow(m_dummyHwnd);
        m_dummyHwnd = NULL;
    }
}

bool GLRenderer::init() {
    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"CatoGLOffscreenClass";
    RegisterClassExW(&wc);

    m_dummyHwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW,
        L"CatoGLOffscreenClass",
        L"CatoGLOffscreen",
        WS_POPUP,
        -32000, -32000, m_width, m_height,
        NULL, NULL, GetModuleHandleW(NULL), NULL
    );

    if (!m_dummyHwnd) {
        Logger::logError("Failed to create dummy window for WGL context");
        return false;
    }

    m_hdc = GetDC(m_dummyHwnd);

    PIXELFORMATDESCRIPTOR pfd = {0};
    pfd.nSize = sizeof(PIXELFORMATDESCRIPTOR);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cAlphaBits = 8;
    pfd.cDepthBits = 16;

    int pixelFormat = ChoosePixelFormat(m_hdc, &pfd);
    if (!pixelFormat || !SetPixelFormat(m_hdc, pixelFormat, &pfd)) {
        Logger::logError("Failed to set pixel format for OpenGL");
        return false;
    }

    m_hglrc = wglCreateContext(m_hdc);
    if (!m_hglrc || !wglMakeCurrent(m_hdc, m_hglrc)) {
        Logger::logError("Failed to create/activate WGL OpenGL context");
        return false;
    }

    // Allocate Power-of-Two 64x64 Texture to prevent any non-power-of-two stride or padding streaks
    glGenTextures(1, &m_spriteTex);
    glBindTexture(GL_TEXTURE_2D, m_spriteTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    std::vector<uint32_t> emptyTex(TEX_WIDTH * TEX_HEIGHT, 0);
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA,
        TEX_WIDTH,
        TEX_HEIGHT,
        0,
        GL_BGRA_EXT,
        GL_UNSIGNED_BYTE,
        emptyTex.data()
    );

    glViewport(0, 0, m_width, m_height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, m_width, m_height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); // Premultiplied alpha
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);

    Logger::logInfo("OpenGL rendering context initialized successfully with 64x64 POT texture.");
    return true;
}

void GLRenderer::resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    if (m_width == width && m_height == height) return;

    m_width = width;
    m_height = height;
    m_frameBuffer.assign(width * height, 0);

    if (m_dummyHwnd) {
        SetWindowPos(m_dummyHwnd, NULL, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    if (m_hglrc && m_hdc) {
        wglMakeCurrent(m_hdc, m_hglrc);
        glViewport(0, 0, m_width, m_height);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrtho(0, m_width, m_height, 0, -1, 1);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
    }
}

void GLRenderer::beginFrame() {
    std::fill(m_frameBuffer.begin(), m_frameBuffer.end(), 0);

    if (m_hglrc && m_hdc) {
        wglMakeCurrent(m_hdc, m_hglrc);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
    }
}

void GLRenderer::renderSprite(
    const uint32_t* spritePixels,
    int spriteW,
    int spriteH,
    float posX,
    float posY,
    float scale,
    bool flipX,
    float angleDeg
) {
    if (!spritePixels || spriteW <= 0 || spriteH <= 0 || spriteW > TEX_WIDTH || spriteH > TEX_HEIGHT) return;

    if (m_hglrc && m_hdc) {
        glBindTexture(GL_TEXTURE_2D, m_spriteTex);

        // Upload only the exact sprite rectangle into the 64x64 POT texture
        glTexSubImage2D(
            GL_TEXTURE_2D,
            0,
            0,
            0,
            spriteW,
            spriteH,
            GL_BGRA_EXT,
            GL_UNSIGNED_BYTE,
            spritePixels
        );

        glEnable(GL_TEXTURE_2D);
        glPushMatrix();

        float drawW = spriteW * scale;
        float drawH = spriteH * scale;

        glTranslatef(posX, posY, 0.0f);
        if (angleDeg != 0.0f) {
            glRotatef(angleDeg, 0.0f, 0.0f, 1.0f);
        }
        if (flipX) {
            glScalef(-1.0f, 1.0f, 1.0f);
        }

        float halfW = drawW / 2.0f;
        float bottomY = 0.0f;
        float topY = -drawH;

        // Texture coordinates mapped precisely to the subregion [0 .. spriteW/64], [0 .. spriteH/64]
        float u1 = (float)spriteW / (float)TEX_WIDTH;
        float v1 = (float)spriteH / (float)TEX_HEIGHT;

        glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 0.0f); glVertex2f(-halfW, topY);
        glTexCoord2f(u1,   0.0f); glVertex2f(halfW,  topY);
        glTexCoord2f(u1,   v1);   glVertex2f(halfW,  bottomY);
        glTexCoord2f(0.0f, v1);   glVertex2f(-halfW, bottomY);
        glEnd();

        glPopMatrix();
        glDisable(GL_TEXTURE_2D);
    } else {
        // Software nearest-neighbor fallback when WGL/OpenGL context is unavailable (e.g., RDP / VM)
        if (scale <= 0.0f) return;
        float drawW = spriteW * scale;
        float drawH = spriteH * scale;
        int dstLeft = (int)std::round(posX - drawW * 0.5f);
        int dstTop = (int)std::round(posY - drawH);
        int dstW = (int)std::round(drawW);
        int dstH = (int)std::round(drawH);
        if (dstW <= 0 || dstH <= 0) return;

        for (int dy = 0; dy < dstH; ++dy) {
            int oy = dstTop + dy;
            if (oy < 0 || oy >= m_height) continue;
            int sy = std::clamp((dy * spriteH) / dstH, 0, spriteH - 1);
            for (int dx = 0; dx < dstW; ++dx) {
                int ox = dstLeft + dx;
                if (ox < 0 || ox >= m_width) continue;
                int sx = std::clamp((dx * spriteW) / dstW, 0, spriteW - 1);
                if (flipX) sx = (spriteW - 1) - sx;
                uint32_t pix = spritePixels[sy * spriteW + sx];
                if ((pix >> 24) > 0) {
                    m_frameBuffer[(size_t)oy * (size_t)m_width + (size_t)ox] = pix;
                }
            }
        }
    }
}

void GLRenderer::endFrame(uint32_t* outPixels) {
    if (!outPixels) return;

    if (m_hglrc && m_hdc) {
        glFlush();
        glReadPixels(0, 0, m_width, m_height, GL_BGRA_EXT, GL_UNSIGNED_BYTE, m_frameBuffer.data());

        // Vertical flip from OpenGL bottom-to-top to DIB top-to-bottom
        for (int y = 0; y < m_height; ++y) {
            int srcY = m_height - 1 - y;
            std::memcpy(
                &outPixels[y * m_width],
                &m_frameBuffer[srcY * m_width],
                m_width * sizeof(uint32_t)
            );
        }
    } else if (!m_frameBuffer.empty()) {
        // Software fallback buffer is already top-down BGRA
        std::memcpy(outPixels, m_frameBuffer.data(), (size_t)m_width * (size_t)m_height * sizeof(uint32_t));
    }
}

} // namespace cato
