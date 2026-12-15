#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace cato {

enum class BreakState {
    CountingDown,
    Prompting,
    ActiveBreak,
    Paused
};

class EyeBreakManager {
public:
    EyeBreakManager(bool enabled = true, unsigned int intervalSecs = 1200, unsigned int durationSecs = 20);

    bool tickSecond(); // Returns true if speech bubble should be shown
    void triggerBreak();
    void startActiveBreak();
    void postponeBreak(unsigned int seconds = 300);
    void dismissBreak();
    void pause();
    void resume();
    void setEnabled(bool en);
    void setIntervalAndDuration(unsigned int intervalSecs, unsigned int durationSecs);
    void setSoundEnabled(bool en) { m_soundEnabled = en; }
    bool isSoundEnabled() const { return m_soundEnabled; }

    std::string getStatusText() const;

    bool isEnabled() const { return m_enabled; }
    BreakState getState() const { return m_state; }
    unsigned int getRemainingSeconds() const { return m_countdownRemaining; }
    unsigned int getActiveRemaining() const { return m_activeRemaining; }

    static const int BUBBLE_WIDTH = 240;
    static const int BUBBLE_HEIGHT = 124;

    static void renderBubble(
        std::vector<uint32_t>& buffer,
        unsigned int remainingSeconds,
        BreakState state,
        int activeRemaining,
        int totalDuration
    );

    static bool handleBubbleClick(int localX, int localY, EyeBreakManager& mgr);

    unsigned int m_totalInterval;
    unsigned int m_totalDuration;

private:
    bool m_enabled;
    bool m_soundEnabled;
    BreakState m_state;
    unsigned int m_countdownRemaining;
    unsigned int m_activeRemaining;
};

} // namespace cato
