#pragma once
#include <string>
#include <windows.h>

namespace cato {

enum class PetMode {
    Balanced,
    Playful,
    Sleeping
};

enum class MovementMode {
    DesktopOnly,
    WindowSitting,
    RoamEverywhere
};

enum class CatBreed {
    ClassicCato, // Grey and white tabby
    GingerTabby,
    Tuxedo,
    Calico,
    MidnightBlack,
    Siamese
};

enum class CatAccessory {
    None = 0,
    TopHat = 1,
    Sunglasses = 2,
    PartyHat = 3,
    WinterBeanie = 4,
    Bowtie = 5,
    Crown = 6
};

struct AppConfig {
    int config_version = 4;

    // General
    bool start_with_windows = false;
    bool keep_on_top = true;
    bool window_sitting_enabled = true;
    std::string pet_name = "Cato";
    std::string tagline = "Play & be happy :)";
    std::string theme = "Pixel Dark";
    std::string language = "English";
    bool is_hidden = false;

    // Behavior: Balanced is the default!
    PetMode mode = PetMode::Balanced;
    MovementMode movement_mode = MovementMode::RoamEverywhere;
    float speed_multiplier = 1.0f;
    float roam_frequency = 1.0f;
    float idle_duration_multiplier = 1.0f;
    float jump_frequency = 1.0f;

    // Granular Autonomous Movement Controls
    bool autonomous_enabled = true;
    bool random_activities_enabled = true;
    bool automatic_walking_enabled = true;
    bool automatic_jumping_enabled = true;
    bool parachute_jump_enabled = true;
    bool idle_animations_enabled = true;
    bool desktop_roaming_enabled = true;

    // Cursor Interaction Controls
    bool cursor_interaction_enabled = true;
    int cursor_mode = 1; // 0 = Disabled, 1 = Look at Cursor (Default), 2 = Follow Cursor, 3 = Playful Chase
    float cursor_sensitivity = 1.0f;
    float cursor_follow_speed = 1.0f;
    float cursor_min_distance = 100.0f;
    bool cursor_only_when_visible = true;

    // Toy Interaction Controls
    bool toy_interaction_enabled = true;
    int active_toy_type = 0; // 0 = None (Default: No toy auto-spawn), 1 = Yarn Ball, 2 = Red Ball, 3 = Feather Toy, 4 = Laser Dot
    bool auto_toy_interaction = true;
    bool toy_physics_enabled = true;
    float toy_bounce_intensity = 0.65f;
    float toy_interaction_frequency = 1.0f;

    // Emotion System Controls
    bool emotions_enabled = true;
    int emotion_intensity = 1; // 0 = Subtle, 1 = Normal, 2 = Expressive
    bool auto_emotions_enabled = true;
    int emotion_duration_secs = 3;
    int manual_emotion = 0; // 0 = Auto, 1 = Happy, 2 = Curious, 3 = Sleepy, 4 = Excited, 5 = Annoyed, 6 = Relaxed, 7 = Surprised

    // Appearance & Custom Skins
    CatBreed cat_breed = CatBreed::ClassicCato;
    CatAccessory active_accessory = CatAccessory::None;
    float scale = 2.0f;
    float opacity = 1.0f;
    std::string anim_quality = "High (60 FPS)";
    bool custom_skins_enabled = true;
    std::string active_custom_skin = "";

    // Day/Night Cycle Controls
    bool day_night_enabled = true;
    int day_night_mode = 1; // 0 = Normal, 1 = Automatic, 2 = Day, 3 = Night
    int day_start_hour = 6;
    int night_start_hour = 20;
    bool night_behavior_adjustments = true;
    bool night_sleep_behavior = false;
    bool night_visual_effects = true;

    // Sounds
    bool sound_enabled = true;
    unsigned int volume = 70;
    bool sound_meow_enabled = true;
    bool sound_purr_enabled = true;
    bool sound_playful_enabled = true;
    bool sound_jump_enabled = true;
    bool sound_annoyed_enabled = true;
    bool sound_sleep_enabled = true;
    bool sound_reminder_enabled = true;

    // Reminders
    bool eye_breaks_enabled = true;
    unsigned int eye_break_interval_secs = 20 * 60;
    unsigned int eye_break_duration_secs = 20;

    // Update Controls
    bool auto_update_check = true;
    bool notify_on_update = true;
    bool auto_download_updates = false;
    bool auto_install_updates = false;
    std::string update_channel = "stable";

    static std::wstring getConfigFilePath();
    static AppConfig load();
    void save() const;
    bool updateStartWithWindows() const;
    bool isStartWithWindowsRegistered() const;
};

} // namespace cato
