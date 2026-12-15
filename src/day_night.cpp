#include "day_night.h"
#include <algorithm>

namespace cato {

DayNightController::DayNightController() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    m_currentHour = st.wHour;
    m_currentMinute = st.wMinute;
}

void DayNightController::update(uint64_t tick) {
    // Check system clock roughly every 300 ticks (~5 seconds at 60 FPS)
    if (tick - m_lastCheckTick >= 300 || m_lastCheckTick == 0) {
        m_lastCheckTick = tick;
        SYSTEMTIME st;
        GetLocalTime(&st);
        m_currentHour = st.wHour;
        m_currentMinute = st.wMinute;
    }
}

bool DayNightController::isNighttime() const {
    if (!m_enabled) return false;

    if (m_mode == DayNightMode::Normal) return false;
    if (m_mode == DayNightMode::Day) return false;
    if (m_mode == DayNightMode::Night) return true;

    // Automatic mode: check local time against schedule
    if (m_nightStartHour > m_dayStartHour) {
        return (m_currentHour >= m_nightStartHour || m_currentHour < m_dayStartHour);
    } else {
        return (m_currentHour >= m_nightStartHour && m_currentHour < m_dayStartHour);
    }
}

DiurnalPhase DayNightController::getCurrentPhase() const {
    if (!m_enabled || m_mode == DayNightMode::Normal) return DiurnalPhase::Day;
    if (m_mode == DayNightMode::Day) return DiurnalPhase::Day;
    if (m_mode == DayNightMode::Night) return DiurnalPhase::Night;

    if (isNighttime()) return DiurnalPhase::Night;

    // Check transition hour
    if (m_currentHour == m_dayStartHour) return DiurnalPhase::Sunrise;
    int sunsetHour = (m_nightStartHour + 23) % 24;
    if (m_currentHour == sunsetHour) return DiurnalPhase::Sunset;

    return DiurnalPhase::Day;
}

std::wstring DayNightController::getPhaseName() const {
    if (!m_enabled || m_mode == DayNightMode::Normal) return L"Normal";
    switch (getCurrentPhase()) {
        case DiurnalPhase::Sunrise: return L"Sunrise";
        case DiurnalPhase::Day: return L"Day";
        case DiurnalPhase::Sunset: return L"Sunset";
        case DiurnalPhase::Night: return L"Night";
    }
    return L"Day";
}

float DayNightController::getBrightnessMultiplier() const {
    if (!m_enabled || !m_nightVisualEffects) return 1.0f;
    if (m_mode == DayNightMode::Normal) return 1.0f;

    DiurnalPhase phase = getCurrentPhase();
    if (phase == DiurnalPhase::Night) return 0.88f; // Gentle, pleasant ambient reduction
    if (phase == DiurnalPhase::Sunset || phase == DiurnalPhase::Sunrise) return 0.94f;
    return 1.0f;
}

uint32_t DayNightController::applyNightTint(uint32_t bgraColor) const {
    if (!m_enabled || !m_nightVisualEffects) return bgraColor;
    if (!isNighttime()) return bgraColor;

    uint32_t a = (bgraColor >> 24) & 0xFF;
    if (a == 0) return 0;

    uint32_t r = (bgraColor >> 16) & 0xFF;
    uint32_t g = (bgraColor >> 8) & 0xFF;
    uint32_t b = bgraColor & 0xFF;

    // Apply gentle nocturnal cool tint (preserves premultiplied alpha invariant: R,G,B <= A)
    r = (r * 225) / 255;
    g = (g * 235) / 255;
    b = (std::min)(a, (b * 260) / 255);

    return (a << 24) | (r << 16) | (g << 8) | b;
}

} // namespace cato
