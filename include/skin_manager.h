#pragma once
#include <string>
#include <vector>
#include <memory>
#include <windows.h>
#include <wincodec.h>
#include "config.h"

namespace cato {

struct CustomSkinManifest {
    std::string id;
    std::string name;
    std::string author;
    std::string version;
    std::string spriteSheetFile;
    int frameWidth = 48;
    int frameHeight = 64;
    int frameCount = 32;
    bool isValid = false;
};

struct LoadedCustomSkin {
    CustomSkinManifest manifest;
    std::vector<uint32_t> pixelData; // 32-bit Premultiplied BGRA / RGBA
    int width = 0;
    int height = 0;
};

class SkinManager {
public:
    SkinManager();
    ~SkinManager();

    void init();
    void refreshSkinList();

    bool isCustomSkinsEnabled() const { return m_enabled; }
    void setCustomSkinsEnabled(bool en) { m_enabled = en; }

    const std::vector<CustomSkinManifest>& getAvailableCustomSkins() const { return m_customSkins; }
    const std::string& getActiveSkinId() const { return m_activeSkinId; }
    bool setActiveSkin(const std::string& skinId);
    void restoreDefaultSkin();

    bool hasActiveCustomSkin() const;
    const LoadedCustomSkin* getActiveCustomSkin() const;

    bool importSkinFromFolder(const std::wstring& sourceFolderPath);
    bool deleteCustomSkin(const std::string& skinId);

    static std::wstring getSkinsDirectory();

    // WIC Image decoding helper
    static bool loadPngPixelsWIC(const std::wstring& filePath, std::vector<uint32_t>& outPixels, int& outWidth, int& outHeight);

private:
    bool loadManifest(const std::wstring& manifestPath, CustomSkinManifest& outManifest);
    bool loadSkinData(const std::string& skinId);
    static bool isSafeSkinId(const std::string& skinId);

    bool m_enabled = true;
    bool m_comInitialized = false;
    std::string m_activeSkinId;
    std::vector<CustomSkinManifest> m_customSkins;
    std::unique_ptr<LoadedCustomSkin> m_loadedSkin;
    IWICImagingFactory* m_pWICFactory = nullptr;
};

} // namespace cato
