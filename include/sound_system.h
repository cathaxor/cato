#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <cstdint>

namespace cato {

enum class SoundType {
    Meow,       // Petting, clicking, greeting
    Purr,       // Contentment, hovering, petting
    Chirp,      // Playful greeting, cursor approach, toy chase
    Swat,       // Batting toy, swatting
    Jump,       // Leaping, acrobatic jump
    Hiss,       // Annoyed, rapid dragging
    Snore,      // Sleepy breathing, cozy napping
    Reminder    // Focus break alert chime
};

class SoundSystem {
public:
    static void init();
    static void shutdown();

    // Playback
    static void play(SoundType type, bool force = false);
    static void playReminderChime();

    // Global volume and master enable
    static void setMasterEnabled(bool en);
    static bool isMasterEnabled();
    static void setVolume(unsigned int volPct); // 0 - 100
    static unsigned int getVolume();

    // Granular activity sound toggles
    static void setActivityEnabled(SoundType type, bool en);
    static bool isActivityEnabled(SoundType type);

    // Custom sounds directory: %APPDATA%/Cato/sounds/
    static std::wstring getSoundsDirectory();
    static void openSoundsDirectory();

    // Rebuild audio buffers with new volume (thread-safe)
    static void updateVolume(unsigned int volPct);
private:
    static void rebuildBuffersLocked(unsigned int volPct);
};

} // namespace cato
