#pragma once
#include <string>
#include <windows.h>

namespace cato {

class Logger {
public:
    static void init();
    static void log(const std::string& level, const std::string& message);
    static void logInfo(const std::string& message);
    static void logError(const std::string& message);
    static std::wstring getLogFilePath();
};

} // namespace cato
