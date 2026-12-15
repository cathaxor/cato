#pragma once
#include <string>
#include <cstdint>
#include "cat_graphics.h"

namespace cato {

enum class CatEmotion {
    Relaxed = 0, // Baseline peaceful state
    Happy,       // Petting, yarn play, treats (purring, hearts)
    Curious,     // Cursor nearby, new window detected, toy spotted
    Excited,     // Chasing cursor, pouncing toy, running
    Sleepy,      // Long inactivity, late night hours
    Annoyed,     // Squeezed, rapid dragging
    Surprised    // Sudden window move, parachute leap
};

struct EmotionState {
    CatEmotion emotion = CatEmotion::Relaxed;
    float intensity = 1.0f;     // 0.0f to 1.0f
    int remainingTicks = 0;     // Ticks remaining before decay
    int cooldownTicks = 0;      // Cooldown to prevent frantic jitter
};

class EmotionController {
public:
    EmotionController();

    void update(uint64_t tick, bool isHovered, bool isDragged, float cursorDist, bool isNight, AnimState animState);
    void triggerEmotion(CatEmotion emotion, int durationTicks = 180, float intensity = 1.0f, bool force = false);

    CatEmotion getEmotion() const { return m_state.emotion; }
    float getIntensity() const { return m_state.intensity; }
    int getRemainingTicks() const { return m_state.remainingTicks; }

    std::wstring getEmotionName() const;
    std::wstring getEmotionEmoji() const;
    std::wstring getEmotionParticle() const;

    void setEmotionsEnabled(bool en) { m_enabled = en; }
    bool isEmotionsEnabled() const { return m_enabled; }

    void setAutoEmotionsEnabled(bool en) { m_autoEmotionsEnabled = en; }
    bool isAutoEmotionsEnabled() const { return m_autoEmotionsEnabled; }

    void setEmotionIntensity(int intensity) { m_emotionIntensity = (intensity >= 0 && intensity <= 2) ? intensity : 1; }
    int getEmotionIntensity() const { return m_emotionIntensity; }

    void setEmotionDurationSecs(int secs) { m_emotionDurationSecs = (secs >= 1 && secs <= 30) ? secs : 3; }
    int getEmotionDurationSecs() const { return m_emotionDurationSecs; }

    void setManualEmotion(int manualEmo) { m_manualEmotion = (manualEmo >= 0 && manualEmo <= 7) ? manualEmo : 0; }
    int getManualEmotion() const { return m_manualEmotion; }

    void setBaselineEmotion(CatEmotion emo) { m_baselineEmotion = emo; }
    CatEmotion getBaselineEmotion() const { return m_baselineEmotion; }

private:
    EmotionState m_state;
    bool m_enabled = true;
    bool m_autoEmotionsEnabled = true;
    int m_emotionIntensity = 1;
    int m_emotionDurationSecs = 3;
    int m_manualEmotion = 0;
    CatEmotion m_baselineEmotion = CatEmotion::Relaxed;
    int m_dragAnnoyanceCounter = 0;
};

} // namespace cato
