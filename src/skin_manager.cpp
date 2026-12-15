#include "skin_manager.h"
#include "log.h"
#include <shlobj.h>
#include <fstream>
#include <sstream>
#include <filesystem>

namespace fs = std::filesystem;

namespace cato {

static std::wstring utf8ToWideSkin(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
    if (len <= 0) return L"";
    std::wstring out(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), out.data(), len);
    return out;
}

static std::string wideToUtf8Skin(const std::wstring& ws) {
    if (ws.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), NULL, 0, NULL, NULL);
    if (len <= 0) return "";
    std::string out(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), out.data(), len, NULL, NULL);
    return out;
}

static std::wstring getAppDataCatoDir() {
    WCHAR appData[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appData))) {
        std::wstring path = std::wstring(appData) + L"\\Cato";
        CreateDirectoryW(path.c_str(), NULL);
        return path;
    }
    return L".";
}

std::wstring SkinManager::getSkinsDirectory() {
    std::wstring skinsDir = getAppDataCatoDir() + L"\\skins";
    CreateDirectoryW(skinsDir.c_str(), NULL);
    return skinsDir;
}

bool SkinManager::isSafeSkinId(const std::string& skinId) {
    if (skinId.empty() || skinId == "." || skinId == "..") return false;
    if (skinId.find("..") != std::string::npos) return false;
    for (char c : skinId) {
        if (c == '/' || c == '\\' || c == ':' || c == '\0') return false;
    }
    return true;
}

SkinManager::SkinManager() {
    // Only call CoUninitialize in destructor if this thread actually initialized COM
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    m_comInitialized = SUCCEEDED(hr);
    HRESULT hrWic = CoCreateInstance(
        CLSID_WICImagingFactory,
        NULL,
        CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&m_pWICFactory)
    );
    if (FAILED(hrWic)) {
        m_pWICFactory = nullptr;
    }
}

SkinManager::~SkinManager() {
    if (m_pWICFactory) {
        m_pWICFactory->Release();
        m_pWICFactory = nullptr;
    }
    if (m_comInitialized) {
        CoUninitialize();
        m_comInitialized = false;
    }
}

void SkinManager::init() {
    getSkinsDirectory();
    refreshSkinList();
}

void SkinManager::refreshSkinList() {
    m_customSkins.clear();
    std::wstring skinsDir = getSkinsDirectory();

    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(skinsDir, ec)) {
        if (entry.is_directory()) {
            std::wstring skinFolderPath = entry.path().wstring();
            std::wstring manifestPath = skinFolderPath + L"\\skin.json";
            if (fs::exists(manifestPath, ec)) {
                CustomSkinManifest manifest;
                manifest.id = wideToUtf8Skin(entry.path().filename().wstring());
                if (isSafeSkinId(manifest.id) && loadManifest(manifestPath, manifest)) {
                    if (isSafeSkinId(manifest.spriteSheetFile)) {
                        std::wstring spritePath = skinFolderPath + L"\\" + utf8ToWideSkin(manifest.spriteSheetFile);
                        if (fs::exists(spritePath, ec)) {
                            manifest.isValid = true;
                            m_customSkins.push_back(manifest);
                        }
                    }
                }
            }
        }
    }
}

bool SkinManager::loadManifest(const std::wstring& manifestPath, CustomSkinManifest& outManifest) {
    std::ifstream ifs(manifestPath);
    if (!ifs.is_open()) return false;

    std::string line;
    while (std::getline(ifs, line)) {
        auto pos = line.find(':');
        if (pos == std::string::npos) continue;

        std::string key = line.substr(0, pos);
        std::string val = line.substr(pos + 1);

        auto trim = [](std::string& s) {
            size_t start = s.find_first_not_of(" \t\r\n\"'{");
            size_t end = s.find_last_not_of(" \t\r\n\",'}");
            if (start != std::string::npos && end != std::string::npos && end >= start) {
                s = s.substr(start, end - start + 1);
            } else {
                s.clear();
            }
        };
        trim(key);
        trim(val);

        if (key == "name") outManifest.name = val;
        else if (key == "author") outManifest.author = val;
        else if (key == "version") outManifest.version = val;
        else if (key == "sprite_sheet") outManifest.spriteSheetFile = val;
        else if (key == "frame_width") {
            try { outManifest.frameWidth = std::stoi(val); } catch (...) {}
        }
        else if (key == "frame_height") {
            try { outManifest.frameHeight = std::stoi(val); } catch (...) {}
        }
        else if (key == "frame_count") {
            try { outManifest.frameCount = std::stoi(val); } catch (...) {}
        }
    }

    if (outManifest.name.empty()) outManifest.name = outManifest.id;
    if (outManifest.spriteSheetFile.empty()) outManifest.spriteSheetFile = "sprites.png";
    if (outManifest.frameWidth <= 0) outManifest.frameWidth = 48;
    if (outManifest.frameHeight <= 0) outManifest.frameHeight = 64;

    return true;
}

bool SkinManager::setActiveSkin(const std::string& skinId) {
    if (skinId.empty()) {
        restoreDefaultSkin();
        return true;
    }
    if (!isSafeSkinId(skinId)) return false;

    for (const auto& s : m_customSkins) {
        if (s.id == skinId && s.isValid) {
            if (loadSkinData(skinId)) {
                m_activeSkinId = skinId;
                return true;
            }
        }
    }
    return false;
}

void SkinManager::restoreDefaultSkin() {
    m_activeSkinId.clear();
    m_loadedSkin.reset();
}

bool SkinManager::hasActiveCustomSkin() const {
    return m_enabled && !m_activeSkinId.empty() && m_loadedSkin != nullptr && !m_loadedSkin->pixelData.empty();
}

const LoadedCustomSkin* SkinManager::getActiveCustomSkin() const {
    if (hasActiveCustomSkin()) {
        return m_loadedSkin.get();
    }
    return nullptr;
}

static bool decodePngWithFactory(IWICImagingFactory* pFactory, const std::wstring& filePath, std::vector<uint32_t>& outPixels, int& outWidth, int& outHeight) {
    if (!pFactory) return false;

    IWICBitmapDecoder* pDecoder = nullptr;
    HRESULT hr = pFactory->CreateDecoderFromFilename(
        filePath.c_str(),
        NULL,
        GENERIC_READ,
        WICDecodeMetadataCacheOnDemand,
        &pDecoder
    );
    if (FAILED(hr) || !pDecoder) return false;

    IWICBitmapFrameDecode* pFrame = nullptr;
    hr = pDecoder->GetFrame(0, &pFrame);
    if (FAILED(hr) || !pFrame) {
        pDecoder->Release();
        return false;
    }

    UINT width = 0, height = 0;
    pFrame->GetSize(&width, &height);
    if (width == 0 || height == 0 || width > 4096 || height > 4096) {
        pFrame->Release();
        pDecoder->Release();
        return false;
    }

    IWICFormatConverter* pConverter = nullptr;
    hr = pFactory->CreateFormatConverter(&pConverter);
    if (FAILED(hr) || !pConverter) {
        pFrame->Release();
        pDecoder->Release();
        return false;
    }

    hr = pConverter->Initialize(
        pFrame,
        GUID_WICPixelFormat32bppPBGRA,
        WICBitmapDitherTypeNone,
        NULL,
        0.0f,
        WICBitmapPaletteTypeCustom
    );
    if (FAILED(hr)) {
        pConverter->Release();
        pFrame->Release();
        pDecoder->Release();
        return false;
    }

    outWidth = (int)width;
    outHeight = (int)height;
    outPixels.resize((size_t)width * (size_t)height);

    UINT stride = width * 4;
    UINT bufferSize = stride * height;
    hr = pConverter->CopyPixels(NULL, stride, bufferSize, reinterpret_cast<BYTE*>(outPixels.data()));

    pConverter->Release();
    pFrame->Release();
    pDecoder->Release();
    return SUCCEEDED(hr);
}

bool SkinManager::loadSkinData(const std::string& skinId) {
    if (!isSafeSkinId(skinId)) return false;

    std::wstring skinFolder = getSkinsDirectory() + L"\\" + utf8ToWideSkin(skinId);
    std::wstring manifestPath = skinFolder + L"\\skin.json";

    CustomSkinManifest manifest;
    manifest.id = skinId;
    if (!loadManifest(manifestPath, manifest)) return false;
    if (!isSafeSkinId(manifest.spriteSheetFile)) return false;

    std::wstring spritePath = skinFolder + L"\\" + utf8ToWideSkin(manifest.spriteSheetFile);

    std::vector<uint32_t> pixels;
    int w = 0, h = 0;
    bool ok = m_pWICFactory
        ? decodePngWithFactory(m_pWICFactory, spritePath, pixels, w, h)
        : loadPngPixelsWIC(spritePath, pixels, w, h);
    if (!ok) return false;

    auto loaded = std::make_unique<LoadedCustomSkin>();
    loaded->manifest = manifest;
    loaded->pixelData = std::move(pixels);
    loaded->width = w;
    loaded->height = h;

    m_loadedSkin = std::move(loaded);
    return true;
}

bool SkinManager::loadPngPixelsWIC(const std::wstring& filePath, std::vector<uint32_t>& outPixels, int& outWidth, int& outHeight) {
    IWICImagingFactory* pFactory = nullptr;
    HRESULT hr = CoCreateInstance(
        CLSID_WICImagingFactory,
        NULL,
        CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&pFactory)
    );
    if (FAILED(hr) || !pFactory) return false;

    bool ok = decodePngWithFactory(pFactory, filePath, outPixels, outWidth, outHeight);
    pFactory->Release();
    return ok;
}

bool SkinManager::importSkinFromFolder(const std::wstring& sourceFolderPath) {
    std::error_code ec;
    if (!fs::exists(sourceFolderPath, ec) || !fs::is_directory(sourceFolderPath, ec)) return false;

    std::wstring manifestPath = sourceFolderPath + L"\\skin.json";
    if (!fs::exists(manifestPath, ec)) return false;

    fs::path p(sourceFolderPath);
    std::wstring folderName = p.filename().wstring();
    std::string folderId = wideToUtf8Skin(folderName);
    if (!isSafeSkinId(folderId)) return false;

    std::wstring destFolder = getSkinsDirectory() + L"\\" + folderName;
    fs::create_directories(destFolder, ec);
    fs::copy(sourceFolderPath, destFolder, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);

    refreshSkinList();
    return !ec;
}

bool SkinManager::deleteCustomSkin(const std::string& skinId) {
    if (!isSafeSkinId(skinId)) return false;
    if (m_activeSkinId == skinId) {
        restoreDefaultSkin();
    }

    std::wstring targetFolder = getSkinsDirectory() + L"\\" + utf8ToWideSkin(skinId);
    std::error_code ec;
    fs::remove_all(targetFolder, ec);

    refreshSkinList();
    return !ec;
}

} // namespace cato
