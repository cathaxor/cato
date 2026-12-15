#include "config.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cmath>
#include <shlobj.h>

namespace cato {

static std::string escapeJson(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 8);
    for (unsigned char c : in) {
        if (c == '\"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c >= 0x20) out.push_back((char)c);
    }
    return out;
}

static std::string unescapeJson(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    bool esc = false;
    for (char c : in) {
        if (esc) {
            if (c == 'n') out.push_back('\n');
            else if (c == 'r') out.push_back('\r');
            else if (c == 't') out.push_back('\t');
            else out.push_back(c);
            esc = false;
        } else if (c == '\\') {
            esc = true;
        } else {
            out.push_back(c);
        }
    }
    return out;
}

static std::wstring getAppDataDir() {
    WCHAR appData[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appData))) {
        std::wstring path = std::wstring(appData) + L"\\Cato";
        CreateDirectoryW(path.c_str(), NULL);
        return path;
    }
    return L".";
}

std::wstring AppConfig::getConfigFilePath() {
    return getAppDataDir() + L"\\settings.json";
}

AppConfig AppConfig::load() {
    AppConfig cfg;
    std::wstring path = getConfigFilePath();
    std::ifstream ifs(path);
    bool isFallback = false;
    if (!ifs.is_open()) {
        std::wstring altPath = getAppDataDir() + L"\\config.json";
        ifs.open(altPath);
        if (ifs.is_open()) isFallback = true;
    }
    if (!ifs.is_open()) {
        cfg.config_version = 4;
        cfg.mode = PetMode::Balanced;
        cfg.save();
        return cfg;
    }

    cfg.config_version = 0;

    std::string line;
    while (std::getline(ifs, line)) {
        auto pos = line.find(':');
        if (pos == std::string::npos) continue;

        std::string key = line.substr(0, pos);
        std::string val = line.substr(pos + 1);

        auto trimKey = [](std::string& s) {
            size_t start = s.find_first_not_of(" \t\r\n\"'");
            size_t end = s.find_last_not_of(" \t\r\n\"'");
            if (start != std::string::npos && end != std::string::npos && end >= start) {
                s = s.substr(start, end - start + 1);
            } else {
                s.clear();
            }
        };
        auto parseVal = [](std::string& s) {
            // Strip outer whitespace first
            size_t start = s.find_first_not_of(" \t\r\n");
            size_t end = s.find_last_not_of(" \t\r\n");
            if (start == std::string::npos || end == std::string::npos || end < start) {
                s.clear();
                return;
            }
            s = s.substr(start, end - start + 1);
            // Strip single trailing JSON field comma (outside quotes)
            if (!s.empty() && s.back() == ',') {
                s.pop_back();
                end = s.find_last_not_of(" \t\r\n");
                s = (end == std::string::npos) ? "" : s.substr(0, end + 1);
            }
            // Strip ONLY the single outermost pair of quotes (preserving escaped quotes inside)
            if (s.size() >= 2 && s.front() == '\"' && s.back() == '\"') {
                s = s.substr(1, s.size() - 2);
            }
        };
        trimKey(key);
        parseVal(val);

        if (key == "config_version") { try { cfg.config_version = std::stoi(val); } catch (...) {} }
        else if (key == "start_with_windows") cfg.start_with_windows = (val == "true");
        else if (key == "keep_on_top") cfg.keep_on_top = (val == "true");
        else if (key == "window_sitting_enabled") cfg.window_sitting_enabled = (val == "true");
        else if (key == "is_hidden") cfg.is_hidden = (val == "true");
        else if (key == "pet_name") cfg.pet_name = unescapeJson(val);
        else if (key == "tagline") cfg.tagline = unescapeJson(val);
        else if (key == "theme") cfg.theme = unescapeJson(val);
        else if (key == "language") cfg.language = unescapeJson(val);
        else if (key == "mode") {
            if (val == "Playful" || val == "1") cfg.mode = PetMode::Playful;
            else if (val == "Sleeping" || val == "2") cfg.mode = PetMode::Sleeping;
            else cfg.mode = PetMode::Balanced;
        }
        else if (key == "movement_mode") {
            if (val == "DesktopOnly" || val == "0") cfg.movement_mode = MovementMode::DesktopOnly;
            else if (val == "WindowSitting" || val == "1") cfg.movement_mode = MovementMode::WindowSitting;
            else cfg.movement_mode = MovementMode::RoamEverywhere;
        }
        else if (key == "cat_breed") {
            if (val == "GingerTabby" || val == "1") cfg.cat_breed = CatBreed::GingerTabby;
            else if (val == "Tuxedo" || val == "2") cfg.cat_breed = CatBreed::Tuxedo;
            else if (val == "Calico" || val == "3") cfg.cat_breed = CatBreed::Calico;
            else if (val == "MidnightBlack" || val == "4") cfg.cat_breed = CatBreed::MidnightBlack;
            else if (val == "Siamese" || val == "5") cfg.cat_breed = CatBreed::Siamese;
            else cfg.cat_breed = CatBreed::ClassicCato;
        }
        else if (key == "active_accessory") {
            if (val == "TopHat" || val == "1") cfg.active_accessory = CatAccessory::TopHat;
            else if (val == "Sunglasses" || val == "2") cfg.active_accessory = CatAccessory::Sunglasses;
            else if (val == "PartyHat" || val == "3") cfg.active_accessory = CatAccessory::PartyHat;
            else if (val == "WinterBeanie" || val == "4") cfg.active_accessory = CatAccessory::WinterBeanie;
            else if (val == "Bowtie" || val == "5") cfg.active_accessory = CatAccessory::Bowtie;
            else if (val == "Crown" || val == "6") cfg.active_accessory = CatAccessory::Crown;
            else cfg.active_accessory = CatAccessory::None;
        }
        else if (key == "scale") { try { cfg.scale = std::stof(val); } catch (...) {} }
        else if (key == "opacity") { try { cfg.opacity = std::stof(val); } catch (...) {} }
        else if (key == "anim_quality") cfg.anim_quality = val;
        else if (key == "speed_multiplier") { try { cfg.speed_multiplier = std::stof(val); } catch (...) {} }
        else if (key == "roam_frequency") { try { cfg.roam_frequency = std::stof(val); } catch (...) {} }
        else if (key == "idle_duration_multiplier") { try { cfg.idle_duration_multiplier = std::stof(val); } catch (...) {} }
        else if (key == "jump_frequency") { try { cfg.jump_frequency = std::stof(val); } catch (...) {} }

        // Granular autonomous
        else if (key == "autonomous_enabled") cfg.autonomous_enabled = (val == "true");
        else if (key == "random_activities_enabled") cfg.random_activities_enabled = (val == "true");
        else if (key == "automatic_walking_enabled") cfg.automatic_walking_enabled = (val == "true");
        else if (key == "automatic_jumping_enabled") cfg.automatic_jumping_enabled = (val == "true");
        else if (key == "parachute_jump_enabled") cfg.parachute_jump_enabled = (val == "true");
        else if (key == "idle_animations_enabled") cfg.idle_animations_enabled = (val == "true");
        else if (key == "desktop_roaming_enabled") cfg.desktop_roaming_enabled = (val == "true");

        // Cursor interaction
        else if (key == "cursor_interaction_enabled") cfg.cursor_interaction_enabled = (val == "true");
        else if (key == "cursor_mode") { try { cfg.cursor_mode = std::stoi(val); } catch (...) {} }
        else if (key == "cursor_sensitivity") { try { cfg.cursor_sensitivity = std::stof(val); } catch (...) {} }
        else if (key == "cursor_follow_speed") { try { cfg.cursor_follow_speed = std::stof(val); } catch (...) {} }
        else if (key == "cursor_min_distance") { try { cfg.cursor_min_distance = std::stof(val); } catch (...) {} }
        else if (key == "cursor_only_when_visible") cfg.cursor_only_when_visible = (val == "true");

        // Toy interaction
        else if (key == "toy_interaction_enabled") cfg.toy_interaction_enabled = (val == "true");
        else if (key == "active_toy_type") { try { cfg.active_toy_type = std::stoi(val); } catch (...) {} }
        else if (key == "auto_toy_interaction") cfg.auto_toy_interaction = (val == "true");
        else if (key == "toy_physics_enabled") cfg.toy_physics_enabled = (val == "true");
        else if (key == "toy_bounce_intensity") { try { cfg.toy_bounce_intensity = std::stof(val); } catch (...) {} }
        else if (key == "toy_interaction_frequency") { try { cfg.toy_interaction_frequency = std::stof(val); } catch (...) {} }

        // Emotion system
        else if (key == "emotions_enabled") cfg.emotions_enabled = (val == "true");
        else if (key == "emotion_intensity") { try { cfg.emotion_intensity = std::stoi(val); } catch (...) {} }
        else if (key == "auto_emotions_enabled") cfg.auto_emotions_enabled = (val == "true");
        else if (key == "emotion_duration_secs") { try { cfg.emotion_duration_secs = std::stoi(val); } catch (...) {} }
        else if (key == "manual_emotion") { try { cfg.manual_emotion = std::stoi(val); } catch (...) {} }

        // Custom skins
        else if (key == "custom_skins_enabled") cfg.custom_skins_enabled = (val == "true");
        else if (key == "active_custom_skin") cfg.active_custom_skin = unescapeJson(val);

        // Day/night
        else if (key == "day_night_enabled") cfg.day_night_enabled = (val == "true");
        else if (key == "day_night_mode") { try { cfg.day_night_mode = std::stoi(val); } catch (...) {} }
        else if (key == "day_start_hour") { try { cfg.day_start_hour = std::stoi(val); } catch (...) {} }
        else if (key == "night_start_hour") { try { cfg.night_start_hour = std::stoi(val); } catch (...) {} }
        else if (key == "night_behavior_adjustments") cfg.night_behavior_adjustments = (val == "true");
        else if (key == "night_sleep_behavior") cfg.night_sleep_behavior = (val == "true");
        else if (key == "night_visual_effects") cfg.night_visual_effects = (val == "true");

        // Sounds & Reminders
        else if (key == "sound_enabled") cfg.sound_enabled = (val == "true");
        else if (key == "volume") { try { cfg.volume = std::stoul(val); } catch (...) {} }
        else if (key == "sound_meow_enabled") cfg.sound_meow_enabled = (val == "true");
        else if (key == "sound_purr_enabled") cfg.sound_purr_enabled = (val == "true");
        else if (key == "sound_playful_enabled") cfg.sound_playful_enabled = (val == "true");
        else if (key == "sound_jump_enabled") cfg.sound_jump_enabled = (val == "true");
        else if (key == "sound_annoyed_enabled") cfg.sound_annoyed_enabled = (val == "true");
        else if (key == "sound_sleep_enabled") cfg.sound_sleep_enabled = (val == "true");
        else if (key == "sound_reminder_enabled") cfg.sound_reminder_enabled = (val == "true");
        else if (key == "eye_breaks_enabled") cfg.eye_breaks_enabled = (val == "true");
        else if (key == "eye_break_interval_secs") { try { cfg.eye_break_interval_secs = std::stoul(val); } catch (...) {} }
        else if (key == "eye_break_duration_secs") { try { cfg.eye_break_duration_secs = std::stoul(val); } catch (...) {} }

        // Updates
        else if (key == "auto_update_check") cfg.auto_update_check = (val == "true");
        else if (key == "notify_on_update") cfg.notify_on_update = (val == "true");
        else if (key == "auto_download_updates") cfg.auto_download_updates = (val == "true");
        else if (key == "auto_install_updates") cfg.auto_install_updates = (val == "true");
        else if (key == "update_channel") cfg.update_channel = unescapeJson(val);
    }

    // Clamp & sanitize numeric fields so corrupted config files cannot crash startup
    if (!std::isfinite(cfg.scale)) cfg.scale = 2.0f;
    cfg.scale = std::clamp(cfg.scale, 0.5f, 4.0f);
    if (!std::isfinite(cfg.opacity)) cfg.opacity = 1.0f;
    cfg.opacity = std::clamp(cfg.opacity, 0.2f, 1.0f);
    if (!std::isfinite(cfg.speed_multiplier)) cfg.speed_multiplier = 1.0f;
    cfg.speed_multiplier = std::clamp(cfg.speed_multiplier, 0.2f, 5.0f);
    if (!std::isfinite(cfg.roam_frequency)) cfg.roam_frequency = 1.0f;
    cfg.roam_frequency = std::clamp(cfg.roam_frequency, 0.2f, 5.0f);
    if (!std::isfinite(cfg.idle_duration_multiplier)) cfg.idle_duration_multiplier = 1.0f;
    cfg.idle_duration_multiplier = std::clamp(cfg.idle_duration_multiplier, 0.2f, 5.0f);
    if (!std::isfinite(cfg.jump_frequency)) cfg.jump_frequency = 1.0f;
    cfg.jump_frequency = std::clamp(cfg.jump_frequency, 0.2f, 5.0f);
    cfg.cursor_mode = std::clamp(cfg.cursor_mode, 0, 4);
    if (!std::isfinite(cfg.cursor_sensitivity)) cfg.cursor_sensitivity = 1.0f;
    cfg.cursor_sensitivity = std::clamp(cfg.cursor_sensitivity, 0.2f, 4.0f);
    if (!std::isfinite(cfg.cursor_follow_speed)) cfg.cursor_follow_speed = 1.0f;
    cfg.cursor_follow_speed = std::clamp(cfg.cursor_follow_speed, 0.2f, 5.0f);
    if (!std::isfinite(cfg.cursor_min_distance)) cfg.cursor_min_distance = 100.0f;
    cfg.cursor_min_distance = std::clamp(cfg.cursor_min_distance, 15.0f, 300.0f);
    cfg.active_toy_type = std::clamp(cfg.active_toy_type, 0, 4);
    if (!std::isfinite(cfg.toy_bounce_intensity)) cfg.toy_bounce_intensity = 0.65f;
    cfg.toy_bounce_intensity = std::clamp(cfg.toy_bounce_intensity, 0.1f, 2.0f);
    if (!std::isfinite(cfg.toy_interaction_frequency)) cfg.toy_interaction_frequency = 1.0f;
    cfg.toy_interaction_frequency = std::clamp(cfg.toy_interaction_frequency, 0.2f, 4.0f);
    cfg.emotion_intensity = std::clamp(cfg.emotion_intensity, 0, 2);
    cfg.emotion_duration_secs = std::clamp(cfg.emotion_duration_secs, 1, 30);
    cfg.manual_emotion = std::clamp(cfg.manual_emotion, 0, 7);
    cfg.day_night_mode = std::clamp(cfg.day_night_mode, 0, 3);
    cfg.day_start_hour = std::clamp(cfg.day_start_hour, 0, 23);
    cfg.night_start_hour = std::clamp(cfg.night_start_hour, 0, 23);
    cfg.volume = std::clamp(cfg.volume, 0u, 100u);
    cfg.eye_break_interval_secs = std::clamp(cfg.eye_break_interval_secs, 60u, 14400u);
    cfg.eye_break_duration_secs = std::clamp(cfg.eye_break_duration_secs, 5u, 1800u);
    if (cfg.pet_name.empty()) cfg.pet_name = "Cato";

    if (isFallback || cfg.config_version < 3) {
        cfg.config_version = 4;
        cfg.mode = PetMode::Balanced;
        cfg.save();
    } else if (cfg.config_version < 4) {
        cfg.config_version = 4;
        cfg.save();
    }

    return cfg;
}

void AppConfig::save() const {
    std::wstring path = getConfigFilePath();
    std::wstring tmpPath = path + L".tmp";
    std::ofstream ofs(tmpPath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return;

    auto modeToStr = [](PetMode m) {
        if (m == PetMode::Playful) return "Playful";
        if (m == PetMode::Sleeping) return "Sleeping";
        return "Balanced";
    };

    auto movToStr = [](MovementMode m) {
        if (m == MovementMode::DesktopOnly) return "DesktopOnly";
        if (m == MovementMode::WindowSitting) return "WindowSitting";
        return "RoamEverywhere";
    };

    auto breedToStr = [](CatBreed b) {
        if (b == CatBreed::GingerTabby) return "GingerTabby";
        if (b == CatBreed::Tuxedo) return "Tuxedo";
        if (b == CatBreed::Calico) return "Calico";
        if (b == CatBreed::MidnightBlack) return "MidnightBlack";
        if (b == CatBreed::Siamese) return "Siamese";
        return "ClassicCato";
    };

    auto accessoryToStr = [](CatAccessory a) {
        if (a == CatAccessory::TopHat) return "TopHat";
        if (a == CatAccessory::Sunglasses) return "Sunglasses";
        if (a == CatAccessory::PartyHat) return "PartyHat";
        if (a == CatAccessory::WinterBeanie) return "WinterBeanie";
        if (a == CatAccessory::Bowtie) return "Bowtie";
        if (a == CatAccessory::Crown) return "Crown";
        return "None";
    };

    ofs << "{\n"
        << "  \"config_version\": " << config_version << ",\n"
        << "  \"start_with_windows\": " << (start_with_windows ? "true" : "false") << ",\n"
        << "  \"keep_on_top\": " << (keep_on_top ? "true" : "false") << ",\n"
        << "  \"window_sitting_enabled\": " << (window_sitting_enabled ? "true" : "false") << ",\n"
        << "  \"pet_name\": \"" << escapeJson(pet_name) << "\",\n"
        << "  \"tagline\": \"" << escapeJson(tagline) << "\",\n"
        << "  \"theme\": \"" << escapeJson(theme) << "\",\n"
        << "  \"language\": \"" << escapeJson(language) << "\",\n"
        << "  \"is_hidden\": " << (is_hidden ? "true" : "false") << ",\n"
        << "  \"mode\": \"" << modeToStr(mode) << "\",\n"
        << "  \"movement_mode\": \"" << movToStr(movement_mode) << "\",\n"
        << "  \"speed_multiplier\": " << speed_multiplier << ",\n"
        << "  \"roam_frequency\": " << roam_frequency << ",\n"
        << "  \"idle_duration_multiplier\": " << idle_duration_multiplier << ",\n"
        << "  \"jump_frequency\": " << jump_frequency << ",\n"

        // Autonomous
        << "  \"autonomous_enabled\": " << (autonomous_enabled ? "true" : "false") << ",\n"
        << "  \"random_activities_enabled\": " << (random_activities_enabled ? "true" : "false") << ",\n"
        << "  \"automatic_walking_enabled\": " << (automatic_walking_enabled ? "true" : "false") << ",\n"
        << "  \"automatic_jumping_enabled\": " << (automatic_jumping_enabled ? "true" : "false") << ",\n"
        << "  \"parachute_jump_enabled\": " << (parachute_jump_enabled ? "true" : "false") << ",\n"
        << "  \"idle_animations_enabled\": " << (idle_animations_enabled ? "true" : "false") << ",\n"
        << "  \"desktop_roaming_enabled\": " << (desktop_roaming_enabled ? "true" : "false") << ",\n"

        // Cursor
        << "  \"cursor_interaction_enabled\": " << (cursor_interaction_enabled ? "true" : "false") << ",\n"
        << "  \"cursor_mode\": " << cursor_mode << ",\n"
        << "  \"cursor_sensitivity\": " << cursor_sensitivity << ",\n"
        << "  \"cursor_follow_speed\": " << cursor_follow_speed << ",\n"
        << "  \"cursor_min_distance\": " << cursor_min_distance << ",\n"
        << "  \"cursor_only_when_visible\": " << (cursor_only_when_visible ? "true" : "false") << ",\n"

        // Toy
        << "  \"toy_interaction_enabled\": " << (toy_interaction_enabled ? "true" : "false") << ",\n"
        << "  \"active_toy_type\": " << active_toy_type << ",\n"
        << "  \"auto_toy_interaction\": " << (auto_toy_interaction ? "true" : "false") << ",\n"
        << "  \"toy_physics_enabled\": " << (toy_physics_enabled ? "true" : "false") << ",\n"
        << "  \"toy_bounce_intensity\": " << toy_bounce_intensity << ",\n"
        << "  \"toy_interaction_frequency\": " << toy_interaction_frequency << ",\n"

        // Emotions
        << "  \"emotions_enabled\": " << (emotions_enabled ? "true" : "false") << ",\n"
        << "  \"emotion_intensity\": " << emotion_intensity << ",\n"
        << "  \"auto_emotions_enabled\": " << (auto_emotions_enabled ? "true" : "false") << ",\n"
        << "  \"emotion_duration_secs\": " << emotion_duration_secs << ",\n"
        << "  \"manual_emotion\": " << manual_emotion << ",\n"

        // Appearance
        << "  \"cat_breed\": \"" << breedToStr(cat_breed) << "\",\n"
        << "  \"active_accessory\": \"" << accessoryToStr(active_accessory) << "\",\n"
        << "  \"scale\": " << scale << ",\n"
        << "  \"opacity\": " << opacity << ",\n"
        << "  \"anim_quality\": \"" << escapeJson(anim_quality) << "\",\n"
        << "  \"custom_skins_enabled\": " << (custom_skins_enabled ? "true" : "false") << ",\n"
        << "  \"active_custom_skin\": \"" << escapeJson(active_custom_skin) << "\",\n"

        // Day/Night
        << "  \"day_night_enabled\": " << (day_night_enabled ? "true" : "false") << ",\n"
        << "  \"day_night_mode\": " << day_night_mode << ",\n"
        << "  \"day_start_hour\": " << day_start_hour << ",\n"
        << "  \"night_start_hour\": " << night_start_hour << ",\n"
        << "  \"night_behavior_adjustments\": " << (night_behavior_adjustments ? "true" : "false") << ",\n"
        << "  \"night_sleep_behavior\": " << (night_sleep_behavior ? "true" : "false") << ",\n"
        << "  \"night_visual_effects\": " << (night_visual_effects ? "true" : "false") << ",\n"

        // Sounds & Reminders
        << "  \"sound_enabled\": " << (sound_enabled ? "true" : "false") << ",\n"
        << "  \"volume\": " << volume << ",\n"
        << "  \"sound_meow_enabled\": " << (sound_meow_enabled ? "true" : "false") << ",\n"
        << "  \"sound_purr_enabled\": " << (sound_purr_enabled ? "true" : "false") << ",\n"
        << "  \"sound_playful_enabled\": " << (sound_playful_enabled ? "true" : "false") << ",\n"
        << "  \"sound_jump_enabled\": " << (sound_jump_enabled ? "true" : "false") << ",\n"
        << "  \"sound_annoyed_enabled\": " << (sound_annoyed_enabled ? "true" : "false") << ",\n"
        << "  \"sound_sleep_enabled\": " << (sound_sleep_enabled ? "true" : "false") << ",\n"
        << "  \"sound_reminder_enabled\": " << (sound_reminder_enabled ? "true" : "false") << ",\n"
        << "  \"eye_breaks_enabled\": " << (eye_breaks_enabled ? "true" : "false") << ",\n"
        << "  \"eye_break_interval_secs\": " << eye_break_interval_secs << ",\n"
        << "  \"eye_break_duration_secs\": " << eye_break_duration_secs << ",\n"

        // Updates
        << "  \"auto_update_check\": " << (auto_update_check ? "true" : "false") << ",\n"
        << "  \"notify_on_update\": " << (notify_on_update ? "true" : "false") << ",\n"
        << "  \"auto_download_updates\": " << (auto_download_updates ? "true" : "false") << ",\n"
        << "  \"auto_install_updates\": " << (auto_install_updates ? "true" : "false") << ",\n"
        << "  \"update_channel\": \"" << escapeJson(update_channel) << "\"\n"
        << "}\n";
    ofs.flush();
    bool writeOk = ofs.good();
    ofs.close();
    if (writeOk) {
        MoveFileExW(tmpPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    } else {
        DeleteFileW(tmpPath.c_str());
    }
}

bool AppConfig::updateStartWithWindows() const {
    HKEY hKey;
    LPCWSTR subkey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    LPCWSTR appName = L"Cato";

    if (RegOpenKeyExW(HKEY_CURRENT_USER, subkey, 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
        LONG res = ERROR_SUCCESS;
        if (start_with_windows) {
            WCHAR exePath[MAX_PATH];
            GetModuleFileNameW(NULL, exePath, MAX_PATH);
            std::wstring quoted = L"\"" + std::wstring(exePath) + L"\"";
            res = RegSetValueExW(hKey, appName, 0, REG_SZ, (const BYTE*)quoted.c_str(), (DWORD)((quoted.size() + 1) * sizeof(WCHAR)));
        } else {
            res = RegDeleteValueW(hKey, appName);
            RegDeleteValueW(hKey, L"CatoPet");
        }
        RegCloseKey(hKey);
        return (res == ERROR_SUCCESS);
    }
    return false;
}

bool AppConfig::isStartWithWindowsRegistered() const {
    HKEY hKey;
    LPCWSTR subkey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    LPCWSTR appName = L"Cato";

    if (RegOpenKeyExW(HKEY_CURRENT_USER, subkey, 0, KEY_QUERY_VALUE, &hKey) == ERROR_SUCCESS) {
        DWORD type = 0;
        DWORD size = 0;
        LONG res = RegQueryValueExW(hKey, appName, NULL, &type, NULL, &size);
        if (res != ERROR_SUCCESS) {
            res = RegQueryValueExW(hKey, L"CatoPet", NULL, &type, NULL, &size);
        }
        RegCloseKey(hKey);
        return (res == ERROR_SUCCESS);
    }
    return false;
}

} // namespace cato
