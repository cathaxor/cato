#pragma once
#include <windows.h>
#include <string>
#include <cstdint>

namespace cato {

enum class DayNightMode {
    Normal = 0,    // Standard appearance, no time-based cycle
    Automatic = 1, // Automatically follows system clock
    Day = 2,       // Always daytime
    Night = 3      // Always nighttime
};

enum class DiurnalPhase {
    Day = 0,
    Sunset = 1,
    Night = 2,
    Sunrise = 3
};

class DayNightController {
public:
    DayNightController();

    void update(uint64_t tick);

    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool en) { m_enabled = en; }

    DayNightMode getMode() const { return m_mode; }
    void setMode(DayNightMode mode) { m_mode = mode; }

    int getDayStartHour() const { return m_dayStartHour; }
    void setDayStartHour(int hour) { m_dayStartHour = (hour >= 0 && hour <= 23) ? hour : 6; }

    int getNightStartHour() const { return m_nightStartHour; }
    void setNightStartHour(int hour) { m_nightStartHour = (hour >= 0 && hour <= 23) ? hour : 20; }

    bool isNightBehaviorAdjustmentsEnabled() const { return m_nightBehaviorAdjustments; }
    void setNightBehaviorAdjustmentsEnabled(bool en) { m_nightBehaviorAdjustments = en; }

    bool isNightSleepBehaviorEnabled() const { return m_nightSleepBehavior; }
    void setNightSleepBehaviorEnabled(bool en) { m_nightSleepBehavior = en; }

    bool isNightVisualEffectsEnabled() const { return m_nightVisualEffects; }
    void setNightVisualEffectsEnabled(bool en) { m_nightVisualEffects = en; }

    bool isNighttime() const;
    DiurnalPhase getCurrentPhase() const;
    std::wstring getPhaseName() const;

    // Visual effect: subtle night color tint or brightness multiplier
    float getBrightnessMultiplier() const;
    uint32_t applyNightTint(uint32_t bgraColor) const;

private:
    bool m_enabled = true;
    DayNightMode m_mode = DayNightMode::Automatic;
    int m_dayStartHour = 6;    // 06:00
    int m_nightStartHour = 20;  // 20:00
    bool m_nightBehaviorAdjustments = true;
    bool m_nightSleepBehavior = false; // Never forced by default!
    bool m_nightVisualEffects = true;

    int m_currentHour = 12;
    int m_currentMinute = 0;
    uint64_t m_lastCheckTick = 0;
};

} // namespace cato
