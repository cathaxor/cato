#include "sound_system.h"
#include "log.h"
#include <windows.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <shlobj.h>
#include <cmath>
#include <vector>
#include <fstream>
#include <chrono>
#include <filesystem>
#include <algorithm>
#include <mutex>
#include <unordered_map>

#pragma comment(lib, "winmm.lib")

namespace fs = std::filesystem;

namespace cato {

#pragma pack(push, 1)
struct WavHeader {
    char riff[4] = {'R', 'I', 'F', 'F'};
    uint32_t riffSize = 0;
    char wave[4] = {'W', 'A', 'V', 'E'};
    char fmt[4] = {'f', 'm', 't', ' '};
    uint32_t fmtSize = 16;
    uint16_t audioFormat = 1; // PCM
    uint16_t numChannels = 1; // Mono
    uint32_t sampleRate = 44100;
    uint32_t byteRate = 44100 * 2;
    uint16_t blockAlign = 2;
    uint16_t bitsPerSample = 16;
    char data[4] = {'d', 'a', 't', 'a'};
    uint32_t dataSize = 0;
};
#pragma pack(pop)

static std::vector<uint8_t> createWavFile(const std::vector<int16_t>& samples, int sampleRate = 44100) {
    WavHeader hdr;
    hdr.sampleRate = sampleRate;
    hdr.byteRate = sampleRate * sizeof(int16_t);
    hdr.dataSize = (uint32_t)(samples.size() * sizeof(int16_t));
    hdr.riffSize = sizeof(WavHeader) - 8 + hdr.dataSize;

    std::vector<uint8_t> out(sizeof(WavHeader) + hdr.dataSize);
    std::memcpy(out.data(), &hdr, sizeof(WavHeader));
    std::memcpy(out.data() + sizeof(WavHeader), samples.data(), hdr.dataSize);
    return out;
}

// Global Sound System State
static bool g_masterEnabled = true;
static unsigned int g_volume = 80; // 0 - 100
static std::unordered_map<int, bool> g_activityEnabled;
static std::unordered_map<int, std::vector<uint8_t>> g_synthBuffers;
static std::unordered_map<int, uint64_t> g_lastPlayTime;
static std::mutex g_soundMutex;

static uint64_t getNowMs() {
    using namespace std::chrono;
    return (uint64_t)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

static std::wstring getCatoSoundsDir() {
    WCHAR appData[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appData))) {
        std::wstring dir = std::wstring(appData) + L"\\Cato\\sounds";
        CreateDirectoryW(dir.c_str(), NULL);
        return dir;
    }
    return L".\\sounds";
}

// -------------------------------------------------------------
// Procedural Synthesis of Feline Audio Effects
// -------------------------------------------------------------

// 1. Cute Kitten / Cat Meow
static std::vector<uint8_t> synthesizeMeow(float volumeScale) {
    const int sampleRate = 44100;
    const float duration = 0.50f;
    const int numSamples = (int)(sampleRate * duration);
    std::vector<int16_t> pcm(numSamples);

    double phase = 0.0;
    for (int i = 0; i < numSamples; ++i) {
        float t = (float)i / (float)sampleRate;
        float u = t / duration; // [0, 1]

        // Feline vowel frequency curve: "Mmm" (460 Hz) -> "Eee/Aaa" (920 Hz) -> "Oow" (540 Hz)
        float baseFreq = 460.0f + 500.0f * std::sin(3.14159f * std::pow(u, 0.75f));
        // Natural vocal vibrato (5.5 Hz)
        baseFreq += 16.0f * std::sin(2.0f * 3.14159f * 5.5f * t);

        phase += 2.0 * 3.141592653589793 * (double)baseFreq / (double)sampleRate;

        // Harmonics for feline vocal resonance
        double sample = std::sin(phase) * 0.55
                      + std::sin(phase * 2.0) * 0.30
                      + std::sin(phase * 3.0) * 0.12
                      + std::sin(phase * 4.0) * 0.05;

        // Vowel formant shaping: enhance high harmonics during "eee" phase
        float formant = 1.0f + 0.5f * std::sin(3.14159f * u);
        sample *= formant;

        // Envelope: soft attack, sustained vocal, smooth decay
        float env = 1.0f;
        if (u < 0.10f) {
            env = u / 0.10f; // Attack
        } else if (u > 0.65f) {
            env = 1.0f - (u - 0.65f) / 0.35f; // Decay
        }

        float val = (float)(sample * env * volumeScale * 26000.0);
        pcm[i] = (int16_t)std::clamp(val, -32767.0f, 32767.0f);
    }
    return createWavFile(pcm, sampleRate);
}

// 2. Content Cat Purring (Low rhythmic flutter)
static std::vector<uint8_t> synthesizePurr(float volumeScale) {
    const int sampleRate = 44100;
    const float duration = 1.25f;
    const int numSamples = (int)(sampleRate * duration);
    std::vector<int16_t> pcm(numSamples);

    double phase1 = 0.0, phase2 = 0.0, phase3 = 0.0, amPhase = 0.0;
    for (int i = 0; i < numSamples; ++i) {
        float t = (float)i / (float)sampleRate;
        float u = t / duration;

        // Purr laryngeal flutter rate ~24 Hz
        amPhase += 2.0 * 3.141592653589793 * 24.5 / (double)sampleRate;
        double am = 0.50 + 0.50 * std::sin(amPhase);
        am = am * am; // Sharp motor-like clicks

        // Base hum tones
        phase1 += 2.0 * 3.141592653589793 * 27.0 / (double)sampleRate;
        phase2 += 2.0 * 3.141592653589793 * 54.0 / (double)sampleRate;
        phase3 += 2.0 * 3.141592653589793 * 81.0 / (double)sampleRate;

        double sample = (std::sin(phase1) * 0.55 + std::sin(phase2) * 0.30 + std::sin(phase3) * 0.15) * am;

        // Subtle breath texture
        double noise = ((double)rand() / (double)RAND_MAX - 0.5) * 0.08 * am;
        sample += noise;

        float env = 1.0f;
        if (u < 0.12f) env = u / 0.12f;
        else if (u > 0.88f) env = (1.0f - u) / 0.12f;

        float val = (float)(sample * env * volumeScale * 25000.0);
        pcm[i] = (int16_t)std::clamp(val, -32767.0f, 32767.0f);
    }
    return createWavFile(pcm, sampleRate);
}

// 3. Playful Chirp / Trill
static std::vector<uint8_t> synthesizeChirp(float volumeScale) {
    const int sampleRate = 44100;
    const float duration = 0.20f;
    const int numSamples = (int)(sampleRate * duration);
    std::vector<int16_t> pcm(numSamples);

    double phase = 0.0;
    for (int i = 0; i < numSamples; ++i) {
        float t = (float)i / (float)sampleRate;
        float u = t / duration;

        // Upward bird-like trill sweep: 900 Hz -> 1750 Hz -> 1350 Hz
        float freq = 900.0f + 850.0f * std::sin(3.14159f * std::pow(u, 0.6f));
        freq += 40.0f * std::sin(2.0f * 3.14159f * 22.0f * t); // Rapid trill

        phase += 2.0 * 3.141592653589793 * (double)freq / (double)sampleRate;
        double sample = std::sin(phase) * 0.70 + std::sin(phase * 2.0) * 0.25;

        float env = (u < 0.15f) ? (u / 0.15f) : (1.0f - (u - 0.15f) / 0.85f);
        float val = (float)(sample * env * volumeScale * 24000.0);
        pcm[i] = (int16_t)std::clamp(val, -32767.0f, 32767.0f);
    }
    return createWavFile(pcm, sampleRate);
}

// 4. Playful Swat / Batting Toy
static std::vector<uint8_t> synthesizeSwat(float volumeScale) {
    const int sampleRate = 44100;
    const float duration = 0.14f;
    const int numSamples = (int)(sampleRate * duration);
    std::vector<int16_t> pcm(numSamples);

    double phase = 0.0;
    for (int i = 0; i < numSamples; ++i) {
        float t = (float)i / (float)sampleRate;
        float u = t / duration;

        // Paw impact thud: 180 Hz exponential decay to 50 Hz
        float freq = 180.0f * std::exp(-t * 28.0f) + 50.0f;
        phase += 2.0 * 3.141592653589793 * (double)freq / (double)sampleRate;

        double pop = std::sin(phase) * std::exp(-t * 32.0f);
        double swoosh = (((double)rand() / (double)RAND_MAX) - 0.5) * std::exp(-t * 18.0f) * 0.6;
        double sample = pop * 0.65 + swoosh * 0.35;

        float val = (float)(sample * (1.0f - u) * volumeScale * 26000.0);
        pcm[i] = (int16_t)std::clamp(val, -32767.0f, 32767.0f);
    }
    return createWavFile(pcm, sampleRate);
}

// 5. Jump / Agile Leap
static std::vector<uint8_t> synthesizeJump(float volumeScale) {
    const int sampleRate = 44100;
    const float duration = 0.18f;
    const int numSamples = (int)(sampleRate * duration);
    std::vector<int16_t> pcm(numSamples);

    double phase = 0.0;
    for (int i = 0; i < numSamples; ++i) {
        float t = (float)i / (float)sampleRate;
        float u = t / duration;

        // Fast upward swoosh: 350 Hz to 850 Hz
        float freq = 350.0f + 500.0f * (u * u);
        phase += 2.0 * 3.141592653589793 * (double)freq / (double)sampleRate;

        double sample = std::sin(phase) * 0.60;
        double whoosh = (((double)rand() / (double)RAND_MAX) - 0.5) * 0.35;

        float env = std::sin(3.14159f * u);
        float val = (float)((sample + whoosh) * env * volumeScale * 22000.0);
        pcm[i] = (int16_t)std::clamp(val, -32767.0f, 32767.0f);
    }
    return createWavFile(pcm, sampleRate);
}

// 6. Annoyed Grumble / Soft Hiss
static std::vector<uint8_t> synthesizeHiss(float volumeScale) {
    const int sampleRate = 44100;
    const float duration = 0.35f;
    const int numSamples = (int)(sampleRate * duration);
    std::vector<int16_t> pcm(numSamples);

    for (int i = 0; i < numSamples; ++i) {
        float t = (float)i / (float)sampleRate;
        float u = t / duration;

        double noise = ((double)rand() / (double)RAND_MAX - 0.5) * 2.0;
        // Envelope: sudden puff, short hiss, quick fade
        float env = (u < 0.08f) ? (u / 0.08f) : std::exp(-(u - 0.08f) * 6.5f);

        float val = (float)(noise * env * volumeScale * 17000.0);
        pcm[i] = (int16_t)std::clamp(val, -32767.0f, 32767.0f);
    }
    return createWavFile(pcm, sampleRate);
}

// 7. Sleepy Snore / Soft Breathing
static std::vector<uint8_t> synthesizeSnore(float volumeScale) {
    const int sampleRate = 44100;
    const float duration = 1.35f;
    const int numSamples = (int)(sampleRate * duration);
    std::vector<int16_t> pcm(numSamples);

    double phase = 0.0;
    for (int i = 0; i < numSamples; ++i) {
        float t = (float)i / (float)sampleRate;
        float u = t / duration;

        // Rhythmic breathing: Inhale (0.0 to 0.6) and Exhale (0.65 to 1.25)
        float breath = 0.0f;
        if (u < 0.55f) {
            breath = std::sin(3.14159f * (u / 0.55f));
        } else if (u > 0.60f && u < 1.20f) {
            breath = std::sin(3.14159f * ((u - 0.60f) / 0.60f)) * 0.75f;
        }

        phase += 2.0 * 3.141592653589793 * 58.0 / (double)sampleRate;
        double hum = std::sin(phase) * 0.35;
        double whisper = (((double)rand() / (double)RAND_MAX) - 0.5) * 0.45;

        float val = (float)((hum + whisper) * breath * volumeScale * 18000.0);
        pcm[i] = (int16_t)std::clamp(val, -32767.0f, 32767.0f);
    }
    return createWavFile(pcm, sampleRate);
}

// 8. Focus Break Reminder Melodic Chime (Dual harmonic bells)
static std::vector<uint8_t> synthesizeReminder(float volumeScale) {
    const int sampleRate = 44100;
    const float duration = 1.15f;
    const int numSamples = (int)(sampleRate * duration);
    std::vector<int16_t> pcm(numSamples);

    double phase1 = 0.0, phase2 = 0.0;
    double phase1b = 0.0, phase2b = 0.0;
    const float note2Start = 0.28f;

    for (int i = 0; i < numSamples; ++i) {
        float t = (float)i / (float)sampleRate;

        // Note 1: E6 (1318.5 Hz)
        phase1 += 2.0 * 3.141592653589793 * 1318.5 / (double)sampleRate;
        phase1b += 2.0 * 3.141592653589793 * 2637.0 / (double)sampleRate;
        double env1 = std::exp(-t * 3.8f);
        double s1 = (std::sin(phase1) * 0.75 + std::sin(phase1b) * 0.25) * env1;

        // Note 2: A6 (1760.0 Hz)
        double s2 = 0.0;
        if (t >= note2Start) {
            float t2 = t - note2Start;
            phase2 += 2.0 * 3.141592653589793 * 1760.0 / (double)sampleRate;
            phase2b += 2.0 * 3.141592653589793 * 3520.0 / (double)sampleRate;
            double env2 = std::exp(-t2 * 4.2f);
            s2 = (std::sin(phase2) * 0.75 + std::sin(phase2b) * 0.25) * env2;
        }

        float val = (float)((s1 + s2) * volumeScale * 25000.0);
        pcm[i] = (int16_t)std::clamp(val, -32767.0f, 32767.0f);
    }
    return createWavFile(pcm, sampleRate);
}

// -------------------------------------------------------------
// SoundSystem API
// -------------------------------------------------------------

void SoundSystem::init() {
    std::lock_guard<std::mutex> lock(g_soundMutex);
    g_masterEnabled = true;
    g_volume = 80;

    // Enable all activity sounds by default
    g_activityEnabled[(int)SoundType::Meow] = true;
    g_activityEnabled[(int)SoundType::Purr] = true;
    g_activityEnabled[(int)SoundType::Chirp] = true;
    g_activityEnabled[(int)SoundType::Swat] = true;
    g_activityEnabled[(int)SoundType::Jump] = true;
    g_activityEnabled[(int)SoundType::Hiss] = true;
    g_activityEnabled[(int)SoundType::Snore] = true;
    g_activityEnabled[(int)SoundType::Reminder] = true;

    rebuildBuffersLocked(g_volume);
    Logger::logInfo("[SoundSystem] Feline sound synthesizer initialized successfully.");
}

void SoundSystem::shutdown() {
    PlaySoundW(NULL, NULL, 0);
}

void SoundSystem::rebuildBuffersLocked(unsigned int volPct) {
    // Stop any active async SND_MEMORY playback BEFORE reallocating/freeing buffers (prevents UAF!)
    PlaySoundW(NULL, NULL, 0);

    g_volume = std::clamp(volPct, 0u, 100u);
    float vol = (float)g_volume / 100.0f;

    g_synthBuffers[(int)SoundType::Meow] = synthesizeMeow(vol);
    g_synthBuffers[(int)SoundType::Purr] = synthesizePurr(vol);
    g_synthBuffers[(int)SoundType::Chirp] = synthesizeChirp(vol);
    g_synthBuffers[(int)SoundType::Swat] = synthesizeSwat(vol);
    g_synthBuffers[(int)SoundType::Jump] = synthesizeJump(vol);
    g_synthBuffers[(int)SoundType::Hiss] = synthesizeHiss(vol);
    g_synthBuffers[(int)SoundType::Snore] = synthesizeSnore(vol);
    g_synthBuffers[(int)SoundType::Reminder] = synthesizeReminder(vol);
}

void SoundSystem::updateVolume(unsigned int volPct) {
    std::lock_guard<std::mutex> lock(g_soundMutex);
    rebuildBuffersLocked(volPct);
}

void SoundSystem::setMasterEnabled(bool en) {
    std::lock_guard<std::mutex> lock(g_soundMutex);
    g_masterEnabled = en;
    if (!en) {
        PlaySoundW(NULL, NULL, 0);
    }
}

bool SoundSystem::isMasterEnabled() {
    std::lock_guard<std::mutex> lock(g_soundMutex);
    return g_masterEnabled;
}

void SoundSystem::setVolume(unsigned int volPct) {
    std::lock_guard<std::mutex> lock(g_soundMutex);
    rebuildBuffersLocked(volPct);
}

unsigned int SoundSystem::getVolume() {
    std::lock_guard<std::mutex> lock(g_soundMutex);
    return g_volume;
}

void SoundSystem::setActivityEnabled(SoundType type, bool en) {
    std::lock_guard<std::mutex> lock(g_soundMutex);
    g_activityEnabled[(int)type] = en;
}

bool SoundSystem::isActivityEnabled(SoundType type) {
    std::lock_guard<std::mutex> lock(g_soundMutex);
    auto it = g_activityEnabled.find((int)type);
    return (it != g_activityEnabled.end()) ? it->second : true;
}

std::wstring SoundSystem::getSoundsDirectory() {
    return getCatoSoundsDir();
}

void SoundSystem::openSoundsDirectory() {
    std::wstring dir = getSoundsDirectory();
    ShellExecuteW(NULL, L"open", dir.c_str(), NULL, NULL, SW_SHOWNORMAL);
}

void SoundSystem::playReminderChime() {
    // Respect the user's granular Reminder Chime toggle while avoiding cooldown suppression
    if (!isActivityEnabled(SoundType::Reminder)) return;
    play(SoundType::Reminder, true);
}

void SoundSystem::play(SoundType type, bool force) {
    int typeIdx = (int)type;
    if (typeIdx < 0 || typeIdx >= 8) return;

    std::lock_guard<std::mutex> lock(g_soundMutex);
    if (!g_masterEnabled || g_volume == 0) return;

    if (!force) {
        auto itEn = g_activityEnabled.find(typeIdx);
        if (itEn != g_activityEnabled.end() && !itEn->second) {
            return; // Activity sound disabled by user!
        }

        // Debounce guards to prevent sound spamming
        uint64_t now = getNowMs();
        uint64_t last = g_lastPlayTime[typeIdx];
        uint64_t cooldown = 300; // ms default
        if (type == SoundType::Purr) cooldown = 950;
        else if (type == SoundType::Meow) cooldown = 450;
        else if (type == SoundType::Snore) cooldown = 1800;
        else if (type == SoundType::Hiss) cooldown = 600;
        else if (type == SoundType::Swat) cooldown = 200;

        if (now - last < cooldown) {
            return;
        }
        g_lastPlayTime[typeIdx] = now;
    }

    // Check custom disk file override in %APPDATA%/Cato/sounds/
    static const wchar_t* soundNames[8] = {
        L"meow.wav", L"purr.wav", L"chirp.wav", L"swat.wav",
        L"jump.wav", L"hiss.wav", L"snore.wav", L"reminder.wav"
    };

    std::wstring customPath = getCatoSoundsDir() + L"\\" + soundNames[typeIdx];
    std::error_code ec;
    if (fs::exists(customPath, ec)) {
        PlaySoundW(customPath.c_str(), NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
        return;
    }

    // Play synthesized in-memory PCM buffer
    auto itBuf = g_synthBuffers.find(typeIdx);
    if (itBuf != g_synthBuffers.end() && !itBuf->second.empty()) {
        PlaySoundW((LPCWSTR)itBuf->second.data(), NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }
}

} // namespace cato
