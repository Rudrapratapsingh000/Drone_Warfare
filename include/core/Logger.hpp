#pragma once

#include <fstream>
#include <mutex>
#include <string>

namespace dw {

enum class LogLevel {
    Debug,
    Info,
    Warn,
    Error
};

class Logger {
public:
    static Logger& Instance();

    void SetLogFile(const std::string& path);
    void SetMinLevel(LogLevel level);
    void Log(LogLevel level, const std::string& tag, const std::string& message);

private:
    Logger() = default;
    ~Logger();

    std::mutex mutex_;
    std::ofstream file_;
    LogLevel minLevel_ = LogLevel::Info;
};

#define DW_LOG_DEBUG(tag, msg) ::dw::Logger::Instance().Log(::dw::LogLevel::Debug, (tag), (msg))
#define DW_LOG_INFO(tag, msg)  ::dw::Logger::Instance().Log(::dw::LogLevel::Info,  (tag), (msg))
#define DW_LOG_WARN(tag, msg)  ::dw::Logger::Instance().Log(::dw::LogLevel::Warn,  (tag), (msg))
#define DW_LOG_ERROR(tag, msg) ::dw::Logger::Instance().Log(::dw::LogLevel::Error, (tag), (msg))

} // namespace dw
