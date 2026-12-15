#pragma once
#include <string>
#include <vector>
#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include <windows.h>

namespace cato {

enum class UpdateStatus {
    Idle,
    Checking,
    UpdateAvailable,
    UpToDate,
    CheckFailed,
    Downloading,
    DownloadComplete,
    DownloadFailed,
    Verifying,
    VerificationFailed,
    ReadyToInstall,
    Installing,
    InstallFailed
};

struct UpdateReleaseInfo {
    std::string tagName;        // e.g. "v1.3.0"
    std::string name;           // e.g. "CATO v1.3.0 — THE ROYAL ACCESSORIES EDITION"
    std::string publishedAt;    // e.g. "2026-11-24"
    std::string body;           // Raw Markdown body
    std::string downloadUrl;    // URL to Cato-vX.Y.Z-Setup-x64.exe or Cato.exe
    std::string fileName;       // Target filename
    std::string checksumsUrl;   // URL to SHA256SUMS.txt asset if available
    size_t fileSize = 0;
    std::string expectedSha256; // Expected lowercase hex SHA-256 hash

    // Structured parsed release notes
    std::string whatsNew;
    std::string newFeatures;
    std::string improvements;
    std::string bugFixes;
    std::string security;
    std::string knownIssues;
};

class UpdateManager {
public:
    UpdateManager();
    ~UpdateManager();

    void checkForUpdatesAsync(bool manualTrigger = true);
    void startDownloadAsync();
    bool launchInstaller();

    UpdateStatus getStatus() const { return m_status.load(); }
    std::wstring getStatusMessage() const;

    bool isUpdateAvailable() const {
        UpdateStatus st = m_status.load();
        return st == UpdateStatus::UpdateAvailable ||
               st == UpdateStatus::DownloadComplete ||
               st == UpdateStatus::ReadyToInstall;
    }

    // Thread-safe snapshot copy of release info
    UpdateReleaseInfo getReleaseInfo() const;

    int getDownloadProgressPercent() const { return m_downloadProgressPercent.load(); }
    size_t getBytesDownloaded() const { return m_bytesDownloaded.load(); }
    size_t getTotalBytes() const { return m_totalBytes.load(); }

    const std::string& getCurrentVersion() const { return m_currentVersion; }
    bool isAutoCheckEnabled() const { return m_autoCheckEnabled.load(); }
    void setAutoCheckEnabled(bool en) { m_autoCheckEnabled.store(en); }

    bool isNotifyOnUpdateEnabled() const { return m_notifyOnUpdate.load(); }
    void setNotifyOnUpdateEnabled(bool en) { m_notifyOnUpdate.store(en); }

    bool isAutoDownloadEnabled() const { return m_autoDownloadEnabled.load(); }
    void setAutoDownloadEnabled(bool en) { m_autoDownloadEnabled.store(en); }

    bool isAutoInstallEnabled() const { return m_autoInstallEnabled.load(); }
    void setAutoInstallEnabled(bool en) { m_autoInstallEnabled.store(en); }

    static std::wstring getUpdatesDirectory();
    static bool calculateFileSha256(const std::wstring& filePath, std::string& outHexHash);

    // Helpers to compare semantic versions: returns 1 if vA > vB, -1 if vA < vB, 0 if equal
    static int compareVersions(const std::string& vA, const std::string& vB);

private:
    void workerCheckUpdate();
    void workerDownloadUpdate();
    static void parseReleaseNotes(const std::string& body, UpdateReleaseInfo& info);
    static std::string extractSha256ForFile(const std::string& text, const std::string& fileName);
    static bool downloadUrlToString(const std::wstring& url, std::string& outBody);

    mutable std::mutex m_mutex;
    std::atomic<UpdateStatus> m_status{UpdateStatus::Idle};
    std::atomic<int> m_downloadProgressPercent{0};
    std::atomic<size_t> m_bytesDownloaded{0};
    std::atomic<size_t> m_totalBytes{0};

    std::string m_currentVersion = "1.3.2";
    UpdateReleaseInfo m_releaseInfo;
    std::wstring m_downloadedFilePath;
    std::wstring m_statusCustomMsg;

    std::atomic<bool> m_autoCheckEnabled{true};
    std::atomic<bool> m_notifyOnUpdate{true};
    std::atomic<bool> m_autoDownloadEnabled{false};
    std::atomic<bool> m_autoInstallEnabled{false};
    std::thread m_workerThread;
};

} // namespace cato
