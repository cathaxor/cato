# CATO v1.3.2 — SMOOTH GLASS UI & FINAL HARDENING EDITION

## 🐾 Release Overview
- **Tag**: `v1.3.2`
- **Release Title**: `Cato v1.3.2 — Smooth Glass UI & Final Hardening Release`
- **Release Date**: December 15, 2026
- **Developer**: Abdur Rahaman Abdulla (CatHaxor)
- **Target OS**: Windows 10 / 11 (64-bit)
- **Tech Stack**: Native C++20, Win32 API, Hardware-Accelerated OpenGL (+ CPU Software Fallback), MultiThreaded MSVC Static Runtime (`/MT`)
- **Status**: **VERIFIED & RELEASE READY** (0 `/W4` Warnings, 0 MSVC `/analyze` Project Warnings, 64/64 Frame Dumps + Live UI Verified)

---

## ✨ What's New in v1.3.2 — Smoothness Overhaul, Modern Glass UI & Final Bug Fixes

### 1. ⚡ Silky-Smooth 60 FPS Motion & Zero-Churn Performance
- **1 ms Windows Timer Resolution**: Requests `timeBeginPeriod(1)` on startup and restores cleanly with `timeEndPeriod(1)` on exit, eliminating default 15.625 ms Windows timer jitter for locked 60 FPS animation pacing.
- **Reduced DWM Compositor Overhead**: Throttled periodic `HWND_TOPMOST` re-assertion from 15×/sec to ~2×/sec (while preserving instant elevation on every foreground change via `WinEventHook`).
- **Symmetric Multi-Monitor Rendering**: Switched window coordinates to `std::lround` so gliding across negative secondary-monitor coordinates has zero 1-pixel truncation stutter.
- **Mid-Air Dismount & Floor-Drop Gravity Fix**: Re-engages gravity seamlessly if Cato dismounts from a perched window (`Run` / `Walk`) or if the monitor work-area floor drops (taskbar hide / taller display), plus replaced the final raw `std::clamp` with `safeClamp`.

### 2. 🎨 Modern Glass UI Upgrade (Settings & About)
- **True-RGB Theme Palettes Fixed**: Corrected RGB/BGR swapped `COLORREF`s across all 4 themes (`Pixel Dark`, `Pixel Light`, `Midnight Blue`, `Cyberpunk Neon`) with synchronized dark/light Windows titlebars applied before showing windows.
- **Live Animated Companion & Custom Skin Preview**: Added an animated preview stage in **Skins & Looks** that renders breeds, accessories, opacity, night tint, AND validated custom PNG skins in real time, plus an Installed Custom Skins picker with `Refresh Skins`.
- **Smooth Inertia Scrolling & Full Polish**: Added eased 60 FPS mouse-wheel, track-click, and keyboard (`Up`/`Down`/`PgUp`/`PgDn`/`Home`/`End`) scrolling with auto-stop idle timer, instant scroll-clamp repaint on resize, glowing active tab indicator, `IDC_HAND` hover cursors, emerald live status bar with active theme/FPS pill, and zero sidebar footer overlap.
- **All 11 Previously Missing Settings Controls Rendered**: Exposed `Only Follow When Visible`, `Emotion Duration`, `Day/Night Start Hours`, and `Idle Animations`, and cleaned up 15 dead control IDs (0 unrendered/dead controls).
- **Theme-Synced Glass About Dialog**: Rebuilt `About Cato` with theme-aware glass cards, custom hover buttons, DPI scaling, and `DT_NOPREFIX` (`Play & be happy :)`).

### 3. 🛡️ Second- & Third-Pass Audit Hardening
- **CPU Software Renderer Fallback**: `GLRenderer` automatically falls back to crisp nearest-neighbor CPU compositing when WGL/OpenGL context creation fails (e.g., RDP/VM environments).
- **Crash-Safe Atomic Config Saves**: `AppConfig::save()` writes to a temporary file and atomically swaps via `MoveFileExW(..., MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)` and properly strips outer JSON quotes.
- **Hardened Updater & Batch Helper**: Validates HTTP `200` status codes (preventing HTTP 403 rate limits from falsely reporting "Up to Date"), adds 20-second download timeouts, removes `/V:ON` delayed expansion in the batch helper so `!` in paths never corrupts updates, and defers auto-install prompts via `WM_CATO_PROMPT_AUTO_INSTALL` (no modal nesting inside `WM_TIMER`).
- **Clean Lifetimes & Zero Static Analysis Defects**: Fixed MSVC `/analyze` null checks in `window_surface.cpp`, checked `CoCreateInstance` `HRESULT` in `skin_manager.cpp`, fixed Escape-commits-canceled-edit & scroll-floating `EDIT` via `closeInlineEdit`, fixed `CursorInteractionController` `(0,0)` sentinel with `m_hasLastCursorPos`, fixed UTF-8 process-name logging, and added clean `SettingsWindow` teardown on exit.

---

## 🌟 What's New in v1.3.0

### 1. 🎩 Custom Wearable Accessories (Hats & Glasses)
Cato now features **6 handcrafted pixel-art wearable accessories** with state-adaptive head, eye, and collar alignment across all poses and locomotion states:
1. **🎩 Top Hat (`TopHat`)**:
   - Classic gentleman / magician black top hat.
   - Detailed with a rich ruby crimson ribbon band and polished gold center buckle clasp.
   - Sits squarely on the crown of Cato's head between the ears with a silk reflection highlight.
2. **🕶️ Sunglasses (`Sunglasses`)**:
   - Ultra-cool pixel shades / thug life sunglasses.
   - Deep jet-black tinted lenses with a diagonal white reflection glint and sleek nose bridge.
   - Adapts to Cato's eye level in walking, running, perching, and idling states.
3. **🥳 Party Hat (`PartyHat`)**:
   - Colorful celebration cone party hat with vibrant cyan, yellow, pink, and emerald stripes.
   - Features an **animated golden tassel/pom-pom** on the tip that sparkles as Cato moves.
4. **❄️ Winter Beanie (`WinterBeanie`)**:
   - Cozy warm holiday red knit winter beanie with white snowflake cross stitches.
   - Finished with a folded ribbed cream-white rim and a fluffy pom-pom on top.
5. **🎀 Bowtie (`Bowtie`)**:
   - Dapper crimson red bowtie attached to Cato's collar/chest.
   - Decorated with ruby wing highlights and a sparkling gold clasp.
6. **👑 Royal Crown (`Crown`)**:
   - Regal imperial golden crown with three peaks (tall center peak).
   - Inlaid with three gleaming gemstones: **Ruby** in the center, **Sapphire** on the left, and **Emerald** on the right.
   - Periodic sparkle shimmer animation highlights its royal shine!

#### How to Equip Accessories:
- **System Tray Context Menu**: Right-click Cato or tray icon -> **Accessories ▸** submenu with live checkmarks:
  - `None (Natural)`
  - `🎩 Top Hat`
  - `🕶️ Sunglasses`
  - `🥳 Party Hat`
  - `❄️ Winter Beanie`
  - `🎀 Bowtie`
  - `👑 Royal Crown`
- **Modern Settings Interface**: Open **Settings...** -> **Appearance** tab -> **Custom Wearable Accessories** button group. Every change applies live instantly with 0 latency and persists to `%APPDATA%\Cato\settings.json`.

---

### 2. 🪂 Emergency Parachute Descent on Window Close / Minimize
- **Automatic Vanishing Surface Detection**: When Cato is lounging or perched on top of any browser tab, editor, or application window, and you close or minimize that window, Cato instantly detects the vanishing surface.
- **Mid-Air Parachute Blossom**: Instead of falling awkwardly or snapping, Cato immediately blossoms its emergency parachute overhead, lets out an alert meow/jump sound, and flashes a surprised expression (`CatEmotion::Surprised` 🙀).
- **Graceful Desktop Floor Gliding & Rest**: Cato glides smoothly downward with gentle aerodynamic sway directly towards the desktop taskbar floor (`desktopFloor`), safely lands, packs the parachute away, and curls up into a peaceful sitting pose (`AnimState::Sit`) on your desktop floor.

---

### 3. 🖱️ Lifelike Cursor Trailing & Organic Locomotion ("Picone Picone Asbe")
- **Motion-Vector Wake Trailing**: Cato trails naturally behind in the wake of the cursor motion vector (`desiredTrail = cursorPos - normCursorVelocity * trailDistance`). Clicks and desktop interaction remain 100% unimpeded via `HTTRANSPARENT`.
- **Dynamic Feline Gait Switching ("Aste Aste Haita" vs "Douray")**:
  - **Gentle Walking (`AnimState::Walk`)**: Relaxed 4-frame alternate foot pacing (1.8 to 4.2 px/frame) when following closely (`dist <= 95px`) or during subtle pointer adjustments.
  - **Agile Sprinting (`AnimState::Run`)**: High-energy sprint (up to 26 px/frame) with speed streaks when the cursor dashes across screens or multi-monitor setups.
- **Organic Newtonian Steering**: Smooth velocity steering curves (`accelRate = 0.18f / 0.26f`) create natural, rounded feline turns with inertia and momentum.
- **Attentive Resting & Automatic Sitting**: Decelerates smoothly to a stop (`AnimState::Idle`), and curls up into a peaceful sitting pose (`AnimState::Sit`) after 1.2s of mouse inactivity. Leaps up immediately the moment the mouse moves again!

---

### 4. 🔊 Procedural Cat Sound System with Granular Activity Toggles
- **Built-in Procedural Audio Synthesizer**: Generates authentic 16-bit 44.1kHz mono PCM WAV buffers in-memory with zero external DLL dependencies (using Windows `winmm.lib` / `PlaySoundW` with `SND_ASYNC | SND_MEMORY`).
- **8 Distinct Activity Sounds**:
  - **Meow**: Gentle friendly vocal greeting on petting, click, startup, or tray command.
  - **Purr**: Soft rhythmic vibrating purr triggered when the cursor hovers over Cato or while lounging.
  - **Playful Chirp**: High-pitched energetic chirp emitted during playful cursor chases and toy batting.
  - **Toy Swat**: Crisp percussion impact swoosh when batting yarn balls, bouncing balls, feathers, or laser dots.
  - **Agile Jump**: Swift airy swoosh on vertical leaps, window climbing, and parachute jumps.
  - **Grumpy Hiss / Grumble**: Annoyed raspy hiss when dragged abruptly across the desktop.
  - **Sleep Snoring**: Cozy micro-snore sound emitted during sleep cycles.
  - **Reminder Chime**: Harmonic focus break alert for 20-20-20 eye strain reminder.
- **Granular Controls in Settings GUI & System Tray**:
  - Individual ON/OFF switches for every single activity sound type.
  - Master volume slider / selector (Mute, 30%, 70%, 100%) with real-time waveform amplitude scaling.
  - Inline **"▶ Test"** preview buttons for every sound effect.
  - **Custom Sound Override Support**: Drop custom `.wav` files into `%APPDATA%\Cato\sounds\` to replace procedural sounds.

---

### 5. 🧸 Interactive Desktop Toy Physics
- **4 Physical Desktop Toys**: `Yarn Ball`, `Red Bouncy Ball`, `Feather Wand`, and `Laser Dot`.
- Dedicated layered toy window with floor gravity, bounce damping, momentum throws, and multi-monitor canvas support.

---

### 6. 🪟 Window Ledge Sitting, Perching & Anti-Drop Protection
- Unbreakable `HWND_TOPMOST` assertion ensures Cato remains visible over foreground applications, games, and browser windows.
- Stable window perching: Cato detects active window title bars, climbs gracefully, and stays perched without plummeting or resetting when apps are switched or clicked.

---

### 7. 💖 7-Emotion Reactive Expression System
- Centralized `EmotionController` with 7 reactive emotional states:
  - `Happy` (floating hearts, purring, petting)
  - `Curious` (question mark observing nearby cursor and toys)
  - `Sleepy` (gentle `Zzz` micro-breathing, late night hours)
  - `Excited` (sparkles, chasing toys, high-energy leaps)
  - `Annoyed` (anger marks, rapid dragging)
  - `Relaxed` (musical notes, baseline contentment)
  - `Surprised` (exclamation, parachute deployment, sudden window close)
- Automatic natural mood transitions with decay and cooldown guards.

---

### 8. 🎨 Modern Glass Acrylic Settings Interface
- Frosted dark obsidian glass card design with 1px specular reflection top rim and Windows 11 Acrylic / Mica backdrop support.
- 11 categorized tabs covering every aspect of Cato's personality, physics, appearance, accessories, and audio.
- Bidirectional real-time synchronization between System Tray and Settings GUI.

---

### 9. 🚀 Complete Update Center
- Direct GitHub Releases API integration with semantic version comparison (`v1.3.0`).
- Live animated download progress bar with 120ms UI refresh timer.
- Direct Inno Setup executable updater support (`Cato-v1.3.0-Setup-x64.exe` / `Cato.exe`).

---

### 10. 🖥️ Full Multi-Monitor & Dual-Monitor Support
- Seamless cross-monitor roaming across the entire desktop virtual canvas (`SM_XVIRTUALSCREEN`, `SM_CXVIRTUALSCREEN`).
- Dynamic floor positioning (`getDesktopFloorAt`) anchors Cato smoothly to each display's work area taskbar without boundary hitches.

---

## 🛠 Hard Security & Stability Audit Fixes (Final Release Build)

- **Audio Use-After-Free Fixed**: `SoundSystem` stops active async `PlaySoundW(SND_MEMORY | SND_ASYNC)` playback under mutex before regenerating PCM buffers on volume changes, and enforces the Reminder Chime toggle properly.
- **Thread-Safe & Verified Updater**: Added mutex synchronization across `UpdateManager`, implemented fail-closed SHA-256 verification against `SHA256SUMS.txt` + PE header validation, fixed `*Setup*.exe` asset matching, and hardened UTF-8 batch updater escaping (`chcp 65001` + retry cap).
- **C++20 `std::clamp` UB Eliminated**: Guarded all window/screen coordinate clamps against `lo > hi` on narrow windows and 3x–4x scales.
- **Lock-Free Crash Logger & Log Rotation**: Replaced mutex/heap allocations inside `SetUnhandledExceptionFilter` with direct `CreateFileW`/`WriteFile` output and added 2 MB log rotation.
- **Graphics & Custom Skin Fixes**: Wired custom PNG sprite sheet rendering and cursor pupil gaze (`lookDx`/`lookDy`), fixed exact palette breed remapping (preserving white muzzle/paws & pink ears), fixed accessory `headRow` detection before particle rendering, fixed premultiplied alpha clamping in night tint, and removed unintended `Zzz` on awake perched cats.
- **Physics & Multi-Monitor Fixes**: Fixed infinite climbing/walking oscillation at 2.0x+ speed multipliers, prevented hover petting from freezing mid-air states, restored walking gait in default `FollowCursor` mode, fixed vertically stacked monitor floor detection & multi-monitor speech bubble clamping, and synced parachute window-landing bounds.
- **Real-Time 20-20-20 Eye Break & Interactive Toys**: Decoupled eye-break clock from FPS via `GetTickCount64()` (accurate at both 60 FPS and 30 FPS), added `Prompting` state (`Later` / `Take Break`) with crisp 4×5 readable pixel text, made `LaserDot` click-through (`WS_EX_TRANSPARENT` / `HTTRANSPARENT`), and fixed manual toy throwing physics + `WM_CAPTURECHANGED`.
- **UI, Config & Release Hygiene**: Fixed `HICON`/memory leaks in Settings & About, fixed RGB/BGR `COLORREF` colors in About, wired all previously inactive toggles (`auto_download_updates`, `auto_install_updates`, `notify_on_update`, `night_behavior_adjustments`, `toy_interaction_frequency`, `cursor_only_when_visible`), added JSON escaping/clamping & UTF-8 pet name support, fixed `SkinManager` COM refcount & path-traversal checks, bumped `cato.rc` to `1.3.0.0`, removed hardcoded local paths, and added `LICENSE` + `.gitignore`.

---

## 📦 Verified Release Artifacts & SHA-256 Checksums

| Artifact File | Description | Size | SHA-256 Checksum |
| :--- | :--- | :---: | :--- |
| **`Cato-v1.3.2-Setup-x64.exe`** | Official Inno Setup Windows Installer | **2,926.7 KB** | `F59111A419BDDF8895E90FA86CB47A1CAD3D16AE0FB12C25415CF7E9754C2C1B` |
| **`Cato-v1.3.2-Portable-x64.zip`** | Standalone Portable Archive Package | **794.6 KB** | `55EE80D28BF0F26DF56A96E73BAB06DA3F880B0F3E088467BF2782687C22E593` |
| **`Cato.exe`** | Standalone Production Binary | **1,219.0 KB** | `94529C68DFD75D2C429E553B1459D36F31D57F3C6945E6F0395261D16EF782BA` |

---

## 🚀 How to Install & Run

### Option 1: Official Windows Installer (Recommended)
1. Download **`Cato-v1.3.2-Setup-x64.exe`**.
2. Run the installer (requires no administrator rights; installs cleanly to `%LOCALAPPDATA%\Programs\Cato\`).
3. Cato will start automatically and create desktop and start menu shortcuts.

### Option 2: Portable Archive (Zero Installation)
1. Download **`Cato-v1.3.2-Portable-x64.zip`**.
2. Extract the archive into any folder.
3. Run **`Cato.exe`**. User settings are saved in `%APPDATA%\Cato\settings.json`.
