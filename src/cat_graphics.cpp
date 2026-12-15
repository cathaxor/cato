#include "cat_graphics.h"
#include "cat_sprites_data.inl"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace cato {

CatPalette CatPalette::forBreed(CatBreed breed) {
    switch (breed) {
        case CatBreed::ClassicCato:
        default:
            // Classic Cato from Reference Image: Grey & white tabby with pink ears and white bib
            return {
                {26, 32, 44, 255},    // outline (dark slate #1A202C)
                {148, 163, 184, 255}, // fur_main (slate-400 silver grey #94A3B8)
                {71, 85, 105, 255},   // fur_dark (slate-600 charcoal stripes #475569)
                {203, 213, 225, 255}, // fur_light (slate-300 light silver #CBD5E1)
                {255, 255, 255, 255}, // white (pure white muzzle, bib, paws, tail tip)
                {255, 168, 186, 255}, // pink (soft pastel pink for inner ears, nose, blush #FFA8BA)
                {56, 189, 248, 255},  // eye_iris (vibrant sapphire blue iris #38BDF8)
                {15, 23, 42, 255},    // eye_pupil (near black #0F172A)
                {59, 130, 246, 255},  // collar (soft blue #3B82F6)
                {250, 204, 21, 255}   // bell (gold #FACC15)
            };
        case CatBreed::GingerTabby:
            return {
                {45, 25, 16, 255},
                {240, 140, 56, 255},
                {191, 92, 23, 255},
                {255, 200, 140, 255},
                {255, 245, 235, 255},
                {255, 165, 180, 255},
                {46, 175, 110, 255}, // green eyes
                {20, 20, 20, 255},
                {220, 45, 45, 255},
                {255, 215, 0, 255}
            };
        case CatBreed::Tuxedo:
            return {
                {18, 20, 24, 255},
                {35, 39, 47, 255},
                {22, 25, 30, 255},
                {60, 66, 80, 255},
                {248, 250, 252, 255},
                {244, 114, 182, 255},
                {245, 158, 11, 255}, // amber eyes
                {15, 15, 15, 255},
                {59, 130, 246, 255},
                {255, 215, 0, 255}
            };
        case CatBreed::Calico:
            return {
                {40, 24, 16, 255},
                {255, 248, 240, 255},
                {51, 65, 85, 255},
                {234, 88, 12, 255},
                {255, 255, 255, 255},
                {251, 113, 133, 255},
                {20, 184, 166, 255}, // emerald
                {20, 20, 20, 255},
                {168, 85, 247, 255},
                {255, 215, 0, 255}
            };
        case CatBreed::MidnightBlack:
            return {
                {10, 10, 12, 255},
                {28, 28, 32, 255},
                {18, 18, 20, 255},
                {63, 63, 70, 255},
                {45, 45, 52, 255},
                {190, 24, 93, 255},
                {250, 204, 21, 255}, // golden yellow
                {10, 10, 10, 255},
                {239, 68, 68, 255},
                {255, 215, 0, 255}
            };
        case CatBreed::Siamese:
            return {
                {35, 25, 20, 255},
                {245, 235, 220, 255},
                {70, 50, 40, 255},
                {255, 250, 240, 255},
                {255, 255, 255, 255},
                {244, 114, 182, 255},
                {56, 189, 248, 255}, // sapphire blue
                {15, 23, 42, 255},
                {16, 185, 129, 255},
                {255, 215, 0, 255}
            };
    }
}

static inline uint32_t toPixel(ColorRGBA c) {
    uint32_t a = c.a;
    uint32_t r = (c.r * a) / 255;
    uint32_t g = (c.g * a) / 255;
    uint32_t b = (c.b * a) / 255;
    return (a << 24) | (r << 16) | (g << 8) | b;
}

void CatSpriteGenerator::setPixel(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col) {
    int maxH = (int)buf.size() / SPRITE_WIDTH;
    if (x < 0 || x >= SPRITE_WIDTH || y < 0 || y >= maxH) return;
    buf[y * SPRITE_WIDTH + x] = toPixel(col);
}

void CatSpriteGenerator::fillRect(std::vector<uint32_t>& buf, int x, int y, int w, int h, ColorRGBA col) {
    for (int dy = 0; dy < h; ++dy) {
        for (int dx = 0; dx < w; ++dx) {
            setPixel(buf, x + dx, y + dy, col);
        }
    }
}

void CatSpriteGenerator::drawLine(std::vector<uint32_t>& buf, int x0, int y0, int x1, int y1, ColorRGBA col) {
    int dx = std::abs(x1 - x0);
    int dy = std::abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    while (true) {
        setPixel(buf, x0, y0, col);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void CatSpriteGenerator::drawWhiskers(std::vector<uint32_t>& buf, int hx, int hy, const CatPalette& p, FacingDirection) {
    setPixel(buf, hx + 10, hy + 5, p.white);
    setPixel(buf, hx + 11, hy + 4, p.white);
    setPixel(buf, hx + 12, hy + 4, p.white);

    setPixel(buf, hx + 10, hy + 6, p.white);
    setPixel(buf, hx + 11, hy + 6, p.white);
    setPixel(buf, hx + 12, hy + 6, p.white);

    setPixel(buf, hx + 10, hy + 7, p.white);
    setPixel(buf, hx + 11, hy + 8, p.white);
    setPixel(buf, hx + 12, hy + 8, p.white);
}

void CatSpriteGenerator::drawHeart(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col) {
    setPixel(buf, x + 1, y, col);
    setPixel(buf, x + 3, y, col);
    fillRect(buf, x, y + 1, 5, 2, col);
    setPixel(buf, x + 1, y + 3, col);
    setPixel(buf, x + 2, y + 3, col);
    setPixel(buf, x + 3, y + 3, col);
    setPixel(buf, x + 2, y + 4, col);
}

void CatSpriteGenerator::drawNote(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col) {
    setPixel(buf, x + 2, y, col);
    setPixel(buf, x + 3, y, col);
    setPixel(buf, x + 2, y + 1, col);
    setPixel(buf, x + 2, y + 2, col);
    setPixel(buf, x + 2, y + 3, col);
    fillRect(buf, x, y + 3, 3, 2, col);
}

void CatSpriteGenerator::drawQuestion(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col) {
    fillRect(buf, x + 1, y, 3, 1, col);
    setPixel(buf, x, y + 1, col);
    setPixel(buf, x + 4, y + 1, col);
    setPixel(buf, x + 3, y + 2, col);
    setPixel(buf, x + 2, y + 3, col);
    setPixel(buf, x + 2, y + 5, col);
}

void CatSpriteGenerator::drawSparkle(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col) {
    setPixel(buf, x + 2, y, col);
    setPixel(buf, x + 1, y + 1, col);
    fillRect(buf, x, y + 2, 5, 1, col);
    setPixel(buf, x + 3, y + 1, col);
    setPixel(buf, x + 1, y + 3, col);
    setPixel(buf, x + 3, y + 3, col);
    setPixel(buf, x + 2, y + 4, col);
}

void CatSpriteGenerator::drawAnger(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col) {
    drawLine(buf, x, y, x + 4, y + 4, col);
    drawLine(buf, x + 4, y, x, y + 4, col);
    setPixel(buf, x + 2, y - 1, col);
    setPixel(buf, x + 2, y + 5, col);
    setPixel(buf, x - 1, y + 2, col);
    setPixel(buf, x + 5, y + 2, col);
}

void CatSpriteGenerator::drawExclamation(std::vector<uint32_t>& buf, int x, int y, ColorRGBA col) {
    fillRect(buf, x + 1, y, 2, 4, col);
    fillRect(buf, x + 1, y + 5, 2, 2, col);
}

void CatSpriteGenerator::drawYarnBall(std::vector<uint32_t>& buf, int x, int y, int animTick) {
    ColorRGBA red = {239, 68, 68, 255};
    ColorRGBA darkRed = {185, 28, 28, 255};
    ColorRGBA lightRed = {252, 165, 165, 255};
    ColorRGBA white = {255, 255, 255, 255};

    fillRect(buf, x + 1, y, 6, 8, darkRed);
    fillRect(buf, x, y + 1, 8, 6, darkRed);
    fillRect(buf, x + 1, y + 1, 6, 6, red);

    int swirl = (animTick / 8) % 2;
    if (swirl == 0) {
        setPixel(buf, x + 2, y + 2, lightRed);
        setPixel(buf, x + 3, y + 3, lightRed);
        setPixel(buf, x + 4, y + 4, lightRed);
        setPixel(buf, x + 5, y + 3, lightRed);
    } else {
        setPixel(buf, x + 4, y + 2, lightRed);
        setPixel(buf, x + 3, y + 3, lightRed);
        setPixel(buf, x + 2, y + 4, lightRed);
        setPixel(buf, x + 3, y + 5, lightRed);
    }

    setPixel(buf, x - 1, y + 6, white);
    setPixel(buf, x - 2, y + 7, white);
    setPixel(buf, x - 3, y + 6, white);
}

void CatSpriteGenerator::drawScratchPost(std::vector<uint32_t>& buf, int x, int y, int animTick) {
    ColorRGBA postWood = {180, 83, 9, 255};
    ColorRGBA postLight = {217, 119, 6, 255};
    ColorRGBA postDark = {120, 53, 15, 255};
    ColorRGBA spark = {254, 240, 138, 255};

    fillRect(buf, x, y - 24, 5, 26, postWood);
    fillRect(buf, x, y - 24, 1, 26, postDark);
    fillRect(buf, x + 4, y - 24, 1, 26, postLight);

    ColorRGBA scratchCol = {254, 202, 202, 255};
    setPixel(buf, x + 1, y - 16, scratchCol);
    setPixel(buf, x + 2, y - 15, scratchCol);
    setPixel(buf, x + 1, y - 10, scratchCol);
    setPixel(buf, x + 2, y - 9, scratchCol);

    int sTick = (animTick / 4) % 2;
    if (sTick == 0) {
        setPixel(buf, x - 2, y - 14, spark);
        setPixel(buf, x - 3, y - 16, spark);
    } else {
        setPixel(buf, x - 2, y - 11, spark);
        setPixel(buf, x - 3, y - 9, spark);
    }
}

void CatSpriteGenerator::drawParachute(std::vector<uint32_t>& buf, uint64_t tick, int phase, const CatPalette& /*p*/) {
    if (phase == 0) return; // None

    ColorRGBA cOutline = {30, 41, 59, 255};      // slate charcoal outline
    ColorRGBA cCord    = {226, 232, 240, 240};   // light silver cord
    ColorRGBA cBlue    = {56, 189, 248, 255};    // sky blue panel
    ColorRGBA cPink    = {251, 113, 133, 255};   // coral pink panel
    ColorRGBA cWhite   = {255, 255, 255, 255};   // white panel
    ColorRGBA cYellow  = {250, 204, 21, 255};    // yellow panel
    ColorRGBA cVent    = {239, 68, 68, 255};     // red vent button
    ColorRGBA cHarness = {217, 119, 6, 255};     // amber leather straps
    ColorRGBA cBuckle  = {250, 204, 21, 255};    // gold buckle

    int harnessX = 24;
    int harnessY = 44; // anchor point on Cato's shoulders/harness

    if (phase == 1) { // CrouchPrep
        // Packed parachute pack on back
        fillRect(buf, harnessX - 4, harnessY - 6, 8, 5, cOutline);
        fillRect(buf, harnessX - 3, harnessY - 5, 6, 3, cBlue);
        setPixel(buf, harnessX - 1, harnessY - 4, cPink);
        setPixel(buf, harnessX, harnessY - 4, cWhite);
        setPixel(buf, harnessX + 1, harnessY - 4, cYellow);
        // Harness strap
        for (int dx = -3; dx <= 3; dx++) setPixel(buf, harnessX + dx, harnessY, cHarness);
        setPixel(buf, harnessX, harnessY, cBuckle);
    } else if (phase == 2) { // LeapUpward
        // Packed pack with pilot chute streamer fluttering up
        fillRect(buf, harnessX - 4, harnessY - 6, 8, 5, cOutline);
        fillRect(buf, harnessX - 3, harnessY - 5, 6, 3, cBlue);
        for (int dx = -3; dx <= 3; dx++) setPixel(buf, harnessX + dx, harnessY, cHarness);
        setPixel(buf, harnessX, harnessY, cBuckle);
        // Pilot chute ribbon
        int trail = (int)((tick / 3) % 3);
        drawLine(buf, harnessX, harnessY - 6, harnessX - 1 + trail, harnessY - 14, cCord);
        fillRect(buf, harnessX - 2 + trail, harnessY - 16, 4, 3, cPink);
    } else if (phase == 3) { // Deploying (blossoming open)
        int cx = 24;
        int cy = 18;
        int rx = 12;
        int ry = 7;

        // 4 suspension lines
        drawLine(buf, cx - 10, cy + 5, harnessX - 2, harnessY, cCord);
        drawLine(buf, cx - 4,  cy + 6, harnessX - 1, harnessY, cCord);
        drawLine(buf, cx + 4,  cy + 6, harnessX + 1, harnessY, cCord);
        drawLine(buf, cx + 10, cy + 5, harnessX + 2, harnessY, cCord);

        // Dome
        for (int y = cy - ry; y <= cy + 5; y++) {
            for (int x = cx - rx; x <= cx + rx; x++) {
                float dx = (float)(x - cx) / (float)rx;
                float dy = (float)(y - cy) / (float)ry;
                if (y <= cy) {
                    if ((dx * dx + dy * dy) <= 1.0f) {
                        ColorRGBA col = cWhite;
                        if (x < cx - 5) col = cBlue;
                        else if (x < cx) col = cPink;
                        else if (x < cx + 5) col = cWhite;
                        else col = cYellow;
                        setPixel(buf, x, y, col);
                    }
                } else if (std::abs(dx) <= 0.92f) {
                    ColorRGBA col = cWhite;
                    if (x < cx - 5) col = cBlue;
                    else if (x < cx) col = cPink;
                    else if (x < cx + 5) col = cWhite;
                    else col = cYellow;
                    setPixel(buf, x, y, col);
                }
            }
        }
        // Outline
        for (int y = cy - ry; y <= cy + 5; y++) {
            for (int x = cx - rx; x <= cx + rx; x++) {
                float dx = (float)(x - cx) / (float)rx;
                float dy = (float)(y - cy) / (float)ry;
                float d = dx * dx + dy * dy;
                if (y <= cy && d > 0.82f && d <= 1.10f) setPixel(buf, x, y, cOutline);
                if (y >= cy - ry + 1 && (x == cx - 5 || x == cx || x == cx + 5)) setPixel(buf, x, y, cOutline);
            }
        }
        for (int x = cx - 10; x <= cx + 10; x++) setPixel(buf, x, cy + 5, cOutline);
        setPixel(buf, cx, cy - ry, cVent);

        // Harness on cat
        for (int dx = -3; dx <= 3; dx++) setPixel(buf, harnessX + dx, harnessY, cHarness);
        setPixel(buf, harnessX, harnessY, cBuckle);
    } else if (phase == 4) { // Gliding
        int sway = (int)std::round(std::sin(tick * 0.12f) * 2.0f);
        int cx = 24 + sway;
        int cy = 13;
        int rx = 18;
        int ry = 10;

        // 4 suspension lines connecting canopy rim to cat harness
        drawLine(buf, cx - 16, cy + 6, harnessX - 3, harnessY, cCord);
        drawLine(buf, cx - 6,  cy + 8, harnessX - 1, harnessY, cCord);
        drawLine(buf, cx + 6,  cy + 8, harnessX + 1, harnessY, cCord);
        drawLine(buf, cx + 16, cy + 6, harnessX + 3, harnessY, cCord);

        // Full canopy dome
        for (int y = cy - ry; y <= cy + 8; y++) {
            for (int x = cx - rx; x <= cx + rx; x++) {
                float dx = (float)(x - cx) / (float)rx;
                float dy = (float)(y - cy) / (float)ry;
                if (y <= cy) {
                    if ((dx * dx + dy * dy) <= 1.0f) {
                        ColorRGBA col = cWhite;
                        if (x < cx - 8) col = cBlue;
                        else if (x < cx) col = cPink;
                        else if (x < cx + 8) col = cWhite;
                        else col = cYellow;
                        setPixel(buf, x, y, col);
                    }
                } else if (y <= cy + 8 && std::abs(dx) <= 0.92f) {
                    ColorRGBA col = cWhite;
                    if (x < cx - 8) col = cBlue;
                    else if (x < cx) col = cPink;
                    else if (x < cx + 8) col = cWhite;
                    else col = cYellow;
                    setPixel(buf, x, y, col);
                }
            }
        }

        // Outline and ribs
        for (int y = cy - ry; y <= cy + 8; y++) {
            for (int x = cx - rx; x <= cx + rx; x++) {
                float dx = (float)(x - cx) / (float)rx;
                float dy = (float)(y - cy) / (float)ry;
                float d = dx * dx + dy * dy;
                if (y <= cy && d > 0.85f && d <= 1.08f) {
                    setPixel(buf, x, y, cOutline);
                }
                if (y >= cy - ry + 2 && y <= cy + 8) {
                    if (x == cx - 8 || x == cx || x == cx + 8) {
                        setPixel(buf, x, y, cOutline);
                    }
                }
            }
        }
        for (int x = cx - 16; x <= cx + 16; x++) {
            setPixel(buf, x, cy + 8, cOutline);
        }

        // Top vent
        setPixel(buf, cx, cy - ry, cOutline);
        setPixel(buf, cx - 1, cy - ry + 1, cOutline);
        setPixel(buf, cx + 1, cy - ry + 1, cOutline);
        setPixel(buf, cx, cy - ry + 1, cVent);

        // Harness on cat
        for (int dx = -3; dx <= 3; dx++) setPixel(buf, harnessX + dx, harnessY, cHarness);
        setPixel(buf, harnessX, harnessY, cBuckle);
    } else if (phase == 5) { // Landing
        // Collapsed canopy fabric beside cat and landing stars
        int foldX = 34;
        fillRect(buf, foldX, 56, 10, 4, cPink);
        fillRect(buf, foldX + 2, 54, 6, 2, cBlue);
        setPixel(buf, foldX + 4, 53, cYellow);
        // Landing dust/sparkle stars
        int starTick = (int)((tick / 4) % 2);
        ColorRGBA cStar = {254, 240, 138, 255};
        if (starTick == 0) {
            setPixel(buf, 8, 59, cStar);
            setPixel(buf, 40, 59, cStar);
        } else {
            setPixel(buf, 6, 58, cStar);
            setPixel(buf, 42, 58, cStar);
        }
    }
}

void CatSpriteGenerator::drawAccessory(
    std::vector<uint32_t>& buf,
    CatAccessory acc,
    uint64_t tick,
    AnimState state,
    FacingDirection /*dir*/,
    int anchorX,
    int anchorY
) {
    if (acc == CatAccessory::None) return;

    // 1. Top Hat: Classic gentleman / magician black top hat
    if (acc == CatAccessory::TopHat) {
        ColorRGBA cBlack = {20, 20, 24, 255};
        ColorRGBA cCharcoal = {35, 39, 47, 255};
        ColorRGBA cSilk = {55, 65, 81, 255};
        ColorRGBA cRibbon = {220, 38, 38, 255}; // Crimson red
        ColorRGBA cBuckle = {250, 204, 21, 255}; // Gold buckle

        int brimY = anchorY - 1;
        // Brim
        fillRect(buf, anchorX - 5, brimY, 11, 1, cBlack);
        fillRect(buf, anchorX - 4, brimY, 9, 1, cCharcoal);

        // Cylinder body (7 wide, 6 high)
        int cylTop = brimY - 6;
        fillRect(buf, anchorX - 3, cylTop, 7, 5, cBlack);
        fillRect(buf, anchorX - 2, cylTop, 5, 5, cCharcoal);
        // Silk vertical shine
        for (int y = cylTop; y < cylTop + 5; ++y) {
            setPixel(buf, anchorX - 1, y, cSilk);
        }
        // Ribbon band (1 px high)
        fillRect(buf, anchorX - 3, brimY - 1, 7, 1, cRibbon);
        // Center buckle
        setPixel(buf, anchorX, brimY - 1, cBuckle);
    }
    // 2. Sunglasses: Thug life / pixel shades
    else if (acc == CatAccessory::Sunglasses) {
        if (state == AnimState::Sleep) return; // Resting while sleeping

        ColorRGBA cBlack = {15, 17, 23, 255};
        ColorRGBA cFrame = {30, 41, 59, 255};
        ColorRGBA cGlint = {255, 255, 255, 255};

        int eyeY = anchorY + 7;
        int leftLensX = anchorX - 4;
        int rightLensX = anchorX + 1;

        // Left lens (3x3)
        fillRect(buf, leftLensX, eyeY, 3, 3, cBlack);
        fillRect(buf, leftLensX, eyeY, 3, 1, cFrame);
        // Right lens (3x3)
        fillRect(buf, rightLensX, eyeY, 3, 3, cBlack);
        fillRect(buf, rightLensX, eyeY, 3, 1, cFrame);
        // Bridge connecting lenses
        setPixel(buf, leftLensX + 3, eyeY, cFrame);
        setPixel(buf, leftLensX + 3, eyeY + 1, cBlack);

        // Reflection glint (diagonal white pixels)
        setPixel(buf, leftLensX + 1, eyeY + 1, cGlint);
        setPixel(buf, rightLensX + 1, eyeY + 1, cGlint);

        // Outer temple arms
        setPixel(buf, leftLensX - 1, eyeY, cFrame);
        setPixel(buf, rightLensX + 3, eyeY, cFrame);
    }
    // 3. Party Hat: Festive cone with stripes and animated sparkle pom-pom
    else if (acc == CatAccessory::PartyHat) {
        ColorRGBA cCyan   = {34, 211, 238, 255};
        ColorRGBA cPink   = {244, 114, 182, 255};
        ColorRGBA cYellow = {250, 204, 21, 255};
        ColorRGBA cGreen  = {52, 211, 153, 255};
        ColorRGBA cWhite  = {255, 255, 255, 255};
        ColorRGBA cDark   = {30, 41, 59, 255};

        int baseY = anchorY - 1;
        // Cone rows from bottom to tip
        fillRect(buf, anchorX - 3, baseY, 7, 1, cCyan);
        setPixel(buf, anchorX - 4, baseY, cDark);
        setPixel(buf, anchorX + 4, baseY, cDark);

        fillRect(buf, anchorX - 2, baseY - 1, 5, 1, cPink);
        fillRect(buf, anchorX - 2, baseY - 2, 4, 1, cPink);
        fillRect(buf, anchorX - 1, baseY - 3, 3, 1, cYellow);
        fillRect(buf, anchorX - 1, baseY - 4, 3, 1, cYellow);
        fillRect(buf, anchorX, baseY - 5, 2, 1, cGreen);
        fillRect(buf, anchorX, baseY - 6, 2, 1, cGreen);
        setPixel(buf, anchorX, baseY - 7, cCyan);

        // Animated Golden Tassel / Pom-pom at tip
        int tasselSpark = (int)((tick / 6) % 2);
        int tipY = baseY - 8;
        fillRect(buf, anchorX - 1, tipY - 1, 3, 2, cYellow);
        setPixel(buf, anchorX, tipY - (tasselSpark == 0 ? 2 : 1), cWhite);
    }
    // 4. Winter Beanie: Warm knit beanie with folded rim, snowflake pattern & fluffy pom-pom
    else if (acc == CatAccessory::WinterBeanie) {
        ColorRGBA cRed    = {220, 38, 38, 255};
        ColorRGBA cDarkRed = {153, 27, 27, 255};
        ColorRGBA cCream  = {254, 243, 199, 255};
        ColorRGBA cStitch = {217, 119, 6, 255};
        ColorRGBA cWhite  = {255, 255, 255, 255};

        int baseY = anchorY - 1;
        // Folded cream rim (9 wide, 2 high)
        fillRect(buf, anchorX - 4, baseY - 1, 9, 2, cCream);
        // Ribbed texture
        setPixel(buf, anchorX - 3, baseY, cStitch);
        setPixel(buf, anchorX - 1, baseY, cStitch);
        setPixel(buf, anchorX + 1, baseY, cStitch);
        setPixel(buf, anchorX + 3, baseY, cStitch);

        // Red dome (7 wide, 4 high)
        fillRect(buf, anchorX - 3, baseY - 5, 7, 4, cRed);
        fillRect(buf, anchorX - 2, baseY - 6, 5, 1, cDarkRed);

        // Snowflake stitch in center
        setPixel(buf, anchorX, baseY - 4, cWhite);
        setPixel(buf, anchorX, baseY - 3, cWhite);
        setPixel(buf, anchorX - 1, baseY - 4, cWhite);
        setPixel(buf, anchorX + 1, baseY - 4, cWhite);

        // Fluffy pom-pom on top (3x3 circle)
        int pomY = baseY - 8;
        fillRect(buf, anchorX - 1, pomY, 3, 2, cWhite);
        setPixel(buf, anchorX, pomY - 1, cWhite);
        setPixel(buf, anchorX, pomY + 2, cCream);
    }
    // 5. Bowtie: Dapper crimson bowtie at Cato's collar
    else if (acc == CatAccessory::Bowtie) {
        ColorRGBA cRuby = {225, 29, 72, 255};
        ColorRGBA cDark = {159, 18, 57, 255};
        ColorRGBA cGold = {250, 204, 21, 255};
        ColorRGBA cHighlight = {251, 113, 133, 255};

        int collarY = anchorY + 12;
        int collarX = anchorX;

        // Left wing
        fillRect(buf, collarX - 3, collarY - 1, 1, 3, cRuby);
        fillRect(buf, collarX - 2, collarY, 1, 2, cDark);
        setPixel(buf, collarX - 3, collarY - 1, cHighlight);

        // Right wing
        fillRect(buf, collarX + 3, collarY - 1, 1, 3, cRuby);
        fillRect(buf, collarX + 2, collarY, 1, 2, cDark);
        setPixel(buf, collarX + 3, collarY - 1, cHighlight);

        // Center knot (gold clasp)
        fillRect(buf, collarX - 1, collarY, 3, 2, cGold);
        setPixel(buf, collarX, collarY, {254, 240, 138, 255});
    }
    // 6. Royal Crown: Imperial 3-peak golden crown with gems & sparkle
    else if (acc == CatAccessory::Crown) {
        ColorRGBA cGoldBase = {217, 119, 6, 255};
        ColorRGBA cGoldBright = {250, 204, 21, 255};
        ColorRGBA cRuby = {239, 68, 68, 255};      // Center gem
        ColorRGBA cSapphire = {59, 130, 246, 255}; // Left gem
        ColorRGBA cEmerald = {16, 185, 129, 255};  // Right gem
        ColorRGBA cSparkle = {255, 255, 255, 255};

        int baseY = anchorY - 1;
        // Base rim (7 wide, 2 high)
        fillRect(buf, anchorX - 3, baseY - 1, 7, 2, cGoldBase);
        fillRect(buf, anchorX - 2, baseY - 1, 5, 1, cGoldBright);

        // 3 Peaks: Left, Center, Right
        setPixel(buf, anchorX - 3, baseY - 2, cGoldBright);
        setPixel(buf, anchorX - 3, baseY - 3, cGoldBright);
        setPixel(buf, anchorX - 3, baseY - 2, cSapphire);

        fillRect(buf, anchorX - 1, baseY - 4, 3, 3, cGoldBright);
        setPixel(buf, anchorX, baseY - 5, cGoldBright);
        setPixel(buf, anchorX, baseY - 3, cRuby);

        setPixel(buf, anchorX + 3, baseY - 2, cGoldBright);
        setPixel(buf, anchorX + 3, baseY - 3, cGoldBright);
        setPixel(buf, anchorX + 3, baseY - 2, cEmerald);

        // Royal Sparkle shimmer on crown tip
        int shimmer = (int)((tick / 20) % 3);
        if (shimmer == 0) {
            setPixel(buf, anchorX, baseY - 6, cSparkle);
        } else if (shimmer == 1) {
            setPixel(buf, anchorX - 3, baseY - 4, cSparkle);
        } else {
            setPixel(buf, anchorX + 3, baseY - 4, cSparkle);
        }
    }
}

void CatSpriteGenerator::generateFrame(
    std::vector<uint32_t>& buffer,
    AnimState state,
    FacingDirection dir,
    uint64_t tick,
    float vy,
    CatBreed breed,
    bool isPerchedOnWindow,
    int parachutePhase,
    bool isGrounded,
    float speedMultiplier,
    int emotion,
    float lookDx,
    float lookDy,
    const uint32_t* customSkinPixels,
    int customSkinWidth,
    int customSkinHeight,
    bool applyNight,
    CatAccessory accessory
) {
    CatPalette p = CatPalette::forBreed(breed);

    // 1. Select authentic handcrafted base pixel-art frame
    const uint32_t* baseSprite = SPRITE_IDLE_BASE;
    bool isFlipped = (dir == FacingDirection::Left);
    int customFrameIdx = 0;

    if (state == AnimState::ParachuteJump) {
        if (parachutePhase == 1) { // CrouchPrep
            baseSprite = SPRITE_JUMP_CROUCH;
            customFrameIdx = 11;
        } else if (parachutePhase == 2) { // LeapUpward
            baseSprite = SPRITE_JUMP_LEAP;
            customFrameIdx = 12;
        } else if (parachutePhase == 3 || parachutePhase == 4) { // Deploying or Gliding
            baseSprite = SPRITE_DRAGGED_BASE; // Limp suspended paws under canopy
            customFrameIdx = 28;
        } else if (parachutePhase == 5) { // Landing
            baseSprite = SPRITE_JUMP_LAND;
            customFrameIdx = 14;
        } else {
            baseSprite = SPRITE_IDLE_BASE;
            customFrameIdx = 0;
        }
    } else if (isPerchedOnWindow || state == AnimState::Perched) {
        baseSprite = SPRITE_PERCHED_BASE;
        customFrameIdx = 15;
    } else {
        switch (state) {
            case AnimState::Idle: {
                uint64_t cycle = tick / 240;
                uint64_t subTick = tick % 240;
                uint32_t blinkSeed = (uint32_t)((cycle * 2654435761u) ^ 0x5bd1e995u);
                uint32_t blinkStart = 70 + (blinkSeed % 120);
                uint32_t lookStart = 15 + ((blinkSeed >> 8) % 35);

                if (subTick >= blinkStart && subTick < blinkStart + 4) {
                    baseSprite = SPRITE_IDLE_BLINK;
                    customFrameIdx = 1;
                } else if ((blinkSeed % 4 == 0) && subTick >= blinkStart + 8 && subTick < blinkStart + 12) {
                    baseSprite = SPRITE_IDLE_BLINK; // cute double-blink!
                    customFrameIdx = 1;
                } else if (subTick >= lookStart && subTick < lookStart + 24) {
                    baseSprite = SPRITE_IDLE_LOOK;
                    customFrameIdx = 2;
                } else {
                    baseSprite = SPRITE_IDLE_BASE;
                    customFrameIdx = 0;
                }
                break;
            }
            case AnimState::Sit: {
                uint64_t cycle = tick / 260;
                uint64_t subTick = tick % 260;
                uint32_t blinkSeed = (uint32_t)((cycle * 2654435761u) ^ 0x76421319u);
                uint32_t blinkStart = 80 + (blinkSeed % 110);
                if (subTick >= blinkStart && subTick < blinkStart + 4) {
                    baseSprite = SPRITE_IDLE_BLINK;
                    customFrameIdx = 1;
                } else {
                    baseSprite = SPRITE_SIT_BASE;
                    customFrameIdx = 16;
                }
                break;
            }
            case AnimState::Walk:
            case AnimState::ApproachingWindow: {
                int walkDiv = std::max(2, (int)std::round(6.0f / std::max(0.2f, speedMultiplier)));
                int step = (int)((tick / walkDiv) % 4);
                customFrameIdx = 3 + step;
                switch (step) {
                    case 0: baseSprite = SPRITE_WALK_1; break;
                    case 1: baseSprite = SPRITE_WALK_2; break;
                    case 2: baseSprite = SPRITE_WALK_3; break;
                    case 3: default: baseSprite = SPRITE_WALK_4; break;
                }
                break;
            }
            case AnimState::Run: {
                int runDiv = std::max(2, (int)std::round(4.0f / std::max(0.2f, speedMultiplier)));
                int rstep = (int)((tick / runDiv) % 4);
                customFrameIdx = 7 + rstep;
                switch (rstep) {
                    case 0: baseSprite = SPRITE_RUN_1; break;
                    case 1: baseSprite = SPRITE_RUN_2; break;
                    case 2: baseSprite = SPRITE_RUN_3; break;
                    case 3: default: baseSprite = SPRITE_RUN_4; break;
                }
                break;
            }
            case AnimState::Jump: {
                if (isGrounded) {
                    baseSprite = SPRITE_JUMP_CROUCH;
                    customFrameIdx = 11;
                } else if (vy < 0.5f) {
                    baseSprite = SPRITE_JUMP_LEAP;
                    customFrameIdx = 12;
                } else {
                    baseSprite = SPRITE_JUMP_FALL;
                    customFrameIdx = 13;
                }
                break;
            }
            case AnimState::Falling:
            case AnimState::ReturnToDesktop: {
                baseSprite = SPRITE_JUMP_FALL;
                customFrameIdx = 13;
                break;
            }
            case AnimState::Land: {
                baseSprite = SPRITE_JUMP_LAND;
                customFrameIdx = 14;
                break;
            }
            case AnimState::Sleep: {
                baseSprite = SPRITE_SLEEP_BASE;
                customFrameIdx = 17;
                break;
            }
            case AnimState::Wake: {
                baseSprite = SPRITE_WAKE_BASE;
                customFrameIdx = 18;
                break;
            }
            case AnimState::Scratch: {
                int sstep = (int)((tick / 5) % 3);
                customFrameIdx = 19 + sstep;
                switch (sstep) {
                    case 0: baseSprite = SPRITE_SCRATCH_1; break;
                    case 1: baseSprite = SPRITE_SCRATCH_2; break;
                    case 2: default: baseSprite = SPRITE_SCRATCH_3; break;
                }
                break;
            }
            case AnimState::Groom: {
                int gstep = (int)((tick / 8) % 4);
                customFrameIdx = 22 + gstep;
                switch (gstep) {
                    case 0: baseSprite = SPRITE_GROOM_1; break;
                    case 1: baseSprite = SPRITE_GROOM_2; break;
                    case 2: baseSprite = SPRITE_GROOM_3; break;
                    case 3: default: baseSprite = SPRITE_GROOM_4; break;
                }
                break;
            }
            case AnimState::Play: {
                int pstep = (int)((tick / 8) % 2);
                customFrameIdx = 26 + pstep;
                baseSprite = (pstep == 0) ? SPRITE_PLAY_1 : SPRITE_PLAY_2;
                break;
            }
            case AnimState::Climbing: {
                int cstep = (int)((tick / 6) % 2);
                customFrameIdx = 29 + cstep;
                baseSprite = (cstep == 0) ? SPRITE_CLIMB_1 : SPRITE_CLIMB_2;
                break;
            }
            case AnimState::Petting: {
                baseSprite = SPRITE_PET_BASE;
                customFrameIdx = 31;
                break;
            }
            case AnimState::Dragged: {
                baseSprite = SPRITE_DRAGGED_BASE;
                customFrameIdx = 28;
                break;
            }
            default: {
                baseSprite = SPRITE_IDLE_BASE;
                customFrameIdx = 0;
                break;
            }
        }
    }

    // 2. Copy base sprite (or custom PNG skin frame) into 48x36 tempCat buffer
    std::vector<uint32_t> tempCat(SPRITE_WIDTH * BASE_SPRITE_HEIGHT, 0);
    bool usedCustomSkin = false;
    if (customSkinPixels != nullptr && customSkinWidth >= SPRITE_WIDTH && customSkinHeight >= BASE_SPRITE_HEIGHT) {
        int cols = customSkinWidth / SPRITE_WIDTH;
        int frameH = (customSkinHeight >= SPRITE_HEIGHT && customSkinHeight % SPRITE_HEIGHT == 0) ? SPRITE_HEIGHT : BASE_SPRITE_HEIGHT;
        int rows = customSkinHeight / frameH;
        int totalFrames = std::max(1, cols * rows);
        int fIdx = customFrameIdx % totalFrames;
        int srcCol = fIdx % cols;
        int srcRow = fIdx / cols;
        int srcOriginX = srcCol * SPRITE_WIDTH;
        // If frame is 48x64, read bottom 36 rows where the cat body stands
        int srcOriginY = srcRow * frameH + (frameH - BASE_SPRITE_HEIGHT);

        if (srcOriginX + SPRITE_WIDTH <= customSkinWidth && srcOriginY + BASE_SPRITE_HEIGHT <= customSkinHeight) {
            for (int y = 0; y < BASE_SPRITE_HEIGHT; ++y) {
                std::memcpy(
                    &tempCat[y * SPRITE_WIDTH],
                    &customSkinPixels[(srcOriginY + y) * customSkinWidth + srcOriginX],
                    SPRITE_WIDTH * sizeof(uint32_t)
                );
            }
            usedCustomSkin = true;
        }
    }

    if (!usedCustomSkin) {
        std::memcpy(tempCat.data(), baseSprite, SPRITE_WIDTH * BASE_SPRITE_HEIGHT * sizeof(uint32_t));
    }

    // 3. Exact palette breed remapping for non-Classic breeds (preserves white muzzle/paws & pink ears!)
    if (!usedCustomSkin && breed != CatBreed::ClassicCato) {
        for (size_t i = 0; i < tempCat.size(); ++i) {
            uint32_t pix = tempCat[i];
            if ((pix >> 24) == 0) continue;

            if (pix == 0xFF94A3B8u) {
                tempCat[i] = toPixel(p.fur_main);
            } else if (pix == 0xFF475569u) {
                tempCat[i] = toPixel(p.fur_dark);
            } else if (pix == 0xFFCBD5E1u) {
                tempCat[i] = toPixel(p.fur_light);
            } else if (pix == 0xFFFFFFFFu) {
                tempCat[i] = toPixel(p.white);
            } else if (pix == 0xFFFFA8BAu) {
                tempCat[i] = toPixel(p.pink);
            } else if (pix == 0xFF38BDF8u) {
                tempCat[i] = toPixel(p.eye_iris);
            } else if (pix == 0xFF0F172Au) {
                tempCat[i] = toPixel(p.eye_pupil);
            } else if (pix == 0xFF1A202Cu) {
                tempCat[i] = toPixel(p.outline);
            }
        }
    }

    // 3b. Subtle cursor-tracking pupil gaze when awake and using built-in sprites
    if (!usedCustomSkin && state != AnimState::Sleep && state != AnimState::Petting &&
        (std::abs(lookDx) > 0.35f || std::abs(lookDy) > 0.35f)) {
        uint32_t irisPix = toPixel(p.eye_iris);
        uint32_t pupilPix = toPixel(p.eye_pupil);
        int shiftX = (lookDx > 0.35f) ? 1 : ((lookDx < -0.35f) ? -1 : 0);
        if (isFlipped) shiftX = -shiftX; // Applied before horizontal flip
        int shiftY = (lookDy > 0.55f) ? 1 : ((lookDy < -0.55f) ? -1 : 0);

        std::vector<std::pair<int, int>> pupils;
        for (int y = 6; y < 22; ++y) {
            for (int x = 16; x < 36; ++x) {
                if (tempCat[y * SPRITE_WIDTH + x] == pupilPix) {
                    pupils.push_back({x, y});
                }
            }
        }
        for (const auto& [px, py] : pupils) {
            int nx = px + shiftX;
            int ny = py + shiftY;
            if (nx >= 0 && nx < SPRITE_WIDTH && ny >= 0 && ny < BASE_SPRITE_HEIGHT &&
                tempCat[ny * SPRITE_WIDTH + nx] == irisPix) {
                tempCat[py * SPRITE_WIDTH + px] = irisPix;
                tempCat[ny * SPRITE_WIDTH + nx] = pupilPix;
            }
        }
    }

    // 4. Subtle Organic Micro-Animations
    if (state == AnimState::Sleep) {
        // Subtle rhythmic breathing of sleeping cat
        bool inhale = ((tick % 160) < 80);
        if (inhale) {
            for (int y = 17; y <= 21; ++y) {
                for (int x = 17; x <= 33; ++x) {
                    uint32_t px = tempCat[y * SPRITE_WIDTH + x];
                    if (px != 0) {
                        tempCat[(y - 1) * SPRITE_WIDTH + x] = px;
                    }
                }
            }
        }
    } else if (state == AnimState::Idle) {
        // Subtle standing breathing
        bool inhale = ((tick % 150) < 75);
        if (inhale) {
            for (int y = 20; y <= 24; ++y) {
                for (int x = 24; x <= 31; ++x) {
                    uint32_t px = tempCat[y * SPRITE_WIDTH + x];
                    if (px != 0) {
                        tempCat[(y - 1) * SPRITE_WIDTH + x] = px;
                    }
                }
            }
        }
    }

    // 5. Flip cat body horizontally if facing Left
    if (isFlipped) {
        for (int y = 0; y < BASE_SPRITE_HEIGHT; ++y) {
            for (int x = 0; x < SPRITE_WIDTH / 2; ++x) {
                std::swap(tempCat[y * SPRITE_WIDTH + x], tempCat[y * SPRITE_WIDTH + (SPRITE_WIDTH - 1 - x)]);
            }
        }
    }

    // 5b. Detect top of cat head BEFORE drawing emotion particles so hats never anchor onto particles
    int headRow = 6;
    {
        bool foundHead = false;
        int scanLeft = isFlipped ? 12 : 17;
        int scanRight = isFlipped ? 30 : 35;
        for (int y = 0; y < 24 && !foundHead; ++y) {
            for (int x = scanLeft; x <= scanRight; ++x) {
                if ((tempCat[y * SPRITE_WIDTH + x] >> 24) > 0) {
                    headRow = y;
                    foundHead = true;
                    break;
                }
            }
        }
    }

    // 6. Dynamic Overlay Props AFTER flipping (consistent orientation)
    int noteX = isFlipped ? 14 : 34;

    if (emotion == 1) { // CatEmotion::Happy
        int heartDy = -((int)((tick / 6) % 8));
        ColorRGBA heartCol = {244, 63, 94, 255};
        drawHeart(tempCat, noteX, 10 + heartDy, heartCol);
    } else if (emotion == 2) { // CatEmotion::Curious
        drawQuestion(tempCat, noteX, 8, {56, 189, 248, 255});
    } else if (emotion == 3) { // CatEmotion::Excited
        drawSparkle(tempCat, noteX, 8, {250, 204, 21, 255});
    } else if (emotion == 4) { // CatEmotion::Sleepy
        int zPhase = (int)((tick / 24) % 3);
        ColorRGBA zCol = {168, 85, 247, 255}; // violet Zzz
        if (zPhase == 0) {
            setPixel(tempCat, noteX, 12, zCol);
            setPixel(tempCat, noteX + 1, 11, zCol);
        } else if (zPhase == 1) {
            fillRect(tempCat, noteX + 2, 8, 3, 1, zCol);
            setPixel(tempCat, noteX + 3, 7, zCol);
            fillRect(tempCat, noteX + 2, 6, 3, 1, zCol);
        } else {
            fillRect(tempCat, noteX + 4, 4, 4, 1, zCol);
            setPixel(tempCat, noteX + 5, 3, zCol);
            fillRect(tempCat, noteX + 4, 2, 4, 1, zCol);
        }
    } else if (emotion == 5) { // CatEmotion::Annoyed
        drawAnger(tempCat, noteX, 8, {239, 68, 68, 255});
    } else if (emotion == 6) { // CatEmotion::Surprised
        drawExclamation(tempCat, noteX, 8, {249, 115, 22, 255});
    } else if ((state == AnimState::Idle || state == AnimState::Wake) && !isPerchedOnWindow) {
        int noteDy = -((int)((tick / 8) % 10));
        ColorRGBA noteCol = {217, 70, 239, 255}; // magenta musical note
        drawNote(tempCat, noteX, 10 + noteDy, noteCol);
    } else if (state == AnimState::Sit && !isPerchedOnWindow) {
        int heartDy = -((int)((tick / 8) % 12));
        ColorRGBA heartCol = {244, 63, 94, 255}; // rose red heart
        drawHeart(tempCat, noteX, 12 + heartDy, heartCol);
    } else if (state == AnimState::Sleep) {
        int zPhase = (int)((tick / 24) % 3);
        ColorRGBA zCol = {168, 85, 247, 255}; // violet Zzz
        if (zPhase == 0) {
            setPixel(tempCat, noteX, 12, zCol);
            setPixel(tempCat, noteX + 1, 11, zCol);
        } else if (zPhase == 1) {
            fillRect(tempCat, noteX + 2, 8, 3, 1, zCol);
            setPixel(tempCat, noteX + 3, 7, zCol);
            fillRect(tempCat, noteX + 2, 6, 3, 1, zCol);
        } else {
            fillRect(tempCat, noteX + 4, 4, 4, 1, zCol);
            setPixel(tempCat, noteX + 5, 3, zCol);
            fillRect(tempCat, noteX + 4, 2, 4, 1, zCol);
        }
    } else if (state == AnimState::Run) {
        ColorRGBA streakCol = {226, 232, 240, 180};
        int sX = isFlipped ? 34 : 5;
        fillRect(tempCat, sX, 16, 6, 1, streakCol);
        fillRect(tempCat, sX + (isFlipped ? -2 : 2), 20, 5, 1, streakCol);
        fillRect(tempCat, sX, 24, 7, 1, streakCol);
    } else if (state == AnimState::Petting) {
        int heartDy = -((int)((tick / 6) % 8));
        ColorRGBA heartCol = {244, 63, 94, 255};
        drawHeart(tempCat, noteX, 10 + heartDy, heartCol);
    }

    // 7. Paw anchor / floor offset to eliminate taskbar gap
    int maxRow = -1;
    for (int y = BASE_SPRITE_HEIGHT - 1; y >= 0; --y) {
        for (int x = 0; x < SPRITE_WIDTH; ++x) {
            if ((tempCat[y * SPRITE_WIDTH + x] >> 24) > 0) {
                maxRow = y;
                break;
            }
        }
        if (maxRow != -1) break;
    }
    if (maxRow == -1) maxRow = 33;

    int offsetY = (SPRITE_HEIGHT - 1) - maxRow; // Align lowest visible pixels to row 63!
    if (state == AnimState::Jump || state == AnimState::Falling) {
        offsetY = SPRITE_HEIGHT - BASE_SPRITE_HEIGHT; // 28
    } else if (state == AnimState::ParachuteJump) {
        if (parachutePhase == 3 || parachutePhase == 4) { // Deploying or Gliding
            offsetY = 32; // Suspended under parachute canopy
        }
    }

    buffer.assign(SPRITE_WIDTH * SPRITE_HEIGHT, 0);
    for (int y = 0; y < BASE_SPRITE_HEIGHT; ++y) {
        int dy = y + offsetY;
        if (dy >= 0 && dy < SPRITE_HEIGHT) {
            for (int x = 0; x < SPRITE_WIDTH; ++x) {
                uint32_t px = tempCat[y * SPRITE_WIDTH + x];
                if ((px >> 24) > 0) {
                    buffer[dy * SPRITE_WIDTH + x] = px;
                }
            }
        }
    }

    // 8. Overlay parachute if active
    if (state == AnimState::ParachuteJump) {
        drawParachute(buffer, tick, parachutePhase, p);
    }

    // 8b. Overlay custom wearable accessory (Hats, Glasses, Bowtie, Crown)
    if (accessory != CatAccessory::None) {
        int anchorX = isFlipped ? 20 : 27;
        int anchorY = offsetY + headRow;
        drawAccessory(buffer, accessory, tick, state, dir, anchorX, anchorY);
    }

    // 9. Nocturnal ambiance tint (preserves premultiplied alpha invariant: R,G,B <= A)
    if (applyNight) {
        for (size_t i = 0; i < buffer.size(); ++i) {
            uint32_t pix = buffer[i];
            uint32_t a = (pix >> 24) & 0xFF;
            if (a == 0) continue;
            uint32_t r = (pix >> 16) & 0xFF;
            uint32_t g = (pix >> 8) & 0xFF;
            uint32_t b = pix & 0xFF;
            r = (r * 220) / 255;
            g = (g * 235) / 255;
            b = (std::min)(a, (b * 260) / 255);
            buffer[i] = (a << 24) | (r << 16) | (g << 8) | b;
        }
    }
}

} // namespace cato
