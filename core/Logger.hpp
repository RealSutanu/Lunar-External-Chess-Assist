#pragma once

#include <string>
#include <mutex>
#include <fstream>
#include <atomic>

namespace lca {

enum class LogLevel : int {
    Debug = 0,
    Info  = 1,
    Warn  = 2,
    Error = 3
};

class Logger {
public:
    static Logger& instance();

    void init(const std::string& logDir, size_t maxBytes = 2 * 1024 * 1024, int maxFiles = 3);
    void setDebugEnabled(bool enabled);
    bool isDebugEnabled() const;

    void log(LogLevel level, const char* module, const std::string& msg);

private:
    Logger() = default;
    ~Logger();

    void rotateIfNeeded();

    mutable std::mutex mutex_;
    std::ofstream file_;
    std::string logDir_;
    std::string basePath_;
    size_t maxBytes_ = 2 * 1024 * 1024;
    int maxFiles_ = 3;
    std::atomic<bool> debugEnabled_{false};
    bool initialized_ = false;
};

#define LCA_LOG_DEBUG(mod, msg) ::lca::Logger::instance().log(::lca::LogLevel::Debug, mod, msg)
#define LCA_LOG_INFO(mod, msg)  ::lca::Logger::instance().log(::lca::LogLevel::Info,  mod, msg)
#define LCA_LOG_WARN(mod, msg)  ::lca::Logger::instance().log(::lca::LogLevel::Warn,  mod, msg)
#define LCA_LOG_ERROR(mod, msg) ::lca::Logger::instance().log(::lca::LogLevel::Error, mod, msg)

} // namespace lca
