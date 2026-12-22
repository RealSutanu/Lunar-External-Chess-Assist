#pragma once

#include "core/Types.hpp"
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace lca {

struct BridgeUpdate {
    std::string fen;
    bool hasFlipped = false;
    bool flipped = false;
    bool hasPlayingAs = false;
    Side playingAs = Side::White;
    bool hasRect = false;
    RectI rect{};
    std::string site;
    uint64_t timestampMs = 0;
};

class FenBridgeServer {
public:
    FenBridgeServer() = default;
    ~FenBridgeServer();

    bool start(int port = 27182);
    void stop();
    bool isRunning() const { return running_.load(); }
    int port() const { return port_; }

    void setUpdateCallback(std::function<void(const BridgeUpdate&)> cb);
    bool hasRecentClient(int withinMs = 5000) const;
    std::string lastSite() const;

    // Poll Windows clipboard for a valid FEN string
    static bool pollClipboardFen(std::string& outFen);

private:
    void serverLoop();
    void handleClient(uintptr_t clientSock);

    std::atomic<bool> running_{false};
    int port_ = 27182;
    uintptr_t listenSock_ = ~0ULL;
    std::thread thread_;

    mutable std::mutex mutex_;
    std::function<void(const BridgeUpdate&)> onUpdate_;
    uint64_t lastPacketMs_ = 0;
    std::string lastSite_;
};

} // namespace lca
