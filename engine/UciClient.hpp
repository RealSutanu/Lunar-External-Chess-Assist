#pragma once

#include "core/Types.hpp"
#include "engine/UciOption.hpp"

#include <windows.h>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace lca {

struct SearchLimits {
    int depth = 0;
    int moveTimeMs = 0;
    uint64_t nodes = 0;
    bool infinite = false;
};

class UciClient {
public:
    UciClient() = default;
    ~UciClient();

    bool start(const std::string& exePath, const std::string& id, const std::string& args = "");
    void stop();
    bool isRunning() const { return running_.load(); }
    bool isRestarting() const { return restarting_.load(); }

    void sendRaw(const std::string& cmd);
    void setOption(const std::string& name, const std::string& value);
    void setOptionButton(const std::string& name);
    void newGame();
    void startSearch(const std::string& fen, const SearchLimits& limits);
    void stopSearch();

    EngineSnapshot snapshot() const;
    std::vector<UciOption> options() const;
    std::vector<std::string> recentLogLines() const;

    bool waitReady(int timeoutMs = 3000);

private:
    bool spawnProcess();
    void killProcess();
    void readerLoop();
    void handleLine(const std::string& line);

    std::string exePath_;
    std::string args_;
    std::string id_;

    HANDLE hJob_ = nullptr;
    HANDLE hProcess_ = nullptr;
    HANDLE hChildStdinWrite_ = nullptr;
    HANDLE hChildStdoutRead_ = nullptr;

    std::thread readerThread_;
    std::atomic<bool> stopRequested_{false};
    std::atomic<bool> running_{false};
    std::atomic<bool> restarting_{false};
    std::atomic<bool> uciOk_{false};
    std::atomic<bool> readyOk_{false};
    int crashRestarts_ = 0;
    int pendingStops_ = 0;

    mutable std::mutex stateMutex_;
    EngineSnapshot snap_;
    std::vector<UciOption> options_;
    std::vector<std::string> logLines_;

    std::mutex cvMutex_;
    std::condition_variable cv_;
    std::mutex writeMutex_;
};

} // namespace lca
