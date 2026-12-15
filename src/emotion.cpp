#include "emotion.h"
#include <algorithm>
#include <cmath>

namespace cato {

EmotionController::EmotionController() {
    m_state.emotion = CatEmotion::Relaxed;
    m_state.intensity = 1.0f;
    m_state.remainingTicks = 0;
    m_state.cooldownTicks = 0;
    m_baselineEmotion = CatEmotion::Relaxed;
}

void EmotionController::update(uint64_t tick, bool isHovered, bool isDragged, float cursorDist, bool isNight, AnimState animState) {
    (void)tick;
    if (!m_enabled) {
        m_state.emotion = CatEmotion::Relaxed;
        return;
    }

    if (m_manualEmotion > 0) {
        static const CatEmotion manualList[] = {
            CatEmotion::Relaxed, CatEmotion::Happy, CatEmotion::Curious,
            CatEmotion::Sleepy, CatEmotion::Excited, CatEmotion::Annoyed,
            CatEmotion::Relaxed, CatEmotion::Surprised
        };
        m_state.emotion = manualList[m_manualEmotion];
        float mult = (m_emotionIntensity == 0) ? 0.5f : ((m_emotionIntensity == 2) ? 1.5f : 1.0f);
        m_state.intensity = std::clamp(1.0f * mult, 0.2f, 1.0f);
        m_state.remainingTicks = m_emotionDurationSecs * 60;
        return;
    }

    // Decrement timers
    if (m_state.cooldownTicks > 0) m_state.cooldownTicks--;
    if (m_state.remainingTicks > 0) {
        m_state.remainingTicks--;
    } else {
        // Natural decay to baseline emotion
        m_state.emotion = isNight ? CatEmotion::Sleepy : m_baselineEmotion;
        m_state.intensity = 0.5f;
    }

    if (!m_autoEmotionsEnabled) {
        return; // Automatic transitions disabled per user setting
    }

    int baseDuration = m_emotionDurationSecs * 60;

    // 1. Petting / Hover -> Happy
    if (isHovered && !isDragged) {
        triggerEmotion(CatEmotion::Happy, baseDuration, 1.0f, false);
        m_dragAnnoyanceCounter = 0;
        return;
    }

    // 2. Dragging -> Annoyed if dragged excessively
    if (isDragged) {
        m_dragAnnoyanceCounter++;
        if (m_dragAnnoyanceCounter > 120) {
            triggerEmotion(CatEmotion::Annoyed, (int)(baseDuration * 1.5f), 1.0f, true);
        }
        return;
    } else {
        if (m_dragAnnoyanceCounter > 0) m_dragAnnoyanceCounter--;
    }

    // 3. Movement state correlations
    if (animState == AnimState::Sleep) {
        triggerEmotion(CatEmotion::Sleepy, baseDuration, 0.8f, false);
    } else if (animState == AnimState::Play || animState == AnimState::Run) {
        triggerEmotion(CatEmotion::Excited, baseDuration, 0.9f, false);
    } else if (animState == AnimState::ParachuteJump) {
        triggerEmotion(CatEmotion::Surprised, baseDuration, 1.0f, false);
    }

    // 4. Cursor proximity -> Curious (if within 85 pixels and not sleeping)
    if (cursorDist < 85.0f && cursorDist > 0.0f && animState != AnimState::Sleep && animState != AnimState::Dragged) {
        if (m_state.emotion != CatEmotion::Happy && m_state.emotion != CatEmotion::Excited) {
            triggerEmotion(CatEmotion::Curious, (int)(baseDuration * 0.75f), 0.7f, false);
        }
    }
}

void EmotionController::triggerEmotion(CatEmotion emotion, int durationTicks, float intensity, bool force) {
    if (!m_enabled) return;

    float mult = (m_emotionIntensity == 0) ? 0.6f : ((m_emotionIntensity == 2) ? 1.4f : 1.0f);
    float finalIntensity = std::clamp(intensity * mult, 0.1f, 1.0f);
    int finalDuration = (int)std::round(durationTicks * (m_emotionDurationSecs / 3.0f));

    if (!force && m_state.cooldownTicks > 0 && m_state.emotion == emotion) {
        // Already experiencing this emotion, just refresh duration
        m_state.remainingTicks = std::max(m_state.remainingTicks, finalDuration);
        return;
    }

    if (!force && m_state.cooldownTicks > 0 && m_state.emotion != CatEmotion::Relaxed) {
        // Higher priority emotions can interrupt lower ones
        bool higherPriority = (emotion == CatEmotion::Surprised || emotion == CatEmotion::Happy || emotion == CatEmotion::Annoyed);
        if (!higherPriority) return;
    }

    m_state.emotion = emotion;
    m_state.intensity = finalIntensity;
    m_state.remainingTicks = finalDuration;
    m_state.cooldownTicks = 20; // 1/3 second grace period
}

std::wstring EmotionController::getEmotionName() const {
    switch (m_state.emotion) {
        case CatEmotion::Happy:     return L"Happy";
        case CatEmotion::Curious:   return L"Curious";
        case CatEmotion::Sleepy:    return L"Sleepy";
        case CatEmotion::Excited:   return L"Excited";
        case CatEmotion::Annoyed:   return L"Annoyed";
        case CatEmotion::Surprised: return L"Surprised";
        case CatEmotion::Relaxed:
        default:                    return L"Relaxed";
    }
}

std::wstring EmotionController::getEmotionEmoji() const {
    switch (m_state.emotion) {
        case CatEmotion::Happy:     return L"\U0001F638"; // Grinning cat with smiling eyes
        case CatEmotion::Curious:   return L"\U0001F63C"; // Cat with wry smile / curious
        case CatEmotion::Sleepy:    return L"\U0001F63E"; // Weary / sleepy cat
        case CatEmotion::Excited:   return L"\U0001F63B"; // Heart eyes / excited cat
        case CatEmotion::Annoyed:   return L"\U0001F63F"; // Pouting / annoyed cat
        case CatEmotion::Surprised: return L"\U0001F640"; // Weary / surprised cat
        case CatEmotion::Relaxed:
        default:                    return L"\U0001F63A"; // Smiling cat
    }
}

std::wstring EmotionController::getEmotionParticle() const {
    switch (m_state.emotion) {
        case CatEmotion::Happy:     return L"\u2665"; // Heart ♥
        case CatEmotion::Curious:   return L"?";
        case CatEmotion::Sleepy:    return L"Zzz";
        case CatEmotion::Excited:   return L"\u2728"; // Sparkles ✨
        case CatEmotion::Annoyed:   return L"\u2022\u2022";
        case CatEmotion::Surprised: return L"!";
        case CatEmotion::Relaxed:
        default:                    return L"";
    }
}

} // namespace cato
