#include "log.h"
#include "config.h"
#include "gl_renderer.h"
#include "cat_graphics.h"
#include "companion.h"
#include "window_surface.h"
#include "window_tracker.h"
#include "eye_break.h"
#include "tray.h"
#include "about.h"
#include "settings_window.h"
#include "resource.h"
#include "emotion.h"
#include "cursor_interaction.h"
#include "toy.h"
#include "skin_manager.h"
#include "day_night.h"
#include "update_manager.h"
#include "sound_system.h"

#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <memory>
#include <vector>
#include <algorithm>
#include <cmath>

#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((DPI_AWARENESS_CONTEXT)-4)
#endif

static constexpr UINT WM_CATO_PROMPT_AUTO_INSTALL = WM_APP + 12;

namespace cato {

static inline float safeClampF(float v, float lo, float hi) {
    return (lo <= hi) ? std::clamp(v, lo, hi) : lo;
}

static std::wstring utf8ToWideMain(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
    if (len <= 0) return L"";
    std::wstring out(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), out.data(), len);
    return out;
}

struct AppState {
    AppConfig config;
    std::unique_ptr<Companion> companion;
    std::unique_ptr<EyeBreakManager> eyeBreak;
    std::unique_ptr<GLRenderer> glRenderer;
    std::unique_ptr<LayeredSurface> catSurface;
    std::unique_ptr<LayeredSurface> bubbleSurface;
    std::unique_ptr<TrayIcon> trayIcon;

    std::unique_ptr<EmotionController> emotionController;
    std::unique_ptr<CursorInteractionController> cursorController;
    std::unique_ptr<ToyInteractionController> toyController;
    std::unique_ptr<SkinManager> skinManager;
    std::unique_ptr<DayNightController> dayNightController;
    std::unique_ptr<UpdateManager> updateManager;

    HWND hwndCat = NULL;
    HWND hwndBubble = NULL;
    uint64_t tick = 0;
    uint64_t lastEyeBreakMs = 0;
    bool updateNotified = false;
    bool autoDownloadTriggered = false;
    bool autoInstallPrompted = false;
    POINT dragOffset = {0, 0};
    POINT prevDragPt = {0, 0};
    bool isHidden = false;
    bool trackingMouse = false;
    std::vector<uint32_t> spriteBuffer;
    std::vector<uint32_t> bubbleBuffer;
    std::vector<uint32_t> renderedPixels;
};

static std::unique_ptr<AppState> g_appState;

static DesktopBounds getMonitorBounds(HWND hwnd, POINT fallbackPt) {
    (void)hwnd;
    return Companion::queryDesktopBounds(fallbackPt);
}

static void updateAndShowBubble(int renderX, int renderY);

LRESULT CALLBACK bubbleWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_LBUTTONDOWN: {
            if (g_appState && g_appState->eyeBreak) {
                int lx = GET_X_LPARAM(lParam);
                int ly = GET_Y_LPARAM(lParam);
                if (EyeBreakManager::handleBubbleClick(lx, ly, *g_appState->eyeBreak)) {
                    BreakState st = g_appState->eyeBreak->getState();
                    if (st == BreakState::CountingDown) {
                        ShowWindow(hwnd, SW_HIDE);
                    } else if (st == BreakState::ActiveBreak && g_appState->companion) {
                        updateAndShowBubble((int)g_appState->companion->getX(), (int)g_appState->companion->getY());
                    }
                }
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void updateAndShowBubble(int renderX, int renderY) {
    if (!g_appState || !g_appState->hwndBubble || g_appState->isHidden) return;
    EyeBreakManager::renderBubble(
        g_appState->bubbleBuffer,
        g_appState->eyeBreak->getRemainingSeconds(),
        g_appState->eyeBreak->getState(),
        g_appState->eyeBreak->getActiveRemaining(),
        g_appState->eyeBreak->m_totalDuration
    );

    // Clamp relative to Cato's current monitor work area (supports left/top negative multi-monitor coordinates!)
    DesktopBounds mon = getMonitorBounds(g_appState->hwndCat, { renderX, renderY });
    int minBx = (int)mon.left + 8;
    int maxBx = std::max(minBx, (int)mon.right - EyeBreakManager::BUBBLE_WIDTH - 8);
    int minBy = (int)mon.top + 8;
    int maxBy = std::max(minBy, (int)mon.bottom - EyeBreakManager::BUBBLE_HEIGHT - 8);

    int bubbleX = std::clamp(renderX - 30, minBx, maxBx);
    int bubbleY = std::clamp(renderY - EyeBreakManager::BUBBLE_HEIGHT - 4, minBy, maxBy);

    g_appState->bubbleSurface->present(
        g_appState->hwndBubble,
        g_appState->bubbleBuffer.data(),
        bubbleX,
        bubbleY
    );
    ShowWindow(g_appState->hwndBubble, SW_SHOWNOACTIVATE);
}

static void openSettingsWindow(HWND hwnd, int initialTab = 0) {
    SettingsWindow::show(hwnd, [](const AppConfig& newCfg) {
        if (!g_appState) return;
        g_appState->config = newCfg;
        g_appState->companion->setMode(newCfg.mode);
        g_appState->companion->setMovementMode(newCfg.movement_mode);
        g_appState->companion->setScale(newCfg.scale);
        g_appState->companion->setSpeedMultiplier(newCfg.speed_multiplier);
        g_appState->companion->setRoamFrequency(newCfg.roam_frequency);
        g_appState->companion->setJumpFrequency(newCfg.jump_frequency);
        g_appState->companion->setIdleDurationMultiplier(newCfg.idle_duration_multiplier);

        g_appState->companion->setAutonomousEnabled(newCfg.autonomous_enabled);
        g_appState->companion->setRandomActivitiesEnabled(newCfg.random_activities_enabled);
        g_appState->companion->setAutomaticWalkingEnabled(newCfg.automatic_walking_enabled);
        g_appState->companion->setAutomaticJumpingEnabled(newCfg.automatic_jumping_enabled);
        g_appState->companion->setParachuteJumpEnabled(newCfg.parachute_jump_enabled);
        g_appState->companion->setIdleAnimationsEnabled(newCfg.idle_animations_enabled);
        g_appState->companion->setDesktopRoamingEnabled(newCfg.desktop_roaming_enabled);

        if (!newCfg.window_sitting_enabled && g_appState->companion->isPerchedOnWindow()) {
            g_appState->companion->parachuteFromClosedWindow();
            if (g_appState->emotionController) {
                g_appState->emotionController->triggerEmotion(CatEmotion::Surprised, 100, 1.0f, true);
            }
            SoundSystem::play(SoundType::Jump);
        }

        if (g_appState->cursorController) {
            g_appState->cursorController->setMode(newCfg.cursor_interaction_enabled ? (CursorMode)newCfg.cursor_mode : CursorMode::Disabled);
            g_appState->cursorController->setFollowDistance(newCfg.cursor_min_distance);
            g_appState->cursorController->setSensitivity(newCfg.cursor_sensitivity);
        }

        if (g_appState->toyController) {
            g_appState->toyController->setAutoInteractionEnabled(newCfg.auto_toy_interaction);
            g_appState->toyController->setInteractionFrequency(newCfg.toy_interaction_frequency);
            g_appState->toyController->setPhysicsEnabled(newCfg.toy_physics_enabled);
            g_appState->toyController->setBounceIntensity(newCfg.toy_bounce_intensity);
            if (newCfg.toy_interaction_enabled && newCfg.active_toy_type > 0) {
                if (!g_appState->toyController->isActive()) {
                    DesktopBounds b = getMonitorBounds(g_appState->hwndCat, { (int)g_appState->companion->getX(), (int)g_appState->companion->getY() });
                    float spawnX = safeClampF(g_appState->companion->getX() + 70.0f, b.left + 40.0f, b.right - 90.0f);
                    float spawnY = safeClampF(g_appState->companion->getY() - 20.0f, b.top + 40.0f, b.bottom - 90.0f);
                    g_appState->toyController->spawnToy((ToyType)newCfg.active_toy_type, spawnX, spawnY);
                } else if ((int)g_appState->toyController->getActiveToyType() != newCfg.active_toy_type) {
                    g_appState->toyController->spawnToy((ToyType)newCfg.active_toy_type, g_appState->toyController->getX(), g_appState->toyController->getY());
                }
            } else {
                g_appState->toyController->removeToy();
            }
        }

        if (g_appState->emotionController) {
            g_appState->emotionController->setEmotionsEnabled(newCfg.emotions_enabled);
            g_appState->emotionController->setAutoEmotionsEnabled(newCfg.auto_emotions_enabled);
            g_appState->emotionController->setEmotionIntensity(newCfg.emotion_intensity);
            g_appState->emotionController->setEmotionDurationSecs(newCfg.emotion_duration_secs);
            g_appState->emotionController->setManualEmotion(newCfg.manual_emotion);
        }

        if (g_appState->dayNightController) {
            g_appState->dayNightController->setEnabled(newCfg.day_night_enabled);
            g_appState->dayNightController->setMode((DayNightMode)newCfg.day_night_mode);
            g_appState->dayNightController->setDayStartHour(newCfg.day_start_hour);
            g_appState->dayNightController->setNightStartHour(newCfg.night_start_hour);
            g_appState->dayNightController->setNightBehaviorAdjustmentsEnabled(newCfg.night_behavior_adjustments);
            g_appState->dayNightController->setNightSleepBehaviorEnabled(newCfg.night_sleep_behavior);
            g_appState->dayNightController->setNightVisualEffectsEnabled(newCfg.night_visual_effects);
        }

        if (g_appState->skinManager) {
            g_appState->skinManager->setCustomSkinsEnabled(newCfg.custom_skins_enabled);
            g_appState->skinManager->refreshSkinList();
            if (!newCfg.active_custom_skin.empty()) {
                g_appState->skinManager->setActiveSkin(newCfg.active_custom_skin);
            } else {
                g_appState->skinManager->restoreDefaultSkin();
            }
        }

        if (g_appState->updateManager) {
            g_appState->updateManager->setAutoCheckEnabled(newCfg.auto_update_check);
            g_appState->updateManager->setNotifyOnUpdateEnabled(newCfg.notify_on_update);
            g_appState->updateManager->setAutoDownloadEnabled(newCfg.auto_download_updates);
            g_appState->updateManager->setAutoInstallEnabled(newCfg.auto_install_updates);
        }

        int newW = (int)std::round(Companion::BASE_WIDTH * newCfg.scale);
        int newH = (int)std::round(Companion::BASE_HEIGHT * newCfg.scale);
        g_appState->catSurface->resize(newW, newH);
        g_appState->glRenderer->resize(newW, newH);
        g_appState->renderedPixels.resize(newW * newH, 0);

        g_appState->eyeBreak->setEnabled(newCfg.eye_breaks_enabled);
        g_appState->eyeBreak->setIntervalAndDuration(newCfg.eye_break_interval_secs, newCfg.eye_break_duration_secs);
        g_appState->eyeBreak->setSoundEnabled(newCfg.sound_enabled);

        SoundSystem::setMasterEnabled(newCfg.sound_enabled);
        SoundSystem::setVolume(newCfg.volume);
        SoundSystem::setActivityEnabled(SoundType::Meow, newCfg.sound_meow_enabled);
        SoundSystem::setActivityEnabled(SoundType::Purr, newCfg.sound_purr_enabled);
        SoundSystem::setActivityEnabled(SoundType::Chirp, newCfg.sound_playful_enabled);
        SoundSystem::setActivityEnabled(SoundType::Swat, newCfg.sound_playful_enabled);
        SoundSystem::setActivityEnabled(SoundType::Jump, newCfg.sound_jump_enabled);
        SoundSystem::setActivityEnabled(SoundType::Hiss, newCfg.sound_annoyed_enabled);
        SoundSystem::setActivityEnabled(SoundType::Snore, newCfg.sound_sleep_enabled);
        SoundSystem::setActivityEnabled(SoundType::Reminder, newCfg.sound_reminder_enabled);

        int timerMs = (newCfg.anim_quality.find("30") != std::string::npos) ? 33 : 16;
        SetTimer(g_appState->hwndCat, 1, timerMs, NULL);

        HWND topFlag = newCfg.keep_on_top ? HWND_TOPMOST : HWND_NOTOPMOST;
        SetWindowPos(g_appState->hwndCat, topFlag, 0, 0, newW, newH, SWP_NOMOVE | SWP_NOACTIVATE);
        if (g_appState->hwndBubble) {
            SetWindowPos(g_appState->hwndBubble, topFlag, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        if (g_appState->toyController && g_appState->toyController->getHwnd()) {
            SetWindowPos(g_appState->toyController->getHwnd(), topFlag, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        std::wstring tip = utf8ToWideMain(newCfg.pet_name) + L" - Desktop Cat Companion";
        g_appState->trayIcon->updateTooltip(tip);
    }, [](const std::string& action) {
        if (!g_appState) return;
        if (action == "test_break" && g_appState->eyeBreak) {
            g_appState->eyeBreak->triggerBreak();
            int rx = (int)g_appState->companion->getX();
            int ry = (int)g_appState->companion->getY();
            updateAndShowBubble(rx, ry);
        } else if (action == "parachute_jump" && g_appState->companion) {
            g_appState->companion->startParachuteJump(true);
            SoundSystem::play(SoundType::Jump, true);
        } else if (action == "spawn_toy" && g_appState->toyController) {
            int tType = g_appState->config.active_toy_type;
            if (tType <= 0) tType = 1;
            g_appState->config.active_toy_type = tType;
            g_appState->config.toy_interaction_enabled = true;
            g_appState->config.save();
            DesktopBounds b = getMonitorBounds(g_appState->hwndCat, { (int)g_appState->companion->getX(), (int)g_appState->companion->getY() });
            float cx = (b.left + b.right) * 0.5f;
            float cy = (b.top + b.bottom) * 0.45f;
            g_appState->toyController->spawnToy((ToyType)tType, cx, cy);
            SettingsWindow::syncConfig(g_appState->config);
        } else if (action == "clear_toys" && g_appState->toyController) {
            g_appState->config.active_toy_type = 0;
            g_appState->config.save();
            g_appState->toyController->removeToy();
            SettingsWindow::syncConfig(g_appState->config);
        } else if (action.rfind("trigger_emotion_", 0) == 0 && g_appState->emotionController) {
            std::string emoName = action.substr(16);
            if (emoName == "happy") g_appState->emotionController->triggerEmotion(CatEmotion::Happy, 180, 1.0f, true);
            else if (emoName == "curious") g_appState->emotionController->triggerEmotion(CatEmotion::Curious, 180, 1.0f, true);
            else if (emoName == "sleepy") g_appState->emotionController->triggerEmotion(CatEmotion::Sleepy, 180, 1.0f, true);
            else if (emoName == "excited") g_appState->emotionController->triggerEmotion(CatEmotion::Excited, 180, 1.0f, true);
            else if (emoName == "annoyed") g_appState->emotionController->triggerEmotion(CatEmotion::Annoyed, 180, 1.0f, true);
            else if (emoName == "relaxed") g_appState->emotionController->triggerEmotion(CatEmotion::Relaxed, 180, 1.0f, true);
            else if (emoName == "surprised") g_appState->emotionController->triggerEmotion(CatEmotion::Surprised, 180, 1.0f, true);
        } else if (action == "test_sound_meow") {
            SoundSystem::play(SoundType::Meow, true);
        } else if (action == "test_sound_purr") {
            SoundSystem::play(SoundType::Purr, true);
        } else if (action == "test_sound_chirp") {
            SoundSystem::play(SoundType::Chirp, true);
        } else if (action == "test_sound_swat") {
            SoundSystem::play(SoundType::Swat, true);
        } else if (action == "test_sound_jump") {
            SoundSystem::play(SoundType::Jump, true);
        } else if (action == "test_sound_snore") {
            SoundSystem::play(SoundType::Snore, true);
        } else if (action == "test_sound_hiss") {
            SoundSystem::play(SoundType::Hiss, true);
        } else if (action == "test_sound_reminder") {
            SoundSystem::play(SoundType::Reminder, true);
        } else if (action == "open_sounds_dir") {
            SoundSystem::openSoundsDirectory();
        } else if (action == "open_skins_dir") {
            ShellExecuteW(NULL, L"open", SkinManager::getSkinsDirectory().c_str(), NULL, NULL, SW_SHOWNORMAL);
        } else if (action == "refresh_skins" && g_appState->skinManager) {
            g_appState->skinManager->refreshSkinList();
            if (!g_appState->config.active_custom_skin.empty()) {
                g_appState->skinManager->setActiveSkin(g_appState->config.active_custom_skin);
            }
        } else if (action == "open_appdata_dir") {
            std::wstring dir = AppConfig::getConfigFilePath();
            size_t lastSlash = dir.find_last_of(L"\\/");
            if (lastSlash != std::wstring::npos) dir = dir.substr(0, lastSlash);
            ShellExecuteW(NULL, L"open", dir.c_str(), NULL, NULL, SW_SHOWNORMAL);
        } else if (action == "view_logs") {
            ShellExecuteW(NULL, L"open", Logger::getLogFilePath().c_str(), NULL, NULL, SW_SHOWNORMAL);
        } else if (action == "check_update" && g_appState->updateManager) {
            g_appState->updateManager->checkForUpdatesAsync(true);
        } else if (action == "install_update" && g_appState->updateManager) {
            UpdateStatus stat = g_appState->updateManager->getStatus();
            if (stat == UpdateStatus::UpdateAvailable) {
                g_appState->updateManager->startDownloadAsync();
            } else if (stat == UpdateStatus::ReadyToInstall) {
                if (MessageBoxW(g_appState->hwndCat, L"Update package is verified (SHA-256 OK) and ready.\n\nClose Cato and launch the updater helper?", L"Install Cato Update", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                    if (g_appState->updateManager->launchInstaller()) {
                        PostQuitMessage(0);
                    } else {
                        MessageBoxW(g_appState->hwndCat, L"Failed to launch the update installer.\nPlease try downloading manually from GitHub Releases.", L"Cato Update Error", MB_OK | MB_ICONERROR);
                    }
                }
            } else if (stat == UpdateStatus::Downloading) {
                MessageBoxW(g_appState->hwndCat, L"An update download is currently in progress.\nPlease wait for it to complete.", L"Cato Update Center", MB_OK | MB_ICONINFORMATION);
            } else if (stat == UpdateStatus::Checking) {
                MessageBoxW(g_appState->hwndCat, L"Checking GitHub for new releases...\nPlease wait a moment.", L"Cato Update Center", MB_OK | MB_ICONINFORMATION);
            } else {
                MessageBoxW(g_appState->hwndCat, L"You are currently running the latest version of Cato (v1.3.2).\n\nNo installation is necessary.", L"Cato Update Center", MB_OK | MB_ICONINFORMATION);
            }
        }
    }, initialTab);
}

LRESULT CALLBACK catWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (!g_appState) {
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    switch (msg) {
        case WM_NCHITTEST: {
            if (g_appState->isHidden) {
                return HTTRANSPARENT;
            }
            // Non-blocking transparency click pass-through
            if (g_appState->companion->isDragged()) {
                return HTCLIENT;
            }

            int screenX = GET_X_LPARAM(lParam);
            int screenY = GET_Y_LPARAM(lParam);

            int localX = screenX - (int)g_appState->companion->getX();
            int localY = screenY - (int)g_appState->companion->getY();

            int cw = g_appState->catSurface->getWidth();
            int ch = g_appState->catSurface->getHeight();

            if (localX >= 0 && localX < cw && localY >= 0 && localY < ch) {
                size_t idx = (size_t)localY * (size_t)cw + (size_t)localX;
                if (idx < g_appState->renderedPixels.size()) {
                    uint32_t pixel = g_appState->renderedPixels[idx];
                    uint8_t alpha = (pixel >> 24) & 0xFF;
                    if (alpha >= 25) {
                        return HTCLIENT;
                    }
                }
            }
            return HTTRANSPARENT;
        }

        case WM_TIMER: {
            g_appState->tick++;
            uint64_t tick = g_appState->tick;

            POINT catPt = { (int)g_appState->companion->getX(), (int)g_appState->companion->getY() };
            DesktopBounds bounds = getMonitorBounds(hwnd, catPt);

            HWND hwndCat = g_appState->hwndCat;
            HWND hwndBubble = g_appState->hwndBubble;

            float catW = (float)g_appState->companion->getRenderWidth();
            float catH = (float)g_appState->companion->getRenderHeight();
            float overlap = 4.0f * g_appState->companion->getScale();

            // Window Ledge Sitting, Climbing & Roaming
            HWND sittingWin = g_appState->companion->getSittingWindow();
            if (sittingWin != NULL) {
                RECT r;
                if (WindowTracker::isWindowValidAndVisible(sittingWin, r)) {
                    float targetY = std::max(bounds.top, (float)r.top - catH + overlap);
                    float targetX = (float)(r.left + r.right) / 2.0f;
                    if (IsZoomed(sittingWin)) {
                        targetX = safeClampF(targetX, bounds.left + 50.0f, bounds.right - catW - 140.0f);
                    } else {
                        targetX = safeClampF(targetX, (float)r.left + 20.0f, (float)r.right - catW - 20.0f);
                    }

                    g_appState->companion->updatePerchedWindowBounds(
                        sittingWin, targetX, targetY,
                        (float)r.left, (float)r.right,
                        (float)r.top, (float)r.bottom
                    );
                } else {
                    // Target closed, minimized or cloaked: safely fall back to desktop via parachute!
                    g_appState->companion->parachuteFromClosedWindow();
                    if (g_appState->emotionController) {
                        g_appState->emotionController->triggerEmotion(CatEmotion::Surprised, 120, 1.0f, true);
                    }
                    SoundSystem::play(SoundType::Jump);
                }
            } else if (!g_appState->companion->isDragged() && !g_appState->companion->isClimbingOrApproaching() && !g_appState->companion->isParachuting()) {
                if (g_appState->config.autonomous_enabled &&
                    g_appState->companion->getMode() != PetMode::Sleeping &&
                    g_appState->config.window_sitting_enabled &&
                    (g_appState->companion->getMovementMode() == MovementMode::WindowSitting ||
                     g_appState->companion->getMovementMode() == MovementMode::RoamEverywhere)) {
                    // Check roam cooldown! While on cooldown, Cato explores the desktop freely.
                    if (g_appState->companion->m_roamCooldown <= 0) {
                        bool shouldCheck = false;
                        if (g_appState->companion->getMovementMode() == MovementMode::WindowSitting) {
                            shouldCheck = (tick % 30 == 0);
                        } else {
                            // RoamEverywhere: check periodically (every 2.5s with a 35% chance)
                            shouldCheck = (tick % 150 == 0) && (g_appState->companion->randomRange(0, 99) < 35);
                        }

                        if (shouldCheck) {
                            WindowLedge ledge;
                            bool hasLedge = WindowTracker::getActiveWindowLedge({hwndCat, hwndBubble}, ledge);
                            if (!hasLedge && GetForegroundWindow() == NULL) {
                                auto ledges = WindowTracker::findEligibleWindows({hwndCat, hwndBubble});
                                if (!ledges.empty()) {
                                    ledge = ledges[0];
                                    hasLedge = true;
                                }
                            }
                            if (hasLedge && !ledge.isFullscreen) {
                                float targetX = ledge.topCenterX();
                                if (ledge.isMaximized) {
                                    targetX = safeClampF(targetX, bounds.left + 50.0f, bounds.right - catW - 140.0f);
                                } else {
                                    targetX = safeClampF(targetX, (float)ledge.rect.left + 20.0f, (float)ledge.rect.right - catW - 20.0f);
                                }
                                float targetY = std::max(bounds.top, ledge.topY() - catH + overlap);
                                g_appState->companion->approachWindow(
                                    ledge.hwnd, targetX, targetY,
                                    (float)ledge.rect.left, (float)ledge.rect.right,
                                    (float)ledge.rect.top, (float)ledge.rect.bottom
                                );
                            }
                        }
                    }
                }
            }

            // Update day/night controller
            if (g_appState->dayNightController) {
                g_appState->dayNightController->update(tick);
                bool nightCalm = g_appState->config.day_night_enabled &&
                    g_appState->dayNightController->isNighttime() &&
                    g_appState->dayNightController->isNightBehaviorAdjustmentsEnabled();
                g_appState->companion->setNightCalmMode(nightCalm);

                if (g_appState->config.day_night_enabled &&
                    g_appState->dayNightController->isNighttime() &&
                    g_appState->dayNightController->isNightSleepBehaviorEnabled() &&
                    !g_appState->companion->isDragged() &&
                    !g_appState->companion->isParachuting() &&
                    !g_appState->companion->isTrackingCursor() &&
                    (tick % 180 == 0)) {
                    AnimState st = g_appState->companion->getState();
                    if (st == AnimState::Idle || st == AnimState::Sit || st == AnimState::Perched) {
                        g_appState->companion->sleep();
                    }
                }
            }

            // Update cursor controller (respecting cursor_only_when_visible)
            if (g_appState->cursorController && g_appState->config.cursor_interaction_enabled &&
                (!g_appState->config.cursor_only_when_visible || !g_appState->isHidden)) {
                g_appState->cursorController->update(tick, g_appState->companion->getX(), g_appState->companion->getY(), catW, catH);
                CursorMode curMode = g_appState->cursorController->getMode();
                if (curMode == CursorMode::LookAtCursor &&
                    !g_appState->companion->isDragged() &&
                    !g_appState->companion->isClimbingOrApproaching() &&
                    !g_appState->companion->isParachuting()) {
                    AnimState curSt = g_appState->companion->getState();
                    if (curSt == AnimState::Idle || curSt == AnimState::Sit || curSt == AnimState::Perched) {
                        float ldx = g_appState->cursorController->getTarget().lookDx;
                        if (ldx > 0.25f) g_appState->companion->setDirection(FacingDirection::Right);
                        else if (ldx < -0.25f) g_appState->companion->setDirection(FacingDirection::Left);
                    }
                } else if ((curMode == CursorMode::FollowCursor || curMode == CursorMode::PlayfulChase || curMode == CursorMode::InstantTrack) &&
                    !g_appState->companion->isDragged() &&
                    !g_appState->companion->isClimbingOrApproaching() && !g_appState->companion->isParachuting()) {
                    float targetCursorX = g_appState->cursorController->getTarget().x;
                    float targetCursorY = g_appState->cursorController->getTarget().y;
                    float cursorVx = g_appState->cursorController->getTarget().vx;
                    float cursorVy = g_appState->cursorController->getTarget().vy;
                    bool isChase = (curMode == CursorMode::PlayfulChase);
                    bool isInstant = (curMode == CursorMode::InstantTrack);
                    float stopDist = isInstant ? 22.0f : (isChase ? (g_appState->config.cursor_min_distance * 0.75f) : g_appState->config.cursor_min_distance);
                    float speedMult = isInstant ? std::max(2.5f, g_appState->config.cursor_follow_speed * 1.5f) : g_appState->config.cursor_follow_speed;

                    g_appState->companion->followTarget(targetCursorX, targetCursorY, isChase || isInstant, stopDist, speedMult, isInstant, cursorVx, cursorVy);

                    // If user dangles cursor above cat during Playful Chase or Instant Track, cat jumps up excitedly!
                    if ((isChase || isInstant) && (targetCursorY < g_appState->companion->getY() - 40.0f) &&
                        std::abs(targetCursorX - (g_appState->companion->getX() + catW * 0.5f)) < 150.0f &&
                        (tick % 70 == 0)) {
                        g_appState->companion->jump();
                        SoundSystem::play(SoundType::Jump);
                    }

                    if (isChase && g_appState->cursorController->getTarget().distance < 130.0f && g_appState->emotionController) {
                        g_appState->emotionController->triggerEmotion(CatEmotion::Excited, 60);
                        if (tick % 180 == 0) {
                            SoundSystem::play(SoundType::Chirp);
                        }
                    }
                    if (isInstant && g_appState->cursorController->getTarget().distance > 80.0f && (tick % 150 == 0)) {
                        SoundSystem::play(SoundType::Chirp);
                    }
                }
            }

            // Update toy interaction controller
            if (g_appState->toyController && g_appState->config.toy_interaction_enabled) {
                float toyMinX = bounds.isMultiMonitor ? bounds.virtualLeft : bounds.left;
                float toyMaxX = bounds.isMultiMonitor ? bounds.virtualRight : bounds.right;
                g_appState->toyController->update(tick, g_appState->companion->getX(), g_appState->companion->getY(), bounds.bottom, toyMinX, toyMaxX);
                if (g_appState->toyController->isActive() && g_appState->toyController->isAutoInteractionEnabled()) {
                    float toyCenterX = g_appState->toyController->getX() + ToyInteractionController::TOY_WIDTH * 0.5f;
                    float toyCenterY = g_appState->toyController->getY() + ToyInteractionController::TOY_HEIGHT * 0.5f;
                    float catCenterX = g_appState->companion->getX() + catW * 0.5f;
                    float catCenterY = g_appState->companion->getY() + catH * 0.5f;
                    float tdx = toyCenterX - catCenterX;
                    float tdy = toyCenterY - catCenterY;
                    float tdist = std::hypot(tdx, tdy);

                    // If toy is active and cat is roaming on floor, approach toy playfully if nearby
                    if (g_appState->companion->isGrounded() && !g_appState->companion->isPerchedOnWindow() &&
                        !g_appState->companion->isDragged() && !g_appState->companion->isClimbingOrApproaching() &&
                        !g_appState->companion->isParachuting() &&
                        (g_appState->cursorController->getMode() != CursorMode::FollowCursor && g_appState->cursorController->getMode() != CursorMode::PlayfulChase && g_appState->cursorController->getMode() != CursorMode::InstantTrack)) {
                        if (tdist < 380.0f && tdist > 45.0f && (tick % 120 < 80)) {
                            g_appState->companion->followTarget(toyCenterX, toyCenterY, false, 40.0f, 1.0f);
                        }
                    }

                    uint64_t swatPeriod = (uint64_t)std::clamp((int)std::round(45.0f / std::max(0.25f, g_appState->toyController->getInteractionFrequency())), 15, 180);
                    if (tdist < 65.0f && (tick % swatPeriod == 0)) {
                        float impulseX = (tdx > 0 ? 1.0f : -1.0f) * 6.5f;
                        g_appState->toyController->swat(impulseX, -4.5f);
                        g_appState->companion->play();
                        SoundSystem::play(SoundType::Swat);
                        if (g_appState->emotionController) {
                            g_appState->emotionController->triggerEmotion(CatEmotion::Excited, 100);
                        }
                    }
                }
            }

            // Update emotion controller
            if (g_appState->emotionController && g_appState->config.emotions_enabled) {
                float curDist = g_appState->cursorController ? g_appState->cursorController->getTarget().distance : 999.0f;
                bool isNight = g_appState->dayNightController ? g_appState->dayNightController->isNighttime() : false;
                g_appState->emotionController->update(
                    tick,
                    g_appState->trackingMouse,
                    g_appState->companion->isDragged(),
                    curDist,
                    isNight,
                    g_appState->companion->getState()
                );
            }

            // Update Companion physics and boundary clamping
            g_appState->companion->update(tick, bounds);

            // Soft snoring sound when sleeping
            if (g_appState->companion->getState() == AnimState::Sleep && (tick % 240 == 0)) {
                SoundSystem::play(SoundType::Snore);
            }

            // Re-assert HWND_TOPMOST periodically (~2x/sec; foreground changes also trigger instant elevation via WinEventHook)
            if ((g_appState->config.keep_on_top || g_appState->companion->isPerchedOnWindow() || g_appState->companion->isClimbingOrApproaching()) && (tick % 30 == 0)) {
                SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                if (g_appState->hwndBubble && IsWindowVisible(g_appState->hwndBubble)) {
                    SetWindowPos(g_appState->hwndBubble, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                }
                if (g_appState->toyController && g_appState->toyController->getHwnd() && g_appState->toyController->isActive()) {
                    SetWindowPos(g_appState->toyController->getHwnd(), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                }
            }

            // UpdateManager background automation (notify, auto-download, auto-install) & live Settings sync
            if (g_appState->updateManager && (tick % 8 == 0)) {
                UpdateStatus st = g_appState->updateManager->getStatus();
                if (st == UpdateStatus::UpdateAvailable) {
                    if (g_appState->config.notify_on_update && !g_appState->updateNotified && g_appState->trayIcon) {
                        g_appState->updateNotified = true;
                        auto relSnap = g_appState->updateManager->getReleaseInfo();
                        g_appState->trayIcon->showNotification(
                            L"Cato Update Available",
                            L"Version " + utf8ToWideMain(relSnap.tagName) + L" is available in Settings -> Update Center."
                        );
                    }
                    if (g_appState->config.auto_download_updates && !g_appState->autoDownloadTriggered) {
                        g_appState->autoDownloadTriggered = true;
                        g_appState->updateManager->startDownloadAsync();
                    }
                } else if (st == UpdateStatus::ReadyToInstall && g_appState->config.auto_install_updates && !g_appState->autoInstallPrompted) {
                    g_appState->autoInstallPrompted = true;
                    // Post asynchronously so modal MessageBoxW never nests inside WM_TIMER
                    PostMessageW(hwnd, WM_CATO_PROMPT_AUTO_INSTALL, 0, 0);
                }

                if (SettingsWindow::getOpenHwnd()) {
                    std::wstring statusMsg = g_appState->updateManager->getStatusMessage();
                    int pct = g_appState->updateManager->getDownloadProgressPercent();
                    bool isChk = (st == UpdateStatus::Checking);
                    bool hasUp = (st == UpdateStatus::UpdateAvailable);
                    bool rdy = (st == UpdateStatus::ReadyToInstall);
                    UpdateReleaseInfo rel = g_appState->updateManager->getReleaseInfo();
                    SettingsWindow::setUpdateInfo(statusMsg, pct, isChk, hasUp, rdy, rel.tagName, rel.body);
                }
            }

            int renderX = (int)std::lround(g_appState->companion->getX());
            int renderY = (int)std::lround(g_appState->companion->getY());

            if (!g_appState->isHidden) {
                int emoVal = (g_appState->emotionController && g_appState->config.emotions_enabled)
                    ? (int)g_appState->emotionController->getEmotion() : 0;
                float lookX = (g_appState->cursorController && g_appState->config.cursor_interaction_enabled)
                    ? g_appState->cursorController->getTarget().lookDx : 0.0f;
                float lookY = (g_appState->cursorController && g_appState->config.cursor_interaction_enabled)
                    ? g_appState->cursorController->getTarget().lookDy : 0.0f;

                const LoadedCustomSkin* customSkin = (g_appState->skinManager && g_appState->config.custom_skins_enabled)
                    ? g_appState->skinManager->getActiveCustomSkin() : nullptr;
                bool applyNightTint = (g_appState->dayNightController && g_appState->config.day_night_enabled &&
                    g_appState->dayNightController->isNighttime() && g_appState->dayNightController->isNightVisualEffectsEnabled());

                // Generate cat sprite frame
                CatSpriteGenerator::generateFrame(
                    g_appState->spriteBuffer,
                    g_appState->companion->getState(),
                    g_appState->companion->getDirection(),
                    tick,
                    g_appState->companion->getVy(),
                    g_appState->config.cat_breed,
                    g_appState->companion->isPerchedOnWindow(),
                    (int)g_appState->companion->getParachutePhase(),
                    g_appState->companion->isGrounded(),
                    g_appState->companion->getSpeedMultiplier(),
                    emoVal,
                    lookX,
                    lookY,
                    customSkin ? customSkin->pixelData.data() : nullptr,
                    customSkin ? customSkin->width : 0,
                    customSkin ? customSkin->height : 0,
                    applyNightTint,
                    g_appState->config.active_accessory
                );

                // Render through OpenGL pipeline
                g_appState->glRenderer->beginFrame();

                float scale = g_appState->companion->getScale();
                float halfW = (float)g_appState->glRenderer->getWidth() / 2.0f;
                float bottomY = (float)g_appState->glRenderer->getHeight();

                g_appState->glRenderer->renderSprite(
                    g_appState->spriteBuffer.data(),
                    CatSpriteGenerator::SPRITE_WIDTH,
                    CatSpriteGenerator::SPRITE_HEIGHT,
                    halfW,
                    bottomY,
                    scale,
                    false // Horizontal flip handled in sprite generator
                );

                g_appState->glRenderer->endFrame(g_appState->renderedPixels.data());

                // Present through 32-bit alpha layered window with configured opacity
                uint8_t alpha = (uint8_t)std::clamp((int)(g_appState->config.opacity * 255.0f), 20, 255);
                g_appState->catSurface->present(
                    hwnd,
                    g_appState->renderedPixels.data(),
                    renderX,
                    renderY,
                    alpha
                );
            }

            // Wall-clock 1-second tick for EyeBreakManager (accurate at both 60 FPS and 30 FPS!)
            uint64_t nowMs = GetTickCount64();
            if (g_appState->lastEyeBreakMs == 0) {
                g_appState->lastEyeBreakMs = nowMs;
            }
            if (nowMs - g_appState->lastEyeBreakMs >= 1000) {
                g_appState->lastEyeBreakMs = nowMs;
                bool showBubble = g_appState->eyeBreak->tickSecond();
                BreakState bState = g_appState->eyeBreak->getState();
                bool bubbleActive = (bState == BreakState::ActiveBreak || bState == BreakState::Prompting);
                std::string status = g_appState->eyeBreak->getStatusText();

                if (g_appState->trayIcon) {
                    std::wstring wName = utf8ToWideMain(g_appState->config.pet_name);
                    std::wstring wStatus = utf8ToWideMain(status);
                    g_appState->trayIcon->updateTooltip(wName + L" \u2014 " + wStatus);
                }

                if ((showBubble || bubbleActive) && !g_appState->isHidden) {
                    updateAndShowBubble(renderX, renderY);
                } else if (!bubbleActive) {
                    ShowWindow(hwndBubble, SW_HIDE);
                }
            }
            return 0;
        }

        case WM_MOUSEMOVE: {
            if (g_appState->companion->isDragged()) {
                POINT pt;
                GetCursorPos(&pt);
                int moveDx = pt.x - g_appState->prevDragPt.x;
                int moveDy = pt.y - g_appState->prevDragPt.y;
                float dragSpeed = std::hypot((float)moveDx, (float)moveDy);
                g_appState->prevDragPt = pt;
                if (dragSpeed > 50.0f) {
                    SoundSystem::play(SoundType::Hiss);
                    if (g_appState->emotionController) {
                        g_appState->emotionController->triggerEmotion(CatEmotion::Annoyed, 80);
                    }
                }
                g_appState->companion->setX((float)(pt.x - g_appState->dragOffset.x));
                g_appState->companion->setY((float)(pt.y - g_appState->dragOffset.y));
            } else if (!g_appState->trackingMouse) {
                TRACKMOUSEEVENT tme = {0};
                tme.cbSize = sizeof(TRACKMOUSEEVENT);
                tme.dwFlags = TME_HOVER | TME_LEAVE;
                tme.hwndTrack = hwnd;
                tme.dwHoverTime = 40;
                TrackMouseEvent(&tme);
                g_appState->trackingMouse = true;
            }
            return 0;
        }

        case WM_MOUSEHOVER: {
            g_appState->companion->startHover();
            g_appState->trackingMouse = false;
            // Purr gently when hovered
            SoundSystem::play(SoundType::Purr);
            if (g_appState->emotionController) {
                g_appState->emotionController->triggerEmotion(CatEmotion::Happy, 50);
            }
            return 0;
        }

        case WM_MOUSELEAVE: {
            g_appState->companion->endHover();
            g_appState->trackingMouse = false;
            return 0;
        }

        case WM_LBUTTONDOWN: {
            g_appState->companion->setDragged(true);
            g_appState->companion->leaveWindow();
            SetCapture(hwnd);

            POINT pt;
            GetCursorPos(&pt);
            g_appState->dragOffset.x = pt.x - (int)g_appState->companion->getX();
            g_appState->dragOffset.y = pt.y - (int)g_appState->companion->getY();
            g_appState->prevDragPt = pt;

            // Friendly meow when pet / clicked!
            SoundSystem::play(SoundType::Meow);
            if (g_appState->emotionController) {
                g_appState->emotionController->triggerEmotion(CatEmotion::Happy, 70);
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            if (g_appState->companion->isDragged()) {
                g_appState->companion->setDragged(false);
                ReleaseCapture();
            }
            return 0;
        }

        case WM_CAPTURECHANGED: {
            if (g_appState->companion->isDragged()) {
                g_appState->companion->setDragged(false);
            }
            return 0;
        }

        case WM_LBUTTONDBLCLK: {
            if (g_appState->companion->isDragged()) {
                g_appState->companion->setDragged(false);
                ReleaseCapture();
            }
            openSettingsWindow(hwnd, SettingsWindow::TAB_GENERAL);
            return 0;
        }

        case WM_RBUTTONUP: {
            TrayIcon::showContextMenu(
                hwnd,
                !g_appState->isHidden,
                g_appState->companion->getMode(),
                g_appState->companion->getMovementMode(),
                g_appState->config.keep_on_top,
                g_appState->eyeBreak->isEnabled(),
                g_appState->config.autonomous_enabled,
                g_appState->config.window_sitting_enabled,
                g_appState->config.cursor_interaction_enabled,
                g_appState->config.cursor_mode,
                (g_appState->toyController && g_appState->toyController->isActive()),
                g_appState->config.active_toy_type,
                g_appState->config.active_accessory,
                g_appState->config.sound_enabled
            );
            return 0;
        }

        case WM_TRAYICON: {
            UINT evt = (UINT)lParam;
            if (evt == WM_LBUTTONDBLCLK) {
                openSettingsWindow(hwnd, SettingsWindow::TAB_GENERAL);
            } else if (evt == WM_RBUTTONUP || evt == WM_LBUTTONUP) {
                TrayIcon::showContextMenu(
                    hwnd,
                    !g_appState->isHidden,
                    g_appState->companion->getMode(),
                    g_appState->companion->getMovementMode(),
                    g_appState->config.keep_on_top,
                    g_appState->eyeBreak->isEnabled(),
                    g_appState->config.autonomous_enabled,
                    g_appState->config.window_sitting_enabled,
                    g_appState->config.cursor_interaction_enabled,
                    g_appState->config.cursor_mode,
                    (g_appState->toyController && g_appState->toyController->isActive()),
                    g_appState->config.active_toy_type,
                    g_appState->config.active_accessory,
                    g_appState->config.sound_enabled
                );
            }
            return 0;
        }

        case WM_COMMAND: {
            int cmd = LOWORD(wParam);
            switch (cmd) {
                case IDM_TOGGLE_SHOW: {
                    g_appState->isHidden = !g_appState->isHidden;
                    g_appState->config.is_hidden = g_appState->isHidden;
                    g_appState->config.save();

                    if (g_appState->isHidden) {
                        LONG_PTR exStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
                        SetWindowLongPtr(hwnd, GWL_EXSTYLE, exStyle | WS_EX_TRANSPARENT);
                        g_appState->catSurface->present(hwnd, g_appState->renderedPixels.data(), (int)std::lround(g_appState->companion->getX()), (int)std::lround(g_appState->companion->getY()), 0);
                        ShowWindow(g_appState->hwndBubble, SW_HIDE);
                        if (g_appState->toyController && g_appState->toyController->getHwnd()) {
                            ShowWindow(g_appState->toyController->getHwnd(), SW_HIDE);
                        }
                    } else {
                        LONG_PTR exStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
                        SetWindowLongPtr(hwnd, GWL_EXSTYLE, exStyle & ~WS_EX_TRANSPARENT);
                        uint8_t alpha = (uint8_t)std::clamp((int)(g_appState->config.opacity * 255.0f), 20, 255);
                        g_appState->catSurface->present(hwnd, g_appState->renderedPixels.data(), (int)std::lround(g_appState->companion->getX()), (int)std::lround(g_appState->companion->getY()), alpha);
                        if (g_appState->toyController && g_appState->toyController->isActive() && g_appState->toyController->getHwnd()) {
                            ShowWindow(g_appState->toyController->getHwnd(), SW_SHOWNOACTIVATE);
                        }
                    }
                    break;
                }
                case IDM_TOGGLE_AUTONOMOUS: {
                    bool en = !g_appState->config.autonomous_enabled;
                    g_appState->config.autonomous_enabled = en;
                    g_appState->companion->setAutonomousEnabled(en);
                    g_appState->config.save();
                    break;
                }
                case IDM_TOGGLE_WINDOW_SITTING: {
                    bool en = !g_appState->config.window_sitting_enabled;
                    g_appState->config.window_sitting_enabled = en;
                    if (!en && g_appState->companion->isPerchedOnWindow()) {
                        g_appState->companion->parachuteFromClosedWindow();
                        if (g_appState->emotionController) {
                            g_appState->emotionController->triggerEmotion(CatEmotion::Surprised, 100, 1.0f, true);
                        }
                        SoundSystem::play(SoundType::Jump);
                    }
                    g_appState->config.save();
                    break;
                }
                case IDM_MODE_PLAYFUL: {
                    g_appState->companion->setMode(PetMode::Playful);
                    g_appState->config.mode = PetMode::Playful;
                    g_appState->config.save();
                    break;
                }
                case IDM_MODE_SLEEPING: {
                    g_appState->companion->setMode(PetMode::Sleeping);
                    g_appState->config.mode = PetMode::Sleeping;
                    g_appState->config.save();
                    break;
                }
                case IDM_MODE_BALANCED: {
                    g_appState->companion->setMode(PetMode::Balanced);
                    g_appState->config.mode = PetMode::Balanced;
                    g_appState->config.save();
                    break;
                }
                case IDM_MOV_DESKTOP: {
                    g_appState->companion->setMovementMode(MovementMode::DesktopOnly);
                    g_appState->config.movement_mode = MovementMode::DesktopOnly;
                    g_appState->config.save();
                    break;
                }
                case IDM_MOV_WINDOW: {
                    g_appState->companion->setMovementMode(MovementMode::WindowSitting);
                    g_appState->config.movement_mode = MovementMode::WindowSitting;
                    g_appState->config.save();
                    break;
                }
                case IDM_MOV_ROAM: {
                    g_appState->companion->setMovementMode(MovementMode::RoamEverywhere);
                    g_appState->config.movement_mode = MovementMode::RoamEverywhere;
                    g_appState->config.save();
                    break;
                }
                case IDM_TOGGLE_ON_TOP: {
                    g_appState->config.keep_on_top = !g_appState->config.keep_on_top;
                    g_appState->config.save();
                    HWND topFlag = g_appState->config.keep_on_top ? HWND_TOPMOST : HWND_NOTOPMOST;
                    SetWindowPos(hwnd, topFlag, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                    if (g_appState->hwndBubble) {
                        SetWindowPos(g_appState->hwndBubble, topFlag, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                    }
                    if (g_appState->toyController && g_appState->toyController->getHwnd()) {
                        SetWindowPos(g_appState->toyController->getHwnd(), topFlag, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                    }
                    break;
                }
                case IDM_CLIMB_WINDOW: {
                    WindowLedge ledge;
                    bool hasLedge = WindowTracker::getActiveWindowLedge({hwnd, g_appState->hwndBubble}, ledge);
                    if (!hasLedge) {
                        auto ledges = WindowTracker::findEligibleWindows({hwnd, g_appState->hwndBubble});
                        if (!ledges.empty()) {
                            ledge = ledges[0];
                            hasLedge = true;
                        }
                    }
                    if (hasLedge && !ledge.isFullscreen) {
                        float catH = (float)g_appState->companion->getRenderHeight();
                        float catW = (float)g_appState->companion->getRenderWidth();
                        float overlap = 4.0f * g_appState->companion->getScale();
                        DesktopBounds bounds = getMonitorBounds(hwnd, { (int)g_appState->companion->getX(), (int)g_appState->companion->getY() });
                        float targetX = ledge.topCenterX();
                        if (ledge.isMaximized) {
                            targetX = safeClampF(targetX, bounds.left + 50.0f, bounds.right - catW - 140.0f);
                        } else {
                            targetX = safeClampF(targetX, (float)ledge.rect.left + 20.0f, (float)ledge.rect.right - catW - 20.0f);
                        }
                        float targetY = std::max(bounds.top, ledge.topY() - catH + overlap);
                        g_appState->companion->approachWindow(
                            ledge.hwnd, targetX, targetY,
                            (float)ledge.rect.left, (float)ledge.rect.right,
                            (float)ledge.rect.top, (float)ledge.rect.bottom
                        );
                    }
                    break;
                }
                case IDM_JUMP:
                    g_appState->companion->jump();
                    SoundSystem::play(SoundType::Jump);
                    break;
                case IDM_RUN: g_appState->companion->run(); break;
                case IDM_WALK_LEFT: g_appState->companion->walkLeft(); break;
                case IDM_WALK_RIGHT: g_appState->companion->walkRight(); break;
                case IDM_SCRATCH: g_appState->companion->scratch(); break;
                case IDM_GROOM: g_appState->companion->groom(); break;
                case IDM_PLAY:
                    g_appState->companion->play();
                    SoundSystem::play(SoundType::Chirp);
                    break;
                case IDM_PLAY_MEOW:
                    SoundSystem::play(SoundType::Meow, true);
                    break;
                case IDM_PLAY_PURR:
                    SoundSystem::play(SoundType::Purr, true);
                    break;
                case IDM_TOGGLE_SOUND: {
                    bool en = !g_appState->config.sound_enabled;
                    g_appState->config.sound_enabled = en;
                    SoundSystem::setMasterEnabled(en);
                    if (g_appState->eyeBreak) g_appState->eyeBreak->setSoundEnabled(en);
                    g_appState->config.save();
                    break;
                }
                case IDM_PARACHUTE_JUMP:
                    g_appState->companion->startParachuteJump(true);
                    SoundSystem::play(SoundType::Jump, true);
                    break;
                case IDM_TOGGLE_BREAKS: {
                    bool en = !g_appState->eyeBreak->isEnabled();
                    g_appState->eyeBreak->setEnabled(en);
                    g_appState->config.eye_breaks_enabled = en;
                    g_appState->config.save();
                    break;
                }
                case IDM_TEST_BREAK: {
                    g_appState->eyeBreak->triggerBreak();
                    int rx = (int)g_appState->companion->getX();
                    int ry = (int)g_appState->companion->getY();
                    updateAndShowBubble(rx, ry);
                    break;
                }
                case IDM_UPDATE_CENTER: {
                    openSettingsWindow(hwnd, SettingsWindow::TAB_UPDATES);
                    break;
                }
                case IDM_SPAWN_YARN:
                case IDM_SPAWN_BALL:
                case IDM_SPAWN_FEATHER:
                case IDM_SPAWN_LASER:
                    if (g_appState->toyController) {
                        int tType = (cmd == IDM_SPAWN_YARN) ? 1 : (cmd == IDM_SPAWN_BALL) ? 2 : (cmd == IDM_SPAWN_FEATHER) ? 3 : 4;
                        DesktopBounds b = getMonitorBounds(hwnd, { (int)g_appState->companion->getX(), (int)g_appState->companion->getY() });
                        float spawnX = safeClampF(g_appState->companion->getX() + 70.0f, b.left + 40.0f, b.right - 90.0f);
                        float spawnY = safeClampF(g_appState->companion->getY() - 20.0f, b.top + 40.0f, b.bottom - 90.0f);
                        g_appState->toyController->spawnToy((ToyType)tType, spawnX, spawnY);
                        g_appState->config.toy_interaction_enabled = true;
                        g_appState->config.active_toy_type = tType;
                        g_appState->config.save();
                    }
                    break;
                case IDM_CLEAR_TOYS:
                    if (g_appState->toyController) {
                        g_appState->toyController->removeToy();
                        g_appState->config.active_toy_type = 0;
                        g_appState->config.save();
                    }
                    break;
                case IDM_CUR_LOOK:
                    if (g_appState->cursorController) g_appState->cursorController->setMode(CursorMode::LookAtCursor);
                    g_appState->config.cursor_interaction_enabled = true;
                    g_appState->config.cursor_mode = 1;
                    g_appState->config.save();
                    break;
                case IDM_CUR_FOLLOW:
                    if (g_appState->cursorController) g_appState->cursorController->setMode(CursorMode::FollowCursor);
                    g_appState->config.cursor_interaction_enabled = true;
                    g_appState->config.cursor_mode = 2;
                    g_appState->config.save();
                    break;
                case IDM_CUR_CHASE:
                    if (g_appState->cursorController) g_appState->cursorController->setMode(CursorMode::PlayfulChase);
                    g_appState->config.cursor_interaction_enabled = true;
                    g_appState->config.cursor_mode = 3;
                    g_appState->config.save();
                    break;
                case IDM_CUR_INSTANT:
                    if (g_appState->cursorController) g_appState->cursorController->setMode(CursorMode::InstantTrack);
                    g_appState->config.cursor_interaction_enabled = true;
                    g_appState->config.cursor_mode = 4;
                    g_appState->config.save();
                    break;
                case IDM_CUR_DISABLE:
                    if (g_appState->cursorController) g_appState->cursorController->setMode(CursorMode::Disabled);
                    g_appState->config.cursor_interaction_enabled = false;
                    g_appState->config.cursor_mode = 0;
                    g_appState->config.save();
                    break;
                case IDM_ACC_NONE:
                    g_appState->config.active_accessory = CatAccessory::None;
                    g_appState->config.save();
                    break;
                case IDM_ACC_TOPHAT:
                    g_appState->config.active_accessory = CatAccessory::TopHat;
                    g_appState->config.save();
                    break;
                case IDM_ACC_SUNGLASSES:
                    g_appState->config.active_accessory = CatAccessory::Sunglasses;
                    g_appState->config.save();
                    break;
                case IDM_ACC_PARTYHAT:
                    g_appState->config.active_accessory = CatAccessory::PartyHat;
                    g_appState->config.save();
                    break;
                case IDM_ACC_BEANIE:
                    g_appState->config.active_accessory = CatAccessory::WinterBeanie;
                    g_appState->config.save();
                    break;
                case IDM_ACC_BOWTIE:
                    g_appState->config.active_accessory = CatAccessory::Bowtie;
                    g_appState->config.save();
                    break;
                case IDM_ACC_CROWN:
                    g_appState->config.active_accessory = CatAccessory::Crown;
                    g_appState->config.save();
                    break;
                case IDM_SETTINGS: {
                    openSettingsWindow(hwnd, SettingsWindow::TAB_GENERAL);
                    break;
                }
                case IDM_ABOUT: AboutWindow::show(hwnd); break;
                case IDM_EXIT: PostQuitMessage(0); break;
            }
            // Bidirectional sync: keep Settings Window UI updated with tray context menu changes in real-time
            if (g_appState) {
                SettingsWindow::syncConfig(g_appState->config);
            }
            return 0;
        }

        case WM_CATO_FOREGROUND_CHANGED: {
            // Topmost assertion: respect user's Keep on Top preference (still keep on top while perched/climbing)
            if (g_appState && g_appState->hwndCat &&
                (g_appState->config.keep_on_top || g_appState->companion->isPerchedOnWindow() || g_appState->companion->isClimbingOrApproaching())) {
                SetWindowPos(g_appState->hwndCat, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                if (g_appState->hwndBubble && IsWindowVisible(g_appState->hwndBubble)) {
                    SetWindowPos(g_appState->hwndBubble, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                }
                if (g_appState->toyController && g_appState->toyController->getHwnd() && g_appState->toyController->isActive()) {
                    SetWindowPos(g_appState->toyController->getHwnd(), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                }
            }

            if (g_appState && g_appState->companion && g_appState->config.autonomous_enabled &&
                g_appState->companion->getMode() != PetMode::Sleeping &&
                g_appState->config.window_sitting_enabled &&
                (g_appState->companion->getMovementMode() == MovementMode::WindowSitting ||
                 g_appState->companion->getMovementMode() == MovementMode::RoamEverywhere) &&
                !g_appState->companion->isDragged() &&
                !g_appState->companion->isParachuting()) {

                // If Cato is ALREADY sitting/perched on a window OR actively climbing/approaching:
                // NEVER interrupt the climb or drop Cato to the floor!
                if (g_appState->companion->isPerchedOnWindow() || g_appState->companion->isClimbingOrApproaching()) {
                    HWND currentTarget = g_appState->companion->isPerchedOnWindow()
                        ? g_appState->companion->getSittingWindow()
                        : g_appState->companion->getClimbTargetHwnd();

                    // If the active window is the one we are climbing/perched on, update coordinates smoothly
                    HWND newFg = (HWND)wParam;
                    if (currentTarget != NULL && (newFg == currentTarget || GetForegroundWindow() == currentTarget)) {
                        RECT r;
                        if (WindowTracker::isWindowValidAndVisible(currentTarget, r)) {
                            float catH = (float)g_appState->companion->getRenderHeight();
                            float catW = (float)g_appState->companion->getRenderWidth();
                            float overlap = 4.0f * g_appState->companion->getScale();
                            DesktopBounds bounds = getMonitorBounds(hwnd, { (int)g_appState->companion->getX(), (int)g_appState->companion->getY() });
                            float targetY = std::max(bounds.top, (float)r.top - catH + overlap);
                            float targetX = (float)(r.left + r.right) / 2.0f;
                            if (IsZoomed(currentTarget)) {
                                targetX = safeClampF(targetX, bounds.left + 50.0f, bounds.right - catW - 140.0f);
                            } else {
                                targetX = safeClampF(targetX, (float)r.left + 20.0f, (float)r.right - catW - 20.0f);
                            }
                            g_appState->companion->updatePerchedWindowBounds(
                                currentTarget, targetX, targetY,
                                (float)r.left, (float)r.right,
                                (float)r.top, (float)r.bottom
                            );
                        }
                    }
                    return 0;
                }

                WindowLedge ledge;
                if (WindowTracker::getActiveWindowLedge({g_appState->hwndCat, g_appState->hwndBubble}, ledge)) {
                    if (!ledge.isFullscreen) {
                        float catH = (float)g_appState->companion->getRenderHeight();
                        float catW = (float)g_appState->companion->getRenderWidth();
                        float overlap = 4.0f * g_appState->companion->getScale();
                        DesktopBounds bounds = getMonitorBounds(hwnd, { (int)g_appState->companion->getX(), (int)g_appState->companion->getY() });
                        float targetX = ledge.topCenterX();
                        if (ledge.isMaximized) {
                            targetX = safeClampF(targetX, bounds.left + 50.0f, bounds.right - catW - 140.0f);
                        } else {
                            targetX = safeClampF(targetX, (float)ledge.rect.left + 20.0f, (float)ledge.rect.right - catW - 20.0f);
                        }
                        float targetY = std::max(bounds.top, ledge.topY() - catH + overlap);
                        g_appState->companion->approachWindow(
                            ledge.hwnd, targetX, targetY,
                            (float)ledge.rect.left, (float)ledge.rect.right,
                            (float)ledge.rect.top, (float)ledge.rect.bottom
                        );
                    }
                }
            }
            return 0;
        }

        case WM_CATO_PROMPT_AUTO_INSTALL: {
            if (MessageBoxW(hwnd, L"A verified Cato update is ready to install.\n\nClose Cato and install now?", L"Cato Auto-Update", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                if (g_appState && g_appState->updateManager && g_appState->updateManager->launchInstaller()) {
                    PostQuitMessage(0);
                }
            }
            return 0;
        }

        case WM_DESTROY: {
            WindowTracker::cleanupHooks();
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace cato

static bool writeBMP32(const std::wstring& path, const uint32_t* pixels, int width, int height) {
    BITMAPFILEHEADER bfh = {0};
    bfh.bfType = 0x4D42; // "BM"
    bfh.bfSize = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + width * height * 4;
    bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);

    BITMAPINFOHEADER bih = {0};
    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = width;
    bih.biHeight = -height; // Top-down
    bih.biPlanes = 1;
    bih.biBitCount = 32;
    bih.biCompression = BI_RGB;

    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    DWORD written = 0;
    WriteFile(hFile, &bfh, sizeof(bfh), &written, NULL);
    WriteFile(hFile, &bih, sizeof(bih), &written, NULL);
    WriteFile(hFile, pixels, width * height * 4, &written, NULL);
    CloseHandle(hFile);
    return true;
}

int WINAPI wWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE, _In_ LPWSTR lpCmdLine, _In_ int) {
    (void)lpCmdLine;
    using namespace cato;

    // CLI frame dump mode for verification and testing (writes to relative .\verification_screenshots\)
    if (wcsstr(GetCommandLineW(), L"--dump-frames")) {
        std::vector<uint32_t> buf(CatSpriteGenerator::SPRITE_WIDTH * CatSpriteGenerator::SPRITE_HEIGHT);
        std::wstring outDir = L"verification_screenshots";
        CreateDirectoryW(outDir.c_str(), NULL);

        auto dump = [&](const wchar_t* name, AnimState st, FacingDirection dir, uint64_t tk, float vy, bool perch, int parachute = 0, bool grounded = true) {
            CatSpriteGenerator::generateFrame(buf, st, dir, tk, vy, CatBreed::ClassicCato, perch, parachute, grounded);
            writeBMP32(outDir + L"\\" + name + L".bmp", buf.data(), CatSpriteGenerator::SPRITE_WIDTH, CatSpriteGenerator::SPRITE_HEIGHT);
        };

        dump(L"01_idle", AnimState::Idle, FacingDirection::Right, 0, 0.0f, false);
        dump(L"02_walk", AnimState::Walk, FacingDirection::Right, 0, 0.0f, false);
        dump(L"03_run", AnimState::Run, FacingDirection::Right, 0, 0.0f, false);
        dump(L"04_jump", AnimState::Jump, FacingDirection::Right, 0, -5.0f, false, 0, false);
        dump(L"05_fall", AnimState::Falling, FacingDirection::Right, 0, 5.0f, false);
        dump(L"06_land", AnimState::Land, FacingDirection::Right, 0, 0.0f, false);
        dump(L"07_sit", AnimState::Sit, FacingDirection::Right, 0, 0.0f, false);
        dump(L"08_perched", AnimState::Perched, FacingDirection::Right, 0, 0.0f, true);
        dump(L"09_sleep", AnimState::Sleep, FacingDirection::Right, 0, 0.0f, false);
        dump(L"10_wake", AnimState::Wake, FacingDirection::Right, 0, 0.0f, false);
        dump(L"11_scratch", AnimState::Scratch, FacingDirection::Right, 0, 0.0f, false);
        dump(L"12_groom", AnimState::Groom, FacingDirection::Right, 0, 0.0f, false);
        dump(L"13_play", AnimState::Play, FacingDirection::Right, 0, 0.0f, false);
        dump(L"14_climbing", AnimState::Climbing, FacingDirection::Right, 0, 0.0f, false);
        dump(L"15_approaching", AnimState::ApproachingWindow, FacingDirection::Right, 0, 0.0f, false);
        dump(L"16_petting", AnimState::Petting, FacingDirection::Right, 0, 0.0f, false);
        dump(L"17_dragged", AnimState::Dragged, FacingDirection::Right, 0, 0.0f, false);
        dump(L"18_parachute_jump", AnimState::ParachuteJump, FacingDirection::Right, 0, 1.35f, false, 4);

        auto dumpAcc = [&](const wchar_t* name, CatAccessory acc) {
            CatSpriteGenerator::generateFrame(buf, AnimState::Idle, FacingDirection::Right, 0, 0.0f, CatBreed::ClassicCato, false, 0, true, 1.0f, 0, 0.0f, 0.0f, nullptr, 0, 0, false, acc);
            writeBMP32(outDir + L"\\" + name + L".bmp", buf.data(), CatSpriteGenerator::SPRITE_WIDTH, CatSpriteGenerator::SPRITE_HEIGHT);
        };
        dumpAcc(L"19_acc_tophat", CatAccessory::TopHat);
        dumpAcc(L"20_acc_sunglasses", CatAccessory::Sunglasses);
        dumpAcc(L"21_acc_partyhat", CatAccessory::PartyHat);
        dumpAcc(L"22_acc_beanie", CatAccessory::WinterBeanie);
        dumpAcc(L"23_acc_bowtie", CatAccessory::Bowtie);
        dumpAcc(L"24_acc_crown", CatAccessory::Crown);

        // Also test and export rendered frames through GLRenderer across all scales (1x, 2x, 3x, 4x)
        float scales[] = { 1.0f, 2.0f, 3.0f, 4.0f };
        const wchar_t* scaleNames[] = { L"1x_compact", L"2x_normal", L"3x_large", L"4x_giant" };
        for (int i = 0; i < 4; ++i) {
            float s = scales[i];
            int sw = (int)(CatSpriteGenerator::SPRITE_WIDTH * s);
            int sh = (int)(CatSpriteGenerator::SPRITE_HEIGHT * s);
            GLRenderer gl(sw, sh);
            gl.init();

            auto renderAndSave = [&](const wchar_t* pName, AnimState st, uint64_t tk, float vy, bool pch, int parachute = 0, bool grounded = true) {
                CatSpriteGenerator::generateFrame(buf, st, FacingDirection::Right, tk, vy, CatBreed::ClassicCato, pch, parachute, grounded);
                gl.beginFrame();
                gl.renderSprite(buf.data(), CatSpriteGenerator::SPRITE_WIDTH, CatSpriteGenerator::SPRITE_HEIGHT, sw / 2.0f, (float)sh, s, false);
                std::vector<uint32_t> out(sw * sh, 0);
                gl.endFrame(out.data());
                writeBMP32(outDir + L"\\scale_" + scaleNames[i] + L"_" + pName + L".bmp", out.data(), sw, sh);
            };

            renderAndSave(L"idle", AnimState::Idle, 0, 0.0f, false);
            renderAndSave(L"walk", AnimState::Walk, 6, 0.0f, false);
            renderAndSave(L"run", AnimState::Run, 4, 0.0f, false);
            renderAndSave(L"jump", AnimState::Jump, 0, -4.0f, false, 0, false);
            renderAndSave(L"sleep", AnimState::Sleep, 0, 0.0f, false);
            renderAndSave(L"scratch", AnimState::Scratch, 0, 0.0f, false);
            renderAndSave(L"groom", AnimState::Groom, 8, 0.0f, false);
            renderAndSave(L"play", AnimState::Play, 0, 0.0f, false);
            renderAndSave(L"climb", AnimState::Climbing, 0, 0.0f, false);
            renderAndSave(L"parachute", AnimState::ParachuteJump, 0, 1.35f, false, 4);
        }

        return 0;
    }

    // 1. Initialize Logger
    Logger::init();
    Logger::logInfo("Starting Cato (Native C++20 / OpenGL Engine)...");

    // 2. Enable Per-Monitor V2 DPI awareness
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    // 3. Single Instance Mutex
    HANDLE hMutex = CreateMutexW(NULL, TRUE, L"CatoDesktopCatSingleInstanceCpp");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (hMutex) CloseHandle(hMutex);
        MessageBoxW(NULL, L"Cato is already running in your system tray!", L"Cato \u2014 Desktop Cat Companion", MB_OK | MB_ICONINFORMATION);
        return 0;
    }

    // Request 1 ms Windows timer resolution for silky-smooth 60 FPS frame pacing
    bool timerPeriodRaised = (timeBeginPeriod(1) == TIMERR_NOERROR);

    // 4. Load configuration
    AppConfig config = AppConfig::load();
    if (config.start_with_windows) {
        config.updateStartWithWindows();
    }

    // 5. Load App Icon & Register Window Classes
    HICON hIconBig = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    HICON hIconSm = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    if (!hIconBig) hIconBig = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!hIconSm) hIconSm = hIconBig;

    WNDCLASSEXW wcCat = {0};
    wcCat.cbSize = sizeof(WNDCLASSEXW);
    wcCat.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wcCat.lpfnWndProc = catWndProc;
    wcCat.hInstance = hInstance;
    wcCat.hIcon = hIconBig;
    wcCat.hIconSm = hIconSm;
    wcCat.lpszClassName = L"CatoPixelCatPetCpp";
    wcCat.hCursor = LoadCursorW(NULL, IDC_ARROW);
    RegisterClassExW(&wcCat);

    WNDCLASSEXW wcBubble = {0};
    wcBubble.cbSize = sizeof(WNDCLASSEXW);
    wcBubble.style = CS_HREDRAW | CS_VREDRAW;
    wcBubble.lpfnWndProc = bubbleWndProc;
    wcBubble.hInstance = hInstance;
    wcBubble.hIcon = hIconBig;
    wcBubble.hIconSm = hIconSm;
    wcBubble.lpszClassName = L"CatoSpeechBubbleCpp";
    wcBubble.hCursor = LoadCursorW(NULL, IDC_ARROW);
    RegisterClassExW(&wcBubble);

    // 6. Monitor Work Area Bounds
    POINT initPt = {0, 0};
    DesktopBounds bounds = getMonitorBounds(NULL, initPt);

    int catW = (int)std::round(Companion::BASE_WIDTH * config.scale);
    int catH = (int)std::round(Companion::BASE_HEIGHT * config.scale);

    int initX = (int)bounds.left + ((int)(bounds.right - bounds.left) - catW) / 2;
    int initY = (int)bounds.bottom - catH;

    // 7. Create Layered Windows
    DWORD exStyle = config.keep_on_top
        ? (WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED)
        : (WS_EX_TOOLWINDOW | WS_EX_LAYERED);

    HWND hwndCat = CreateWindowExW(
        exStyle,
        L"CatoPixelCatPetCpp",
        L"Cato",
        WS_POPUP,
        initX, initY, catW, catH,
        NULL, NULL, hInstance, NULL
    );

    if (hwndCat) {
        if (hIconBig) SendMessageW(hwndCat, WM_SETICON, ICON_BIG, (LPARAM)hIconBig);
        if (hIconSm) SendMessageW(hwndCat, WM_SETICON, ICON_SMALL, (LPARAM)hIconSm);
    }

    // Initialize foreground WinEventHook
    WindowTracker::initHooks(hwndCat, WM_CATO_FOREGROUND_CHANGED);

    HWND hwndBubble = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE,
        L"CatoSpeechBubbleCpp",
        L"Cato Reminder",
        WS_POPUP,
        initX, initY - EyeBreakManager::BUBBLE_HEIGHT - 4,
        EyeBreakManager::BUBBLE_WIDTH, EyeBreakManager::BUBBLE_HEIGHT,
        NULL, NULL, hInstance, NULL
    );

    if (hwndBubble) {
        if (hIconBig) SendMessageW(hwndBubble, WM_SETICON, ICON_BIG, (LPARAM)hIconBig);
        if (hIconSm) SendMessageW(hwndBubble, WM_SETICON, ICON_SMALL, (LPARAM)hIconSm);
    }

    // 8. Initialize App State
    g_appState = std::make_unique<AppState>();
    g_appState->config = config;
    g_appState->hwndCat = hwndCat;
    g_appState->hwndBubble = hwndBubble;
    g_appState->companion = std::make_unique<Companion>(bounds, config.scale, config.mode, config.movement_mode);
    g_appState->companion->setSpeedMultiplier(config.speed_multiplier);
    g_appState->companion->setRoamFrequency(config.roam_frequency);
    g_appState->companion->setJumpFrequency(config.jump_frequency);
    g_appState->companion->setIdleDurationMultiplier(config.idle_duration_multiplier);
    g_appState->companion->setAutonomousEnabled(config.autonomous_enabled);
    g_appState->companion->setRandomActivitiesEnabled(config.random_activities_enabled);
    g_appState->companion->setAutomaticWalkingEnabled(config.automatic_walking_enabled);
    g_appState->companion->setAutomaticJumpingEnabled(config.automatic_jumping_enabled);
    g_appState->companion->setParachuteJumpEnabled(config.parachute_jump_enabled);
    g_appState->companion->setIdleAnimationsEnabled(config.idle_animations_enabled);
    g_appState->companion->setDesktopRoamingEnabled(config.desktop_roaming_enabled);

    g_appState->emotionController = std::make_unique<EmotionController>();
    g_appState->emotionController->setEmotionsEnabled(config.emotions_enabled);
    g_appState->emotionController->setAutoEmotionsEnabled(config.auto_emotions_enabled);
    g_appState->emotionController->setEmotionIntensity(config.emotion_intensity);
    g_appState->emotionController->setEmotionDurationSecs(config.emotion_duration_secs);
    g_appState->emotionController->setManualEmotion(config.manual_emotion);

    g_appState->cursorController = std::make_unique<CursorInteractionController>();
    g_appState->cursorController->setMode(config.cursor_interaction_enabled ? (CursorMode)config.cursor_mode : CursorMode::Disabled);
    g_appState->cursorController->setFollowDistance(config.cursor_min_distance);
    g_appState->cursorController->setSensitivity(config.cursor_sensitivity);

    g_appState->toyController = std::make_unique<ToyInteractionController>();
    g_appState->toyController->init(hInstance, hwndCat);
    g_appState->toyController->setAutoInteractionEnabled(config.auto_toy_interaction);
    g_appState->toyController->setInteractionFrequency(config.toy_interaction_frequency);
    g_appState->toyController->setPhysicsEnabled(config.toy_physics_enabled);
    g_appState->toyController->setBounceIntensity(config.toy_bounce_intensity);
    // Toys are on-demand interactive props. They are NEVER auto-spawned on startup.

    g_appState->skinManager = std::make_unique<SkinManager>();
    g_appState->skinManager->init();
    g_appState->skinManager->setCustomSkinsEnabled(config.custom_skins_enabled);
    if (!config.active_custom_skin.empty()) {
        g_appState->skinManager->setActiveSkin(config.active_custom_skin);
    }

    g_appState->dayNightController = std::make_unique<DayNightController>();
    g_appState->dayNightController->setEnabled(config.day_night_enabled);
    g_appState->dayNightController->setMode((DayNightMode)config.day_night_mode);
    g_appState->dayNightController->setDayStartHour(config.day_start_hour);
    g_appState->dayNightController->setNightStartHour(config.night_start_hour);
    g_appState->dayNightController->setNightBehaviorAdjustmentsEnabled(config.night_behavior_adjustments);
    g_appState->dayNightController->setNightSleepBehaviorEnabled(config.night_sleep_behavior);
    g_appState->dayNightController->setNightVisualEffectsEnabled(config.night_visual_effects);

    g_appState->updateManager = std::make_unique<UpdateManager>();
    g_appState->updateManager->setAutoCheckEnabled(config.auto_update_check);
    g_appState->updateManager->setNotifyOnUpdateEnabled(config.notify_on_update);
    g_appState->updateManager->setAutoDownloadEnabled(config.auto_download_updates);
    g_appState->updateManager->setAutoInstallEnabled(config.auto_install_updates);
    if (config.auto_update_check) {
        g_appState->updateManager->checkForUpdatesAsync(false);
    }

    g_appState->eyeBreak = std::make_unique<EyeBreakManager>(config.eye_breaks_enabled, config.eye_break_interval_secs, config.eye_break_duration_secs);
    g_appState->eyeBreak->setSoundEnabled(config.sound_enabled);

    // Initialize Sound System
    SoundSystem::init();
    SoundSystem::setMasterEnabled(config.sound_enabled);
    SoundSystem::setVolume(config.volume);
    SoundSystem::setActivityEnabled(SoundType::Meow, config.sound_meow_enabled);
    SoundSystem::setActivityEnabled(SoundType::Purr, config.sound_purr_enabled);
    SoundSystem::setActivityEnabled(SoundType::Chirp, config.sound_playful_enabled);
    SoundSystem::setActivityEnabled(SoundType::Swat, config.sound_playful_enabled);
    SoundSystem::setActivityEnabled(SoundType::Jump, config.sound_jump_enabled);
    SoundSystem::setActivityEnabled(SoundType::Hiss, config.sound_annoyed_enabled);
    SoundSystem::setActivityEnabled(SoundType::Snore, config.sound_sleep_enabled);
    SoundSystem::setActivityEnabled(SoundType::Reminder, config.sound_reminder_enabled);

    // Welcoming gentle meow on startup
    SoundSystem::play(SoundType::Meow);

    g_appState->catSurface = std::make_unique<LayeredSurface>(catW, catH);
    g_appState->bubbleSurface = std::make_unique<LayeredSurface>(EyeBreakManager::BUBBLE_WIDTH, EyeBreakManager::BUBBLE_HEIGHT);

    g_appState->glRenderer = std::make_unique<GLRenderer>(catW, catH);
    if (!g_appState->glRenderer->init()) {
        Logger::logError("Warning: GLRenderer failed to initialize WGL context.");
    }

    g_appState->spriteBuffer.resize(CatSpriteGenerator::SPRITE_WIDTH * CatSpriteGenerator::SPRITE_HEIGHT, 0);
    g_appState->bubbleBuffer.resize(EyeBreakManager::BUBBLE_WIDTH * EyeBreakManager::BUBBLE_HEIGHT, 0);
    g_appState->renderedPixels.resize(catW * catH, 0);

    HICON hTrayIcon = hIconSm ? hIconSm : hIconBig;
    g_appState->trayIcon = std::make_unique<TrayIcon>(hwndCat, hTrayIcon, L"Cato — Desktop Cat Companion");

    // 9. Show Cat Window and Start Timer (16 ms for 60 FPS, 33 ms for Retro 30 FPS)
    g_appState->isHidden = config.is_hidden;
    if (g_appState->isHidden) {
        LONG_PTR hiddenEx = GetWindowLongPtr(hwndCat, GWL_EXSTYLE);
        SetWindowLongPtr(hwndCat, GWL_EXSTYLE, hiddenEx | WS_EX_TRANSPARENT);
    }
    ShowWindow(hwndCat, SW_SHOWNOACTIVATE);
    int initialTimerMs = (config.anim_quality.find("30") != std::string::npos) ? 33 : 16;
    SetTimer(hwndCat, 1, initialTimerMs, NULL);

    Logger::logInfo("Cato native C++ / OpenGL message loop starting.");

    // 10. Win32 Message Loop
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (HWND hSet = SettingsWindow::getOpenHwnd()) {
        DestroyWindow(hSet);
    }
    WindowTracker::cleanupHooks();
    g_appState.reset();
    SoundSystem::shutdown();

    if (timerPeriodRaised) {
        timeEndPeriod(1);
    }

    if (hMutex) {
        CloseHandle(hMutex);
    }

    return 0;
}
