# Cato — The Living Desktop Companion (C++20 / Win32 / OpenGL)

<div align="center">

![Cato Banner](resources/cato.ico)

**Cato** is an adorable, high-performance, pixel-art desktop cat companion natively engineered in **C++20** using the **Windows API (Win32)** and hardware-accelerated **OpenGL**. Cato roams smoothly across your desktop, trails naturally behind your mouse cursor, climbs and perches on active application window ledges, swats bouncing toys, purrs, meows, and promotes healthy vision with interactive 20-20-20 screen-time reminders.

[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20(x64)-0078D6?style=flat-square&logo=windows)](https://github.com/cathaxor/cato)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=c%2B%2B)](https://en.cppreference.com/w/cpp/20)
[![OpenGL](https://img.shields.io/badge/Graphics-OpenGL%20Hardware%20Accelerated-5586A4?style=flat-square&logo=opengl)](https://www.opengl.org/)
[![Version](https://img.shields.io/badge/Version-1.3.2%20Stable-success?style=flat-square)](https://github.com/cathaxor/cato/releases)
[![License](https://img.shields.io/badge/License-MIT-green?style=flat-square)](LICENSE)

*"Play & be happy :)"*

[**Download Installer (Setup.exe)**](https://github.com/cathaxor/cato/releases) • [**Download Portable ZIP**](https://github.com/cathaxor/cato/releases) • [**Documentation**](#table-of-contents)

</div>

---

## Developer & Project Information

- **Developer**: Abdur Rahaman Abdulla (CatHaxor)
- **GitHub**: [@cathaxor](https://github.com/cathaxor)
- **Repository**: [cathaxor/cato](https://github.com/cathaxor/cato)
- **Official Website**: [cathaxor.com](https://cathaxor.com)
- **Operating System**: Windows 10 / Windows 11 (64-bit)
- **Architecture**: Native C++20, Win32 API, OpenGL, MultiThreaded Static Runtime (`/MT`)

---

## Table of Contents

- [Key Features](#key-features)
  - [1. Custom Wearable Accessories (Hats & Glasses)](#1-custom-wearable-accessories-hats--glasses)
  - [2. Lifelike Cursor Trailing & Locomotion](#2-lifelike-cursor-trailing--locomotion)
  - [3. Procedural Cat Sound System](#3-procedural-cat-sound-system)
  - [4. Desktop Toy Physics](#4-desktop-toy-physics)
  - [5. Automatic Window Ledge Sitting & Climbing](#5-automatic-window-ledge-sitting--climbing)
  - [6. Emotion & Reactive Expression System](#6-emotion--reactive-expression-system)
  - [7. 32-Pose Pixel Artwork & 6 Cat Breeds](#7-32-pose-pixel-artwork--6-cat-breeds)
  - [8. Modern Glass Acrylic Settings Interface](#8-modern-glass-acrylic-settings-interface)
  - [9. Complete Update Center](#9-complete-update-center)
  - [10. Multi-Monitor & Dual-Screen Support](#10-multi-monitor--dual-screen-support)
  - [11. 20-20-20 Vision Health Reminders](#11-20-20-20-vision-health-reminders)
- [Download & Installation](#download--installation)
- [Release Checksums (SHA-256)](#release-checksums-sha-256)
- [Building from Source](#building-from-source)
- [Configuration & Customization](#configuration--customization)
- [License](#license)

---

## Key Features

### 1. Custom Wearable Accessories (Hats & Glasses)
Cato supports **6 custom handcrafted wearable accessories** with state-adaptive head, eye, and collar tracking across all poses (Idle, Walk, Run, Jump, Climb, Perch, Sleep, Petting, Dragged, Parachute):
- 🎩 **Top Hat (`TopHat`)**: Classic gentleman / magician black silk top hat with a rich ruby crimson ribbon band and polished gold center buckle clasp.
- 🕶️ **Sunglasses (`Sunglasses`)**: Ultra-cool pixel shades / thug life sunglasses with jet-black tinted lenses, white specular reflection glint, and nose bridge.
- 🥳 **Party Hat (`PartyHat`)**: Festive celebration cone with vibrant cyan, pink, yellow, and emerald stripes, finished with an animated sparkling golden tassel/pom-pom.
- ❄️ **Winter Beanie (`WinterBeanie`)**: Cozy red knit winter beanie with white snowflake cross embroidery, folded ribbed cream-white rim, and fluffy pom-pom.
- 🎀 **Bowtie (`Bowtie`)**: Dapper crimson bowtie attached to Cato's collar with flaring wings and gold center clasp.
- 👑 **Royal Crown (`Crown`)**: Imperial golden crown with 3 regal peaks, inlaid with Ruby, Sapphire, and Emerald gemstones, featuring a periodic royal shimmer animation!
- **Equip & Switch Anytime**: Select accessories instantly via the **Accessories ▸** System Tray context menu or via the **Appearance** tab in Settings with live real-time preview!

### 2. Lifelike Cursor Trailing & Locomotion
- **Motion-Vector Wake Trailing**: Cato runs smoothly in the wake behind the cursor motion vector (`desiredTrail = cursorPos - normCursorVelocity * trailDistance`), never obstructing the cursor tip or interfering with clicks.
- **Dynamic Feline Gait Switching**:
  - **Gentle Walking (`AnimState::Walk`)**: Relaxed 4-frame foot pacing (1.8 to 4.2 px/frame) when trailing closely (`dist <= 95px`) or during subtle pointer movements.
  - **Agile Sprinting (`AnimState::Run`)**: High-energy sprint (up to 26 px/frame) with speed streaks when the cursor dashes across monitors.
- **Organic Newtonian Steering**: Curved velocity interpolation (`accelRate = 0.18f / 0.26f`) yields smooth feline turns with real momentum, inertia, and zero jerky teleportation.
- **Attentive Resting & Automatic Sitting**: Decelerates smoothly to a stop (`AnimState::Idle`), and curls up into a peaceful sit (`AnimState::Sit`) after 1.2s of mouse inactivity.
- **Non-Blocking Click Pass-Through**: Full `HTTRANSPARENT` alpha hit-testing guarantees clicks pass cleanly through Cato.

### 3. Procedural Cat Sound System
- **Zero-Dependency In-Memory Synthesizer**: Generates authentic 16-bit 44.1kHz mono PCM WAV buffers in-memory via `winmm.lib` / `PlaySoundW`.
- **8 Distinct Activity Sounds**:
  - `Meow`: Friendly vocal greeting on petting, click, startup, or tray command.
  - `Purr`: Rhythmic vibrating purr while hovering over Cato or resting.
  - `Playful Chirp`: Energetic chirp during cursor chases and toy batting.
  - `Toy Swat`: Crisp percussion swoosh when batting yarn, balls, or lasers.
  - `Agile Jump`: Swift airy swoosh on acrobatic vertical leaps.
  - `Grumpy Hiss`: Annoyed raspy hiss when dragged abruptly across the desktop.
  - `Sleep Snoring`: Gentle micro-snore emitted during sleep cycles.
  - `Reminder Chime`: Harmonic focus alert for the 20-20-20 vision reminder.
- **Granular Controls & Custom WAV Overrides**: Individual ON/OFF switches for each sound, master volume slider (Mute, 30%, 70%, 100%), inline test preview buttons, and custom `.wav` override support in `%APPDATA%\Cato\sounds\`.

### 4. Desktop Toy Physics
- **4 Interactive Toys**:
  - `Yarn Ball`: Classic rolled yarn with soft rolling resistance and momentum swatting.
  - `Red Bouncy Ball`: High-elasticity bouncy rubber ball with gravity and floor dampening.
  - `Feather Wand`: Lightweight floating feather toy that sways in the air.
  - `Laser Dot`: Playful red laser dot that darts alongside the mouse cursor.
- **Interactive Swatting & Batting**: Drag and throw toys with mouse momentum, or watch Cato autonomously stalk and pounce!

### 5. Automatic Window Ledge Sitting, Climbing & Parachute Escape
- Real-time window title bar detection using `DwmGetWindowAttribute(DWMWA_EXTENDED_FRAME_BOUNDS)`.
- Cato approaches window borders, climbs up vertically, and lounges on the upper title bar.
- Moves synchronously with application windows during dragging and resizing.
- **Emergency Parachute Descent**: If an app window is closed or minimized while Cato is perched on top, Cato instantly blossoms its parachute, lets out an alert meow/jump sound with a surprised expression (🙀), glides safely down to the taskbar floor, and curls up to sit comfortably.
- **Always-On-Top Guarantee**: Unbreakable `HWND_TOPMOST` elevation ensures Cato is never buried by foreground apps.

### 6. Emotion & Reactive Expression System
- Centralized `EmotionController` with 7 reactive emotional states:
  - `Happy`: Purring, heart particles `♥` on petting or treats.
  - `Curious`: Head tilt, question marks `?` observing nearby cursor or toys.
  - `Sleepy`: Gentle micro-breathing with `Zzz` particles during late hours or idling.
  - `Excited`: Sparkles `✨` during cursor sprints and toy chases.
  - `Annoyed`: Pouting expression `😾` if yanked or dragged too fast.
  - `Relaxed`: Musical notes `♪` during calm resting.
  - `Surprised`: Exclamation `!` on sudden movements or parachute deployment.

### 7. 32-Pose Pixel Artwork & 6 Cat Breeds
- **32 Authentic Pixel-Art Poses**: Detailed 48x64 sprite sheet rendered with nearest-neighbor crispness.
- **6 Hand-Crafted Breeds**:
  1. `Classic Cato`: Silver-grey and white tabby with pastel pink ears and cheek blush.
  2. `Ginger Tabby`: Warm orange tabby with amber markings.
  3. `Tuxedo`: Sophisticated black coat with crisp white bib and paws.
  4. `Calico`: Tri-color white, ginger, and black patches.
  5. `Midnight Black`: Sleek onyx black with glowing golden eyes.
  6. `Siamese`: Cream coat with chocolate seal points and striking blue eyes.
- **Custom Skin PNG Importer**: Drop any custom 48x64 PNG sprite sheet into `%APPDATA%\Cato\skins\` to bring your own cat to life!

### 8. Modern Glass Acrylic Settings Interface
- Frosted glass card design across 4 true-RGB themes (`Pixel Dark`, `Pixel Light`, `Midnight Blue`, `Cyberpunk Neon`) with 1px specular reflection rims, smooth inertia scrolling, live animated Cato + Custom Skin preview, and Windows 11 Acrylic / Mica backdrop support.
- **11 Categorized Settings Tabs**:
  `General`, `Behavior`, `Cursor Chase`, `Toy Play`, `Emotions`, `Skins & Looks`, `Day & Night`, `Sounds`, `Timer & Breaks`, `Update Center`, and `Advanced`.
- **Bidirectional Live Sync**: Every toggle, slider, or mode changed in the System Tray or GUI updates immediately in real time.

### 9. Complete Update Center
- Direct GitHub Releases API integration with semantic version comparison (`v1.3.2`), HTTP status validation, and fail-closed `SHA256SUMS.txt` integrity checks.
- Live animated download progress bar with 120ms UI refresh timer.
- Safe automated installer launching and seamless background updater helper.

### 10. Multi-Monitor & Dual-Screen Support
- Full virtual screen coordinate traversal (`SM_XVIRTUALSCREEN`, `SM_CXVIRTUALSCREEN`).
- Dynamic work area floor detection (`getDesktopFloorAt`) anchors Cato smoothly to each display's taskbar without hitting artificial boundary walls.

### 11. 20-20-20 Vision Health Reminders
- Speech bubble notification featuring Cato peeking over the card:
  *"You've been working for a while. Look at something 20 feet away for 20 seconds."*
- `Take Break` starts an active 20-second countdown with emerald progress bar and harmonic chime.
- `Later` postpones the reminder by 5 minutes.

---

## Download & Installation

### Option 1: Windows Installer (Recommended)
1. Download **`Cato-v1.3.2-Setup-x64.exe`** from [Releases](https://github.com/cathaxor/cato/releases).
2. Run the installer.
3. Launch Cato from the desktop shortcut or Start Menu.

### Option 2: Portable ZIP
1. Download **`Cato-v1.3.2-Portable-x64.zip`** from [Releases](https://github.com/cathaxor/cato/releases).
2. Extract the ZIP into any folder of your choice.
3. Double-click **`Cato.exe`**. Zero installation or admin rights required!

---

## Release Checksums (SHA-256)

| Artifact File | Size | SHA-256 Checksum |
| :--- | :---: | :--- |
| **`Cato-v1.3.2-Setup-x64.exe`** | 2,926.7 KB | `F59111A419BDDF8895E90FA86CB47A1CAD3D16AE0FB12C25415CF7E9754C2C1B` |
| **`Cato-v1.3.2-Portable-x64.zip`** | 794.6 KB | `55EE80D28BF0F26DF56A96E73BAB06DA3F880B0F3E088467BF2782687C22E593` |
| **`Cato.exe`** | 1,219.0 KB | `94529C68DFD75D2C429E553B1459D36F31D57F3C6945E6F0395261D16EF782BA` |

---

## Building from Source

### Prerequisites
- Windows 10 or Windows 11 (64-bit)
- Visual Studio 2022 with Desktop Development with C++ (MSVC v143+)
- CMake 3.20 or newer
- Inno Setup 6 (optional, for compiling the setup installer)

### Build Commands
```powershell
# 1. Clone repository
git clone https://github.com/cathaxor/cato.git
cd cato

# 2. Configure with CMake (64-bit MSVC Static Runtime)
cmake -B build -S . -G "Visual Studio 17 2022" -A x64

# 3. Build Release binary
cmake --build build --config Release

# Output executable: build\bin\Cato.exe
```

---

## Configuration & Customization

Cato stores all preferences cleanly in `%APPDATA%\Cato\`:
- **`settings.json`**: Persistent JSON configuration.
- **`sounds\`**: Place custom `.wav` sound files (`meow.wav`, `purr.wav`, `chirp.wav`, `swat.wav`, `jump.wav`, `hiss.wav`, `snore.wav`, `reminder.wav`).
- **`skins\`**: Place custom 48x64 PNG sprite sheets.
- **`updates\`**: Staged update packages and updater helpers.
- **`cato.log`**: Diagnostics and event log.

---

## License

Distributed under the **MIT License**. See `LICENSE` for details.

Developed with ❤️ by **Abdur Rahaman Abdulla (CatHaxor)**  
Website: [cathaxor.com](https://cathaxor.com) • GitHub: [@cathaxor](https://github.com/cathaxor)
