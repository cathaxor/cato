#include "eye_break.h"
#include "sound_system.h"
#include <iomanip>
#include <sstream>
#include <algorithm>
#include <cstring>
#include <cctype>
#include <windows.h>

namespace cato {

EyeBreakManager::EyeBreakManager(bool enabled, unsigned int intervalSecs, unsigned int durationSecs)
    : m_enabled(enabled), m_soundEnabled(true), m_state(BreakState::CountingDown),
      m_totalInterval(std::max(10u, intervalSecs)), m_totalDuration(std::max(3u, durationSecs)),
      m_countdownRemaining(std::max(10u, intervalSecs)), m_activeRemaining(std::max(3u, durationSecs)) {}

bool EyeBreakManager::tickSecond() {
    if (m_state == BreakState::Prompting) {
        return true; // Keep reminder prompt visible until user clicks Take Break or Later
    }

    if (m_state == BreakState::ActiveBreak) {
        if (m_activeRemaining > 0) {
            m_activeRemaining--;
        }
        if (m_activeRemaining == 0) {
            m_state = BreakState::CountingDown;
            m_countdownRemaining = m_totalInterval;
            return false;
        }
        return true;
    }

    if (!m_enabled || m_state == BreakState::Paused) return false;

    if (m_state == BreakState::CountingDown) {
        if (m_countdownRemaining > 0) {
            m_countdownRemaining--;
        }
        if (m_countdownRemaining == 0) {
            m_state = BreakState::Prompting;
            m_activeRemaining = m_totalDuration;
            if (m_soundEnabled) SoundSystem::playReminderChime();
            return true;
        }
        return false;
    }
    return false;
}

void EyeBreakManager::triggerBreak() {
    m_state = BreakState::Prompting;
    m_activeRemaining = m_totalDuration;
    if (m_soundEnabled) SoundSystem::playReminderChime();
}

void EyeBreakManager::startActiveBreak() {
    m_state = BreakState::ActiveBreak;
    m_activeRemaining = m_totalDuration;
    if (m_soundEnabled) SoundSystem::playReminderChime();
}

void EyeBreakManager::postponeBreak(unsigned int seconds) {
    m_state = BreakState::CountingDown;
    m_countdownRemaining = std::max(10u, seconds);
}

void EyeBreakManager::dismissBreak() {
    m_state = BreakState::CountingDown;
    m_countdownRemaining = m_totalInterval;
}

void EyeBreakManager::pause() {
    m_state = BreakState::Paused;
}

void EyeBreakManager::resume() {
    m_state = BreakState::CountingDown;
}

void EyeBreakManager::setEnabled(bool en) {
    m_enabled = en;
    if (!en) {
        m_state = BreakState::CountingDown;
        m_countdownRemaining = m_totalInterval;
    }
}

void EyeBreakManager::setIntervalAndDuration(unsigned int intervalSecs, unsigned int durationSecs) {
    m_totalInterval = std::max(10u, intervalSecs);
    m_totalDuration = std::max(3u, durationSecs);
    if (m_state == BreakState::CountingDown) {
        if (m_countdownRemaining > m_totalInterval || m_countdownRemaining == 0) {
            m_countdownRemaining = m_totalInterval;
        }
    } else if (m_state == BreakState::ActiveBreak || m_state == BreakState::Prompting) {
        if (m_activeRemaining > m_totalDuration) {
            m_activeRemaining = m_totalDuration;
        }
    }
}

std::string EyeBreakManager::getStatusText() const {
    if (!m_enabled) return "Breaks: Off";
    if (m_state == BreakState::Paused) return "Breaks: Paused";

    if (m_state == BreakState::Prompting) {
        return "Time for an Eye Break!";
    }
    if (m_state == BreakState::ActiveBreak) {
        return "Rest Eyes Now! (" + std::to_string(m_activeRemaining) + "s)";
    }

    unsigned int mins = m_countdownRemaining / 60;
    unsigned int secs = m_countdownRemaining % 60;
    std::ostringstream ss;
    ss << "Next Break: " << mins << ":" << std::setfill('0') << std::setw(2) << secs;
    return ss.str();
}

static void drawPixel(std::vector<uint32_t>& buf, int x, int y, uint32_t col) {
    if (x < 0 || x >= EyeBreakManager::BUBBLE_WIDTH || y < 0 || y >= EyeBreakManager::BUBBLE_HEIGHT) return;
    buf[y * EyeBreakManager::BUBBLE_WIDTH + x] = col;
}

static void fillRectCol(std::vector<uint32_t>& buf, int x, int y, int w, int h, uint32_t col) {
    for (int dy = 0; dy < h; ++dy) {
        for (int dx = 0; dx < w; ++dx) {
            drawPixel(buf, x + dx, y + dy, col);
        }
    }
}

// Crisp 4x5 uppercase/digit/punctuation pixel font (full 4-bit row width: bits 3..0)
static const uint8_t* getGlyph4x5(char ch) {
    static const uint8_t G_SPACE[5] = { 0x0, 0x0, 0x0, 0x0, 0x0 };
    static const uint8_t G_DIGITS[10][5] = {
        { 0x6, 0x9, 0x9, 0x9, 0x6 }, // 0
        { 0x2, 0x6, 0x2, 0x2, 0x7 }, // 1
        { 0xE, 0x1, 0x6, 0x8, 0xF }, // 2
        { 0xE, 0x1, 0x6, 0x1, 0xE }, // 3
        { 0x9, 0x9, 0xF, 0x1, 0x1 }, // 4
        { 0xF, 0x8, 0xE, 0x1, 0xE }, // 5
        { 0x6, 0x8, 0xE, 0x9, 0x6 }, // 6
        { 0xF, 0x1, 0x2, 0x4, 0x4 }, // 7
        { 0x6, 0x9, 0x6, 0x9, 0x6 }, // 8
        { 0x6, 0x9, 0x7, 0x1, 0x6 }  // 9
    };
    static const uint8_t G_ALPHA[26][5] = {
        { 0x6, 0x9, 0xF, 0x9, 0x9 }, // A
        { 0xE, 0x9, 0xE, 0x9, 0xE }, // B
        { 0x7, 0x8, 0x8, 0x8, 0x7 }, // C
        { 0xE, 0x9, 0x9, 0x9, 0xE }, // D
        { 0xF, 0x8, 0xE, 0x8, 0xF }, // E
        { 0xF, 0x8, 0xE, 0x8, 0x8 }, // F
        { 0x7, 0x8, 0xB, 0x9, 0x7 }, // G
        { 0x9, 0x9, 0xF, 0x9, 0x9 }, // H
        { 0xE, 0x4, 0x4, 0x4, 0xE }, // I
        { 0x7, 0x2, 0x2, 0xA, 0x4 }, // J
        { 0x9, 0xA, 0xC, 0xA, 0x9 }, // K
        { 0x8, 0x8, 0x8, 0x8, 0xF }, // L
        { 0x9, 0xF, 0xF, 0x9, 0x9 }, // M
        { 0x9, 0xD, 0xB, 0x9, 0x9 }, // N
        { 0x6, 0x9, 0x9, 0x9, 0x6 }, // O
        { 0xE, 0x9, 0xE, 0x8, 0x8 }, // P
        { 0x6, 0x9, 0x9, 0xB, 0x7 }, // Q
        { 0xE, 0x9, 0xE, 0xA, 0x9 }, // R
        { 0x7, 0x8, 0x6, 0x1, 0xE }, // S
        { 0xE, 0x4, 0x4, 0x4, 0x4 }, // T
        { 0x9, 0x9, 0x9, 0x9, 0x6 }, // U
        { 0x9, 0x9, 0x9, 0x6, 0x6 }, // V
        { 0x9, 0x9, 0xF, 0xF, 0x9 }, // W
        { 0x9, 0x6, 0x6, 0x9, 0x9 }, // X
        { 0x9, 0x9, 0x6, 0x2, 0x2 }, // Y
        { 0xF, 0x2, 0x4, 0x8, 0xF }  // Z
    };
    static const uint8_t G_BANG[5]  = { 0x4, 0x4, 0x4, 0x0, 0x4 };
    static const uint8_t G_COLON[5] = { 0x0, 0x4, 0x0, 0x4, 0x0 };
    static const uint8_t G_DOT[5]   = { 0x0, 0x0, 0x0, 0x0, 0x4 };
    static const uint8_t G_DASH[5]  = { 0x0, 0x0, 0xE, 0x0, 0x0 };

    if (ch >= '0' && ch <= '9') return G_DIGITS[ch - '0'];
    char up = (char)std::toupper((unsigned char)ch);
    if (up >= 'A' && up <= 'Z') return G_ALPHA[up - 'A'];
    if (ch == '!') return G_BANG;
    if (ch == ':') return G_COLON;
    if (ch == '.') return G_DOT;
    if (ch == '-') return G_DASH;
    return G_SPACE;
}

static void drawChar4x5(std::vector<uint32_t>& buf, int x, int y, char c, uint32_t col) {
    const uint8_t* rows = getGlyph4x5(c);
    for (int r = 0; r < 5; ++r) {
        for (int b = 0; b < 4; ++b) {
            if (rows[r] & (1 << (3 - b))) {
                drawPixel(buf, x + b, y + r, col);
            }
        }
    }
}

static void drawString4x5(std::vector<uint32_t>& buf, int x, int y, const std::string& str, uint32_t col) {
    int cx = x;
    for (char c : str) {
        drawChar4x5(buf, cx, y, c, col);
        cx += (c == ' ') ? 3 : 5;
    }
}

static int measureString4x5(const std::string& str) {
    int w = 0;
    for (char c : str) w += (c == ' ') ? 3 : 5;
    return (w > 0) ? (w - 1) : 0;
}

void EyeBreakManager::renderBubble(
    std::vector<uint32_t>& buffer,
    unsigned int,
    BreakState state,
    int activeRemaining,
    int totalDuration
) {
    buffer.assign(BUBBLE_WIDTH * BUBBLE_HEIGHT, 0);

    // Deep navy slate card background (premultiplied ARGB: A=245, R=14, G=22, B=40)
    uint32_t cardBg = 0xF50E1628;
    uint32_t borderCol = 0xFF334155;
    uint32_t whiteText = 0xFFF8FAFC;
    uint32_t subText = 0xFFCBD5E1;
    uint32_t heartCol = 0xFFF43F5E;
    uint32_t btnBlue = 0xFF2563EB;
    uint32_t btnDark = 0xFF1E293B;

    int bx = 4, by = 16, bw = BUBBLE_WIDTH - 8, bh = BUBBLE_HEIGHT - 22;

    // Card Body with rounded corners
    fillRectCol(buffer, bx + 3, by, bw - 6, bh, cardBg);
    fillRectCol(buffer, bx, by + 3, bw, bh - 6, cardBg);

    // Subtle rounded border
    fillRectCol(buffer, bx + 3, by, bw - 6, 1, borderCol);
    fillRectCol(buffer, bx + 3, by + bh - 1, bw - 6, 1, borderCol);
    fillRectCol(buffer, bx, by + 3, 1, bh - 6, borderCol);
    fillRectCol(buffer, bx + bw - 1, by + 3, 1, bh - 6, borderCol);

    // Cute Cato Cat Face Peeking Over Top-Right Corner
    int px = bx + bw - 42;
    int py = by - 12;
    uint32_t catGrey = 0xFF94A3B8;
    uint32_t catWhite = 0xFFFFFFFF;
    uint32_t catPink = 0xFFFFA8BA;
    uint32_t catBlack = 0xFF0F172A;

    fillRectCol(buffer, px + 4, py, 20, 14, 0xFF1A202C);
    fillRectCol(buffer, px + 5, py + 1, 18, 12, catGrey);
    fillRectCol(buffer, px + 8, py + 8, 12, 5, catWhite);

    fillRectCol(buffer, px + 4, py - 4, 4, 5, 0xFF1A202C);
    fillRectCol(buffer, px + 5, py - 3, 2, 3, catPink);
    fillRectCol(buffer, px + 19, py - 4, 4, 5, 0xFF1A202C);
    fillRectCol(buffer, px + 20, py - 3, 2, 3, catPink);

    fillRectCol(buffer, px + 8, py + 5, 3, 3, catBlack);
    fillRectCol(buffer, px + 16, py + 5, 3, 3, catBlack);
    drawPixel(buffer, px + 8, py + 5, catWhite);
    drawPixel(buffer, px + 16, py + 5, catWhite);
    drawPixel(buffer, px + 13, py + 8, catPink);
    fillRectCol(buffer, px + 6, py + 12, 4, 3, catWhite);
    fillRectCol(buffer, px + 17, py + 12, 4, 3, catWhite);

    // Speech bubble tail pointing down to desktop cat
    fillRectCol(buffer, 36, by + bh, 6, 2, cardBg);
    fillRectCol(buffer, 38, by + bh + 2, 4, 2, cardBg);
    fillRectCol(buffer, 40, by + bh + 4, 2, 2, cardBg);

    // Title text: "TIME FOR A BREAK!" + heart
    drawString4x5(buffer, bx + 12, by + 10, "TIME FOR A BREAK!", whiteText);
    int heartX = bx + 12 + measureString4x5("TIME FOR A BREAK!") + 6;
    drawPixel(buffer, heartX + 1, by + 10, heartCol);
    drawPixel(buffer, heartX + 3, by + 10, heartCol);
    fillRectCol(buffer, heartX, by + 11, 5, 2, heartCol);
    drawPixel(buffer, heartX + 2, by + 13, heartCol);

    if (state == BreakState::ActiveBreak) {
        drawString4x5(buffer, bx + 12, by + 23, "REST YOUR EYES NOW", subText);
        drawString4x5(buffer, bx + 12, by + 32, "LOOK 20FT AWAY", 0xFF38BDF8);

        // Progress countdown bar
        int maxBarW = bw - 24;
        float frac = (totalDuration > 0) ? ((float)activeRemaining / (float)totalDuration) : 0.0f;
        int curBarW = std::clamp((int)(maxBarW * frac), 0, maxBarW);

        fillRectCol(buffer, bx + 12, by + 43, maxBarW, 10, 0xFF1E293B);
        fillRectCol(buffer, bx + 12, by + 43, curBarW, 10, 0xFF10B981);

        // Display remaining seconds / minutes digits clearly
        std::string secStr;
        if (activeRemaining >= 60) {
            int m = activeRemaining / 60;
            int s = activeRemaining % 60;
            secStr = (s == 0) ? (std::to_string(m) + "M") : (std::to_string(m) + "M " + std::to_string(s) + "S");
        } else {
            secStr = std::to_string(activeRemaining) + "S";
        }
        int tw = measureString4x5(secStr);
        drawString4x5(buffer, bx + 12 + (maxBarW - tw) / 2, by + 45, secStr, whiteText);

        // Single primary button: "DONE"
        int btnW = bw - 24;
        fillRectCol(buffer, bx + 12, by + 60, btnW, 24, btnBlue);
        fillRectCol(buffer, bx + 12, by + 60, btnW, 1, 0xFF60A5FA);
        int doneW = measureString4x5("DONE");
        drawString4x5(buffer, bx + 12 + (btnW - doneW) / 2, by + 70, "DONE", whiteText);
    } else {
        // Prompt state ("Later" + "Take Break")
        drawString4x5(buffer, bx + 12, by + 23, "LOOK 20 FEET AWAY", subText);
        std::string durLine = "FOR " + std::to_string(totalDuration) + " SECONDS.";
        drawString4x5(buffer, bx + 12, by + 33, durLine, 0xFF38BDF8);

        // Button 1: "LATER" (5 min postpone)
        int b1X = bx + 12;
        int b1Y = by + 54;
        int b1W = 92;
        int b1H = 26;
        fillRectCol(buffer, b1X, b1Y, b1W, b1H, btnDark);
        fillRectCol(buffer, b1X, b1Y, b1W, 1, 0xFF475569);
        int laterW = measureString4x5("LATER");
        drawString4x5(buffer, b1X + (b1W - laterW) / 2, b1Y + 11, "LATER", subText);

        // Button 2: "TAKE BREAK"
        int b2X = bx + 112;
        int b2Y = by + 54;
        int b2W = bw - 124;
        int b2H = 26;
        fillRectCol(buffer, b2X, b2Y, b2W, b2H, btnBlue);
        fillRectCol(buffer, b2X, b2Y, b2W, 1, 0xFF60A5FA);
        int takeW = measureString4x5("TAKE BREAK");
        drawString4x5(buffer, b2X + (b2W - takeW) / 2, b2Y + 11, "TAKE BREAK", whiteText);
    }
}

bool EyeBreakManager::handleBubbleClick(int localX, int localY, EyeBreakManager& mgr) {
    int bx = 4, by = 16, bw = BUBBLE_WIDTH - 8;

    if (mgr.getState() == BreakState::ActiveBreak) {
        int bX = bx + 12;
        int bY = by + 60;
        int bW = bw - 24;
        if (localX >= bX && localX <= bX + bW && localY >= bY && localY <= bY + 24) {
            mgr.dismissBreak();
            return true;
        }
    } else {
        int b1X = bx + 12;
        int b1Y = by + 54;
        if (localX >= b1X && localX <= b1X + 92 && localY >= b1Y && localY <= b1Y + 26) {
            mgr.postponeBreak(300); // 5 minutes later
            return true;
        }

        int b2X = bx + 112;
        int b2Y = by + 54;
        int b2W = bw - 124;
        if (localX >= b2X && localX <= b2X + b2W && localY >= b2Y && localY <= b2Y + 26) {
            mgr.startActiveBreak();
            return true;
        }
    }
    return false;
}

} // namespace cato
