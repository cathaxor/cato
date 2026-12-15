#include "log.h"
#include <fstream>
#include <mutex>
#include <shlobj.h>
#include <iomanip>
#include <sstream>
#include <cstring>

namespace cato {

static std::mutex g_logMutex;
static WCHAR g_crashLogPath[MAX_PATH] = L"cato.log";
static constexpr uint64_t MAX_LOG_FILE_BYTES = 2 * 1024 * 1024; // 2 MB rotation threshold

static std::wstring getAppDataCatoDir() {
    WCHAR appData[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appData))) {
        std::wstring path = std::wstring(appData) + L"\\Cato";
        CreateDirectoryW(path.c_str(), NULL);
        return path;
    }
    return L".";
}

std::wstring Logger::getLogFilePath() {
    return getAppDataCatoDir() + L"\\cato.log";
}

static void rotateLogIfOversized(const std::wstring& logPath) {
    WIN32_FILE_ATTRIBUTE_DATA attr = {};
    if (GetFileAttributesExW(logPath.c_str(), GetFileExInfoStandard, &attr)) {
        uint64_t fileSize = ((uint64_t)attr.nFileSizeHigh << 32) | attr.nFileSizeLow;
        if (fileSize >= MAX_LOG_FILE_BYTES) {
            std::wstring backupPath = logPath + L".old";
            MoveFileExW(logPath.c_str(), backupPath.c_str(), MOVEFILE_REPLACE_EXISTING);
        }
    }
}

// Lock-free, allocation-free crash logger safe for unhandled exception context
static LONG WINAPI unhandledCrashFilter(EXCEPTION_POINTERS* pException) {
    DWORD code = (pException && pException->ExceptionRecord) ? pException->ExceptionRecord->ExceptionCode : 0;

    char buf[96];
    const char prefix[] = "[FATAL] UNHANDLED EXCEPTION: Code 0x";
    size_t pos = sizeof(prefix) - 1;
    std::memcpy(buf, prefix, pos);

    const char hexDigits[] = "0123456789ABCDEF";
    for (int shift = 28; shift >= 0; shift -= 4) {
        buf[pos++] = hexDigits[(code >> shift) & 0xF];
    }
    buf[pos++] = '\r';
    buf[pos++] = '\n';

    HANDLE hFile = CreateFileW(
        g_crashLogPath,
        FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );
    if (hFile != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(hFile, buf, (DWORD)pos, &written, NULL);
        CloseHandle(hFile);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void Logger::init() {
    std::wstring logPath = getLogFilePath();
    wcsncpy_s(g_crashLogPath, logPath.c_str(), _TRUNCATE);
    rotateLogIfOversized(logPath);
    SetUnhandledExceptionFilter(unhandledCrashFilter);
    logInfo("Cato Desktop Companion (C++20 / OpenGL) initialized.");
}

void Logger::log(const std::string& level, const std::string& message) {
    std::lock_guard<std::mutex> lock(g_logMutex);

    SYSTEMTIME st;
    GetLocalTime(&st);

    std::ostringstream timeSs;
    timeSs << std::setfill('0')
           << std::setw(4) << st.wYear << "-"
           << std::setw(2) << st.wMonth << "-"
           << std::setw(2) << st.wDay << " "
           << std::setw(2) << st.wHour << ":"
           << std::setw(2) << st.wMinute << ":"
           << std::setw(2) << st.wSecond << "."
           << std::setw(3) << st.wMilliseconds;

    std::wstring logPath = getLogFilePath();
    rotateLogIfOversized(logPath);
    std::ofstream ofs(logPath, std::ios::app);
    if (ofs.is_open()) {
        ofs << "[" << timeSs.str() << "] [" << level << "] " << message << "\n";
    }
}

void Logger::logInfo(const std::string& message) {
    log("INFO", message);
}

void Logger::logError(const std::string& message) {
    log("ERROR", message);
}

} // namespace cato
