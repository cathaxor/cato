#include "update_manager.h"
#include "log.h"
#include <windows.h>
#include <shellapi.h>
#include <wininet.h>
#include <wincrypt.h>
#include <shlobj.h>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <iomanip>
#include <algorithm>
#include <cctype>

namespace fs = std::filesystem;

namespace cato {

static std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
    if (len <= 0) return L"";
    std::wstring out(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), out.data(), len);
    return out;
}

static std::string wideToUtf8(const std::wstring& ws) {
    if (ws.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), NULL, 0, NULL, NULL);
    if (len <= 0) return "";
    std::string out(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), out.data(), len, NULL, NULL);
    return out;
}

static std::string toLowerAscii(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

static bool isHex64(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s) {
        if (!std::isxdigit((unsigned char)c)) return false;
    }
    return true;
}

static std::string escapeBatchPath(const std::string& path) {
    std::string escaped;
    escaped.reserve(path.size() + 8);
    for (char c : path) {
        if (c == '%') escaped += "%%";
        else if (c != '\r' && c != '\n' && c != '\"') escaped += c;
    }
    return escaped;
}

static std::string sanitizeFileName(const std::string& raw) {
    std::string clean;
    for (char c : raw) {
        if (std::isalnum((unsigned char)c) || c == '.' || c == '-' || c == '_') {
            clean.push_back(c);
        }
    }
    if (clean.empty() || clean == "." || clean == "..") return "Cato-Update.exe";
    return clean;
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

std::wstring UpdateManager::getUpdatesDirectory() {
    std::wstring dir = getAppDataCatoDir() + L"\\updates";
    CreateDirectoryW(dir.c_str(), NULL);
    return dir;
}

UpdateManager::UpdateManager() {
}

UpdateManager::~UpdateManager() {
    if (m_workerThread.joinable()) {
        m_workerThread.join();
    }
}

UpdateReleaseInfo UpdateManager::getReleaseInfo() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_releaseInfo;
}

std::wstring UpdateManager::getStatusMessage() const {
    std::wstring customMsg;
    std::string tagName;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        customMsg = m_statusCustomMsg;
        tagName = m_releaseInfo.tagName;
    }
    if (!customMsg.empty()) {
        return customMsg;
    }
    switch (m_status.load()) {
        case UpdateStatus::Idle: return L"Ready to check for updates.";
        case UpdateStatus::Checking: return L"Checking GitHub Releases for new updates...";
        case UpdateStatus::UpdateAvailable: return L"Update " + utf8ToWide(tagName) + L" is available!";
        case UpdateStatus::UpToDate: return L"Cato is up to date (v" + utf8ToWide(m_currentVersion) + L" is the latest release).";
        case UpdateStatus::CheckFailed: return L"Unable to connect to GitHub. Please check your network.";
        case UpdateStatus::Downloading: return L"Downloading update... " + std::to_wstring(m_downloadProgressPercent.load()) + L"%";
        case UpdateStatus::DownloadComplete: return L"Download complete. Verifying SHA-256...";
        case UpdateStatus::DownloadFailed: return L"Download failed. Please check your connection.";
        case UpdateStatus::Verifying: return L"Verifying update package (SHA-256)...";
        case UpdateStatus::VerificationFailed: return L"Verification failed: package hash mismatch or missing checksum!";
        case UpdateStatus::ReadyToInstall: return L"Update verified and ready to install!";
        case UpdateStatus::Installing: return L"Launching installer helper...";
        case UpdateStatus::InstallFailed: return L"Installation failed.";
    }
    return L"Ready to check for updates.";
}

int UpdateManager::compareVersions(const std::string& vA, const std::string& vB) {
    auto parse = [](const std::string& s, int& maj, int& min, int& patch) {
        maj = min = patch = 0;
        size_t start = 0;
        if (!s.empty() && (s[0] == 'v' || s[0] == 'V')) start = 1;
        std::string cleaned = s.substr(start);
        std::stringstream ss(cleaned);
        char dot1 = 0, dot2 = 0;
        ss >> maj >> dot1 >> min >> dot2 >> patch;
    };

    int aMaj = 0, aMin = 0, aPatch = 0;
    int bMaj = 0, bMin = 0, bPatch = 0;
    parse(vA, aMaj, aMin, aPatch);
    parse(vB, bMaj, bMin, bPatch);

    if (aMaj != bMaj) return (aMaj > bMaj) ? 1 : -1;
    if (aMin != bMin) return (aMin > bMin) ? 1 : -1;
    if (aPatch != bPatch) return (aPatch > bPatch) ? 1 : -1;
    return 0;
}

bool UpdateManager::downloadUrlToString(const std::wstring& url, std::string& outBody) {
    outBody.clear();
    HINTERNET hInternet = InternetOpenW(
        L"Cato-Desktop-Companion/1.3.2",
        INTERNET_OPEN_TYPE_PRECONFIG,
        NULL,
        NULL,
        0
    );
    if (!hInternet) return false;

    DWORD timeoutMs = 15000;
    InternetSetOptionW(hInternet, INTERNET_OPTION_CONNECT_TIMEOUT, &timeoutMs, sizeof(timeoutMs));
    InternetSetOptionW(hInternet, INTERNET_OPTION_RECEIVE_TIMEOUT, &timeoutMs, sizeof(timeoutMs));

    std::wstring headers = L"Accept: application/vnd.github.v3+json\r\n";
    HINTERNET hUrl = InternetOpenUrlW(
        hInternet,
        url.c_str(),
        headers.c_str(),
        (DWORD)-1,
        INTERNET_FLAG_RELOAD | INTERNET_FLAG_SECURE,
        0
    );
    if (!hUrl) {
        InternetCloseHandle(hInternet);
        return false;
    }

    // Verify HTTP 200 status so 403 rate-limit / 404 / 5xx errors never masquerade as valid JSON
    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    DWORD statusIdx = 0;
    if (HttpQueryInfoW(hUrl, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &statusCode, &statusSize, &statusIdx)) {
        if (statusCode != 200) {
            InternetCloseHandle(hUrl);
            InternetCloseHandle(hInternet);
            return false;
        }
    }

    char buffer[4096];
    DWORD bytesRead = 0;
    constexpr size_t MAX_TEXT_BYTES = 2 * 1024 * 1024;
    while (InternetReadFile(hUrl, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
        if (outBody.size() + bytesRead > MAX_TEXT_BYTES) break;
        outBody.append(buffer, bytesRead);
    }

    InternetCloseHandle(hUrl);
    InternetCloseHandle(hInternet);
    return !outBody.empty();
}

std::string UpdateManager::extractSha256ForFile(const std::string& text, const std::string& fileName) {
    if (text.empty() || fileName.empty()) return "";
    std::string targetLower = toLowerAscii(fileName);
    std::stringstream ss(text);
    std::string line;
    while (std::getline(ss, line)) {
        std::string lineLower = toLowerAscii(line);
        if (lineLower.find(targetLower) == std::string::npos) continue;

        // Scan for any 64-char hex token on this line
        std::string token;
        for (size_t i = 0; i <= lineLower.size(); ++i) {
            char c = (i < lineLower.size()) ? lineLower[i] : ' ';
            if (std::isxdigit((unsigned char)c)) {
                token.push_back(c);
            } else {
                if (isHex64(token)) return token;
                token.clear();
            }
        }
    }
    return "";
}

void UpdateManager::checkForUpdatesAsync(bool manualTrigger) {
    (void)manualTrigger;
    UpdateStatus cur = m_status.load();
    if (cur == UpdateStatus::Checking || cur == UpdateStatus::Downloading || cur == UpdateStatus::Verifying) {
        return;
    }

    if (m_workerThread.joinable()) {
        m_workerThread.join();
    }

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_statusCustomMsg.clear();
    }
    m_status.store(UpdateStatus::Checking);
    m_workerThread = std::thread([this]() {
        workerCheckUpdate();
    });
}

void UpdateManager::workerCheckUpdate() {
    std::string response;
    if (!downloadUrlToString(L"https://api.github.com/repos/cathaxor/cato/releases/latest", response)) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_statusCustomMsg.clear();
        m_status.store(UpdateStatus::CheckFailed);
        return;
    }

    auto extractJsonString = [](const std::string& json, const std::string& key) -> std::string {
        std::string pattern = "\"" + key + "\":";
        size_t pos = json.find(pattern);
        if (pos == std::string::npos) return "";
        pos += pattern.length();
        while (pos < json.length() && (json[pos] == ' ' || json[pos] == '\t')) pos++;
        if (pos >= json.length() || json[pos] != '\"') return "";
        pos++;
        std::string result;
        bool escape = false;
        for (; pos < json.length(); pos++) {
            char c = json[pos];
            if (escape) {
                if (c == 'n') result += '\n';
                else if (c == 'r') result += '\r';
                else if (c == 't') result += '\t';
                else result += c;
                escape = false;
            } else if (c == '\\') {
                escape = true;
            } else if (c == '\"') {
                break;
            } else {
                result += c;
            }
        }
        return result;
    };

    UpdateReleaseInfo info;
    info.tagName = extractJsonString(response, "tag_name");
    info.name = extractJsonString(response, "name");
    info.publishedAt = extractJsonString(response, "published_at");
    info.body = extractJsonString(response, "body");

    // Parse release assets: prefer Inno Setup installer (*Setup*.exe) or Cato.exe, plus SHA256SUMS.txt
    size_t assetPos = response.find("\"assets\":");
    if (assetPos != std::string::npos) {
        std::string assetSub = response.substr(assetPos);
        size_t searchPos = 0;
        std::string setupUrl, setupName;
        std::string exeUrl, exeName;
        std::string sumsUrl;

        while ((searchPos = assetSub.find("\"browser_download_url\":", searchPos)) != std::string::npos) {
            size_t uStart = searchPos + 23;
            while (uStart < assetSub.length() && (assetSub[uStart] == ' ' || assetSub[uStart] == '\"')) uStart++;
            size_t uEnd = assetSub.find('\"', uStart);
            if (uEnd == std::string::npos) break;

            std::string assetUrl = assetSub.substr(uStart, uEnd - uStart);
            size_t slash = assetUrl.find_last_of('/');
            std::string fileName = (slash != std::string::npos) ? assetUrl.substr(slash + 1) : assetUrl;
            std::string fileLower = toLowerAscii(fileName);

            if (fileLower.find("sha256") != std::string::npos && fileLower.ends_with(".txt")) {
                sumsUrl = assetUrl;
            } else if (fileLower.ends_with(".exe") && fileLower.find("setup") != std::string::npos) {
                setupUrl = assetUrl;
                setupName = sanitizeFileName(fileName);
            } else if (fileLower == "cato.exe") {
                exeUrl = assetUrl;
                exeName = "Cato.exe";
            }
            searchPos = uEnd + 1;
        }

        // Prefer standalone Cato.exe for seamless in-place updates; fall back to Setup installer
        if (!exeUrl.empty()) {
            info.downloadUrl = exeUrl;
            info.fileName = exeName;
        } else if (!setupUrl.empty()) {
            info.downloadUrl = setupUrl;
            info.fileName = setupName;
        }
        info.checksumsUrl = sumsUrl;
    }

    parseReleaseNotes(info.body, info);

    // Try extracting expected SHA-256 from release body first
    if (!info.fileName.empty()) {
        info.expectedSha256 = extractSha256ForFile(info.body, info.fileName);
    }

    if (response.find("\"message\":\"Not Found\"") != std::string::npos || info.tagName.empty()) {
        std::lock_guard<std::mutex> lock(m_mutex);
        info.tagName = "v" + m_currentVersion;
        m_releaseInfo = info;
        m_statusCustomMsg = L"Cato is up to date (v" + utf8ToWide(m_currentVersion) + L" is current). No newer release found.";
        m_status.store(UpdateStatus::UpToDate);
        return;
    }

    int cmp = compareVersions(info.tagName, m_currentVersion);
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_releaseInfo = info;
        if (cmp > 0) {
            m_statusCustomMsg = L"New Version Available: " + utf8ToWide(info.tagName) + L"!";
            m_status.store(UpdateStatus::UpdateAvailable);
        } else {
            m_statusCustomMsg = L"Cato is up to date (v" + utf8ToWide(m_currentVersion) + L" is the latest release).";
            m_status.store(UpdateStatus::UpToDate);
        }
    }
}

void UpdateManager::parseReleaseNotes(const std::string& body, UpdateReleaseInfo& info) {
    info.whatsNew.clear();
    info.newFeatures.clear();
    info.improvements.clear();
    info.bugFixes.clear();
    info.security.clear();
    info.knownIssues.clear();

    std::stringstream ss(body);
    std::string line;
    std::string currentSection = "whatsNew";

    while (std::getline(ss, line)) {
        std::string lower = toLowerAscii(line);

        if (lower.find("new feature") != std::string::npos) currentSection = "newFeatures";
        else if (lower.find("improvement") != std::string::npos) currentSection = "improvements";
        else if (lower.find("bug fix") != std::string::npos || lower.find("fixes") != std::string::npos) currentSection = "bugFixes";
        else if (lower.find("security") != std::string::npos) currentSection = "security";
        else if (lower.find("known issue") != std::string::npos) currentSection = "knownIssues";
        else if (lower.find("what's new") != std::string::npos || lower.find("whats new") != std::string::npos) currentSection = "whatsNew";
        else {
            if (currentSection == "newFeatures") info.newFeatures += line + "\n";
            else if (currentSection == "improvements") info.improvements += line + "\n";
            else if (currentSection == "bugFixes") info.bugFixes += line + "\n";
            else if (currentSection == "security") info.security += line + "\n";
            else if (currentSection == "knownIssues") info.knownIssues += line + "\n";
            else info.whatsNew += line + "\n";
        }
    }
}

void UpdateManager::startDownloadAsync() {
    UpdateStatus cur = m_status.load();
    if (cur == UpdateStatus::Downloading || cur == UpdateStatus::Verifying) {
        return;
    }

    size_t expectedSize = 0;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_releaseInfo.downloadUrl.empty()) return;
        expectedSize = m_releaseInfo.fileSize;
        m_statusCustomMsg.clear();
    }

    if (m_workerThread.joinable()) {
        m_workerThread.join();
    }

    m_downloadProgressPercent.store(0);
    m_bytesDownloaded.store(0);
    m_totalBytes.store(expectedSize);
    m_status.store(UpdateStatus::Downloading);

    m_workerThread = std::thread([this]() {
        workerDownloadUpdate();
    });
}

void UpdateManager::workerDownloadUpdate() {
    std::string downloadUrl;
    std::string fileName;
    std::string checksumsUrl;
    std::string expectedSha;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        downloadUrl = m_releaseInfo.downloadUrl;
        fileName = m_releaseInfo.fileName.empty() ? "Cato-Update.exe" : sanitizeFileName(m_releaseInfo.fileName);
        checksumsUrl = m_releaseInfo.checksumsUrl;
        expectedSha = m_releaseInfo.expectedSha256;
    }

    // Ensure HTTPS download URL
    if (toLowerAscii(downloadUrl).rfind("https://", 0) != 0) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_statusCustomMsg = L"Download blocked: insecure update URL.";
        m_status.store(UpdateStatus::DownloadFailed);
        return;
    }

    std::wstring updatesDir = getUpdatesDirectory();
    std::wstring targetPath = updatesDir + L"\\" + utf8ToWide(fileName);

    HINTERNET hInternet = InternetOpenW(
        L"Cato-Desktop-Companion/1.3.2",
        INTERNET_OPEN_TYPE_PRECONFIG,
        NULL,
        NULL,
        0
    );
    if (!hInternet) {
        m_status.store(UpdateStatus::DownloadFailed);
        return;
    }

    DWORD timeoutMs = 20000;
    InternetSetOptionW(hInternet, INTERNET_OPTION_CONNECT_TIMEOUT, &timeoutMs, sizeof(timeoutMs));
    InternetSetOptionW(hInternet, INTERNET_OPTION_RECEIVE_TIMEOUT, &timeoutMs, sizeof(timeoutMs));

    std::wstring wUrl = utf8ToWide(downloadUrl);
    HINTERNET hUrl = InternetOpenUrlW(
        hInternet,
        wUrl.c_str(),
        NULL,
        0,
        INTERNET_FLAG_RELOAD | INTERNET_FLAG_SECURE,
        0
    );
    if (!hUrl) {
        InternetCloseHandle(hInternet);
        m_status.store(UpdateStatus::DownloadFailed);
        return;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    DWORD statusIdx = 0;
    if (HttpQueryInfoW(hUrl, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &statusCode, &statusSize, &statusIdx)) {
        if (statusCode != 200) {
            InternetCloseHandle(hUrl);
            InternetCloseHandle(hInternet);
            m_status.store(UpdateStatus::DownloadFailed);
            return;
        }
    }

    DWORD contentLength = 0;
    DWORD sizeLength = sizeof(contentLength);
    DWORD index = 0;
    if (HttpQueryInfoW(hUrl, HTTP_QUERY_CONTENT_LENGTH | HTTP_QUERY_FLAG_NUMBER, &contentLength, &sizeLength, &index)) {
        m_totalBytes.store(contentLength);
    }

    std::ofstream ofs(targetPath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        InternetCloseHandle(hUrl);
        InternetCloseHandle(hInternet);
        m_status.store(UpdateStatus::DownloadFailed);
        return;
    }

    char buffer[8192];
    DWORD bytesRead = 0;
    size_t totalRead = 0;

    while (InternetReadFile(hUrl, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
        ofs.write(buffer, bytesRead);
        totalRead += bytesRead;
        m_bytesDownloaded.store(totalRead);

        size_t total = m_totalBytes.load();
        if (total > 0) {
            int pct = (int)std::min<size_t>(100, (totalRead * 100) / total);
            m_downloadProgressPercent.store(pct);
        }
    }

    ofs.close();
    InternetCloseHandle(hUrl);
    InternetCloseHandle(hInternet);

    if (totalRead < 2) {
        std::error_code ec;
        fs::remove(targetPath, ec);
        m_status.store(UpdateStatus::DownloadFailed);
        return;
    }

    // Verify PE magic header ("MZ")
    {
        std::ifstream chk(targetPath, std::ios::binary);
        char mz[2] = {0, 0};
        chk.read(mz, 2);
        if (!chk || mz[0] != 'M' || mz[1] != 'Z') {
            chk.close();
            std::error_code ec;
            fs::remove(targetPath, ec);
            std::lock_guard<std::mutex> lock(m_mutex);
            m_statusCustomMsg = L"Verification failed: downloaded file is not a valid Windows executable.";
            m_status.store(UpdateStatus::VerificationFailed);
            return;
        }
    }

    m_status.store(UpdateStatus::Verifying);

    // Fetch SHA256SUMS.txt if we didn't find the expected hash in release body
    if (expectedSha.empty() && !checksumsUrl.empty() && toLowerAscii(checksumsUrl).rfind("https://", 0) == 0) {
        std::string sumsText;
        if (downloadUrlToString(utf8ToWide(checksumsUrl), sumsText)) {
            expectedSha = extractSha256ForFile(sumsText, fileName);
        }
    }

    // Compute SHA-256 and FAIL CLOSED if hashing fails or hash is missing/mismatched
    std::string computedHash;
    if (!calculateFileSha256(targetPath, computedHash)) {
        std::error_code ec;
        fs::remove(targetPath, ec);
        std::lock_guard<std::mutex> lock(m_mutex);
        m_statusCustomMsg = L"Verification failed: unable to compute SHA-256 checksum.";
        m_status.store(UpdateStatus::VerificationFailed);
        return;
    }

    if (expectedSha.empty() || toLowerAscii(expectedSha) != toLowerAscii(computedHash)) {
        std::error_code ec;
        fs::remove(targetPath, ec);
        std::lock_guard<std::mutex> lock(m_mutex);
        m_statusCustomMsg = expectedSha.empty()
            ? L"Verification failed: release does not publish a SHA-256 checksum."
            : L"Verification failed: SHA-256 checksum mismatch!";
        m_status.store(UpdateStatus::VerificationFailed);
        return;
    }

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_releaseInfo.expectedSha256 = expectedSha;
        m_downloadedFilePath = targetPath;
        m_statusCustomMsg = L"Update verified (SHA-256 OK) and ready to install!";
        m_downloadProgressPercent.store(100);
        m_status.store(UpdateStatus::ReadyToInstall);
    }
}

bool UpdateManager::calculateFileSha256(const std::wstring& filePath, std::string& outHexHash) {
    HCRYPTPROV hProv = 0;
    HCRYPTHASH hHash = 0;

    if (!CryptAcquireContextW(&hProv, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) {
        return false;
    }

    if (!CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hHash)) {
        CryptReleaseContext(hProv, 0);
        return false;
    }

    HANDLE hFile = CreateFileW(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        CryptDestroyHash(hHash);
        CryptReleaseContext(hProv, 0);
        return false;
    }

    BYTE buffer[8192];
    DWORD bytesRead = 0;
    bool success = true;

    while (ReadFile(hFile, buffer, sizeof(buffer), &bytesRead, NULL) && bytesRead > 0) {
        if (!CryptHashData(hHash, buffer, bytesRead, 0)) {
            success = false;
            break;
        }
    }

    CloseHandle(hFile);

    if (success) {
        BYTE hashBytes[32];
        DWORD hashLen = sizeof(hashBytes);
        if (CryptGetHashParam(hHash, HP_HASHVAL, hashBytes, &hashLen, 0)) {
            std::stringstream ss;
            for (DWORD i = 0; i < hashLen; i++) {
                ss << std::hex << std::setw(2) << std::setfill('0') << (int)hashBytes[i];
            }
            outHexHash = ss.str();
        } else {
            success = false;
        }
    }

    CryptDestroyHash(hHash);
    CryptReleaseContext(hProv, 0);
    return success;
}

bool UpdateManager::launchInstaller() {
    std::wstring downloadedPath;
    std::string fileName;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_status.load() != UpdateStatus::ReadyToInstall || m_downloadedFilePath.empty()) {
            return false;
        }
        downloadedPath = m_downloadedFilePath;
        fileName = m_releaseInfo.fileName;
    }

    // If target package is an Inno Setup installer executable, launch it directly
    std::string lowerName = toLowerAscii(fileName);
    if (lowerName.find("setup") != std::string::npos) {
        HINSTANCE hInst = ShellExecuteW(NULL, L"open", downloadedPath.c_str(), NULL, NULL, SW_SHOWNORMAL);
        if ((uintptr_t)hInst > 32) {
            m_status.store(UpdateStatus::Installing);
            return true;
        }
        m_status.store(UpdateStatus::InstallFailed);
        return false;
    }

    WCHAR currentExePath[MAX_PATH] = {0};
    if (GetModuleFileNameW(NULL, currentExePath, MAX_PATH) == 0) {
        m_status.store(UpdateStatus::InstallFailed);
        return false;
    }

    std::wstring batchPath = getUpdatesDirectory() + L"\\cato_updater.bat";
    std::ofstream ofs(batchPath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        m_status.store(UpdateStatus::InstallFailed);
        return false;
    }

    std::string curExeUtf8 = escapeBatchPath(wideToUtf8(currentExePath));
    std::string dlPathUtf8 = escapeBatchPath(wideToUtf8(downloadedPath));
    DWORD curPid = GetCurrentProcessId();

    ofs << "@echo off\r\n"
        << "chcp 65001 > nul\r\n"
        << "set RETRIES=0\r\n"
        << "timeout /t 2 /nobreak > nul\r\n"
        << ":waitloop\r\n"
        << "tasklist /FI \"PID eq " << curPid << "\" 2>nul | find \"" << curPid << "\" > nul\r\n"
        << "if errorlevel 1 goto proceed\r\n"
        << "set /a RETRIES+=1\r\n"
        << "if %RETRIES% GEQ 30 goto proceed\r\n"
        << "timeout /t 1 /nobreak > nul\r\n"
        << "goto waitloop\r\n"
        << ":proceed\r\n"
        << "copy /Y \"" << curExeUtf8 << "\" \"" << curExeUtf8 << ".bak\" > nul\r\n"
        << "copy /Y \"" << dlPathUtf8 << "\" \"" << curExeUtf8 << "\" > nul\r\n"
        << "if errorlevel 1 (\r\n"
        << "    copy /Y \"" << curExeUtf8 << ".bak\" \"" << curExeUtf8 << "\" > nul\r\n"
        << ")\r\n"
        << "start \"\" \"" << curExeUtf8 << "\"\r\n"
        << "del \"%~f0\" > nul 2>&1\r\n"
        << "exit\r\n";
    ofs.close();

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    // Avoid /V:ON so Windows paths containing '!' are never corrupted by delayed expansion
    std::wstring cmd = L"cmd.exe /C \"" + batchPath + L"\"";
    std::vector<WCHAR> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(0);

    if (CreateProcessW(NULL, cmdBuf.data(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        m_status.store(UpdateStatus::Installing);
        return true;
    }

    m_status.store(UpdateStatus::InstallFailed);
    return false;
}

} // namespace cato
