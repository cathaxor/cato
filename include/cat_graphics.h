#pragma once
#include "config.h"
#include <vector>
#include <cstdint>

namespace cato {

enum class AnimState {
    Idle,
    Sit,
    Perched,
    Walk,
    Run,
    Jump,
    Falling,
    Land,
    Sleep,
    Wake,
    Scratch,
    Groom,
    Play,
    ApproachingWindow,
    Climbing,
    ReturnToDesktop,
    Petting,
    Dragged,
    ParachuteJump
};

enum class FacingDirection {
    Left,
    Right
};

struct ColorRGBA {
    uint8_t r, g, b, a;
};

struct CatPalette {
    ColorRGBA outline;
    ColorRGBA fur_main;
    ColorRGBA fur_dark;
    ColorRGBA fur_light;
    ColorRGBA white;
    ColorRGBA pink;
    ColorRGBA eye_iris;
    ColorRGBA eye_pupil;
    ColorRGBA collar;
    ColorRGBA bell;

    static CatPalette forBreed(CatBreed breed);
};

class CatSpriteGenerator {
public:
    static const int SPRITE_WIDTH = 48;
    static const int SPRITE_HEIGHT = 64;
    static const int BASE_SPRITE_HEIGHT = 36;

    static void generateFrame(
        std::vector<uint32_t>& buffer,
        AnimState state,
        FacingDirection dir,
        uint64_t tick,
        float vy,
        CatBreed breed,
        bool isPerchedOnWindow = false,
        int parachutePhase = 0,
        bool isGrounded = true,
        float speedMultiplier = 1.0f,
        int emotion = 0,
        float lookDx = 0.0f,
        float lookDy = 0.0f,
        const uint32_t* customSkinPixels = nullptr,
        int customSkinWidth = 0,
        int customSkinHeight = 0,
        bool applyNight = false,
        CatAccessory accessory = CatAccessory::None
    );

private:
    static void drawAccessory(
        std::vector<uint32_t>& buf,
        CatAccessory acc,
        uint64_t tick,
        AnimState state,
        FacingDirection dir,
        int anchorX,
        int anchorY
    );
    static void setPixel(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col);
    static void fillRect(std::vector<uint32_t>& buf, int x, int y, int w, int h, ColorRGBA col);
    static void drawLine(std::vector<uint32_t>& buf, int x0, int y0, int x1, int y1, ColorRGBA col);
    static void drawWhiskers(std::vector<uint32_t>& buf, int hx, int hy, const CatPalette& p, FacingDirection dir);
    static void drawHeart(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col);
    static void drawNote(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col);
    static void drawQuestion(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col);
    static void drawSparkle(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col);
    static void drawAnger(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col);
    static void drawExclamation(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col);
    static void drawYarnBall(std::vector<uint32_t>& buf, int x, int y, int animTick);
    static void drawScratchPost(std::vector<uint32_t>& buf, int x, int y, int animTick);
    static void drawParachute(std::vector<uint32_t>& buf, uint64_t tick, int phase, const CatPalette& p);
};

} // namespace cato
