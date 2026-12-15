#pragma once
#include <windows.h>
#include <GL/gl.h>
#include <vector>
#include <cstdint>

namespace cato {

class GLRenderer {
public:
    GLRenderer(int width, int height);
    ~GLRenderer();

    bool init();
    void resize(int width, int height);
    void beginFrame();
    void renderSprite(const uint32_t* spritePixels, int spriteW, int spriteH, float posX, float posY, float scale, bool flipX, float angleDeg = 0.0f);
    void endFrame(uint32_t* outPixels);

    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }

private:
    int m_width;
    int m_height;
    HWND m_dummyHwnd;
    HDC m_hdc;
    HGLRC m_hglrc;
    GLuint m_spriteTex;
    std::vector<uint32_t> m_frameBuffer;
};

} // namespace cato
