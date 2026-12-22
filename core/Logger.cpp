#include "core/Logger.hpp"

#include <filesystem>
#include <chrono>
#include <iomanip>
#include <sstream>

namespace fs = std::filesystem;

namespace lca {

Logger& Logger::instance() {
    static Logger inst;
    return inst;
}

Logger::~Logger() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (file_.is_open()) {
        file_.flush();
        file_.close();
    }
}

void Logger::init(const std::string& logDir, size_t maxBytes, int maxFiles) {
    std::lock_guard<std::mutex> lock(mutex_);
    logDir_ = logDir;
    maxBytes_ = maxBytes;
    maxFiles_ = maxFiles;
    std::error_code ec;
    fs::create_directories(logDir_, ec);
    basePath_ = (fs::path(logDir_) / "lca.log").string();
    file_.open(basePath_, std::ios::app);
    initialized_ = file_.is_open();
}

void Logger::setDebugEnabled(bool enabled) {
    debugEnabled_.store(enabled, std::memory_order_relaxed);
}

bool Logger::isDebugEnabled() const {
    return debugEnabled_.load(std::memory_order_relaxed);
}

void Logger::rotateIfNeeded() {
    if (!initialized_) return;
    std::error_code ec;
    if (!fs::exists(basePath_, ec)) return;
    auto sz = fs::file_size(basePath_, ec);
    if (ec || sz < maxBytes_) return;

    file_.close();
    for (int i = maxFiles_ - 1; i >= 1; --i) {
        fs::path src = fs::path(logDir_) / ("lca." + std::to_string(i) + ".log");
        fs::path dst = fs::path(logDir_) / ("lca." + std::to_string(i + 1) + ".log");
        if (fs::exists(dst, ec)) fs::remove(dst, ec);
        if (fs::exists(src, ec)) fs::rename(src, dst, ec);
    }
    fs::path firstBackup = fs::path(logDir_) / "lca.1.log";
    if (fs::exists(firstBackup, ec)) fs::remove(firstBackup, ec);
    fs::rename(basePath_, firstBackup, ec);
    file_.open(basePath_, std::ios::app);
}

void Logger::log(LogLevel level, const char* module, const std::string& msg) {
    if (level == LogLevel::Debug && !debugEnabled_.load(std::memory_order_relaxed)) {
        return;
    }

    auto now = std::chrono::system_clock::now();
    auto tt = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

    std::tm tmLocal{};
    localtime_s(&tmLocal, &tt);

    const char* lvlStr = "INFO ";
    switch (level) {
        case LogLevel::Debug: lvlStr = "DEBUG"; break;
        case LogLevel::Info:  lvlStr = "INFO "; break;
        case LogLevel::Warn:  lvlStr = "WARN "; break;
        case LogLevel::Error: lvlStr = "ERROR"; break;
    }

    std::ostringstream oss;
    oss << std::put_time(&tmLocal, "%Y-%m-%d %H:%M:%S")
        << '.' << std::setw(3) << std::setfill('0') << ms.count()
        << " [" << lvlStr << "] [" << (module ? module : "Core") << "] " << msg << "\n";

    std::lock_guard<std::mutex> lock(mutex_);
    if (!initialized_) return;
    rotateIfNeeded();
    if (file_.is_open()) {
        file_ << oss.str();
        file_.flush();
    }
}

} // namespace lca
