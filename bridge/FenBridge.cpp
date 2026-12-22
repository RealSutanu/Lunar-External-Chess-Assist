#include "bridge/FenBridge.hpp"
#include "core/Chess.hpp"
#include "core/Logger.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <nlohmann/json.hpp>
#include <chrono>
#include <sstream>

using json = nlohmann::json;

namespace lca {

static uint64_t bridgeNowMs() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}

FenBridgeServer::~FenBridgeServer() {
    stop();
}

bool FenBridgeServer::start(int port) {
    stop();
    port_ = port;

    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        LCA_LOG_ERROR("FenBridge", "WSAStartup failed");
        return false;
    }

    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        WSACleanup();
        return false;
    }

    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(port_));
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR ||
        listen(s, 8) == SOCKET_ERROR) {
        closesocket(s);
        WSACleanup();
        LCA_LOG_WARN("FenBridge", "Failed to bind 127.0.0.1:" + std::to_string(port_));
        return false;
    }

    listenSock_ = static_cast<uintptr_t>(s);
    running_.store(true);
    thread_ = std::thread(&FenBridgeServer::serverLoop, this);
    LCA_LOG_INFO("FenBridge", "Listening on http://127.0.0.1:" + std::to_string(port_));
    return true;
}

void FenBridgeServer::stop() {
    if (!running_.exchange(false)) return;
    if (listenSock_ != ~0ULL) {
        closesocket(static_cast<SOCKET>(listenSock_));
        listenSock_ = ~0ULL;
    }
    if (thread_.joinable()) thread_.join();
    WSACleanup();
}

void FenBridgeServer::setUpdateCallback(std::function<void(const BridgeUpdate&)> cb) {
    std::lock_guard<std::mutex> lock(mutex_);
    onUpdate_ = std::move(cb);
}

bool FenBridgeServer::hasRecentClient(int withinMs) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (lastPacketMs_ == 0) return false;
    return (bridgeNowMs() - lastPacketMs_) <= static_cast<uint64_t>(withinMs);
}

std::string FenBridgeServer::lastSite() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return lastSite_;
}

void FenBridgeServer::serverLoop() {
    while (running_.load()) {
        SOCKET ls = static_cast<SOCKET>(listenSock_);
        if (ls == INVALID_SOCKET) break;

        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(ls, &rfds);
        timeval tv{0, 50000}; // 50ms
        int sel = select(0, &rfds, nullptr, nullptr, &tv);
        if (sel <= 0) continue;

        SOCKET client = accept(ls, nullptr, nullptr);
        if (client == INVALID_SOCKET) {
            if (!running_.load()) break;
            continue;
        }
        handleClient(static_cast<uintptr_t>(client));
        closesocket(client);
    }
}

void FenBridgeServer::handleClient(uintptr_t clientSock) {
    SOCKET s = static_cast<SOCKET>(clientSock);
    DWORD timeout = 250;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));

    char buf[8192];
    std::string req;
    bool sentContinue = false;
    while (req.size() < 16384) {
        int n = recv(s, buf, sizeof(buf), 0);
        if (n <= 0) break;
        req.append(buf, n);
        auto hdrEnd = req.find("\r\n\r\n");
        if (hdrEnd != std::string::npos) {
            if (!sentContinue && (req.find("100-continue") != std::string::npos || req.find("100-Continue") != std::string::npos)) {
                const char* cont = "HTTP/1.1 100 Continue\r\n\r\n";
                send(s, cont, 25, 0);
                sentContinue = true;
            }
            size_t contentLen = 0;
            auto clPos = req.find("Content-Length:");
            if (clPos == std::string::npos) clPos = req.find("content-length:");
            if (clPos != std::string::npos && clPos < hdrEnd) {
                try { contentLen = static_cast<size_t>(std::stoul(req.substr(clPos + 15))); } catch (...) {}
            }
            if (req.size() >= hdrEnd + 4 + contentLen) break;
        }
    }
    if (req.empty()) return;

    auto sendHttp = [&](const char* status, const std::string& body) {
        std::ostringstream oss;
        oss << "HTTP/1.1 " << status << "\r\n"
            << "Access-Control-Allow-Origin: *\r\n"
            << "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
            << "Access-Control-Allow-Headers: Content-Type\r\n"
            << "Content-Type: application/json\r\n"
            << "Content-Length: " << body.size() << "\r\n"
            << "Connection: close\r\n\r\n"
            << body;
        std::string resp = oss.str();
        send(s, resp.data(), static_cast<int>(resp.size()), 0);
    };

    if (req.rfind("OPTIONS ", 0) == 0) {
        sendHttp("204 No Content", "");
        return;
    }

    if (req.rfind("GET /status", 0) == 0) {
        sendHttp("200 OK", "{\"ok\":true,\"app\":\"LunarChessAssist\"}");
        return;
    }

    if (req.rfind("POST /fen", 0) == 0) {
        auto bodyPos = req.find("\r\n\r\n");
        std::string body = (bodyPos != std::string::npos) ? req.substr(bodyPos + 4) : "";
        bool accepted = false;
        try {
            auto j = json::parse(body);
            std::string fen = j.value("fen", "");
            BoardState test;
            if (!fen.empty() && test.setFromFen(fen)) {
                BridgeUpdate upd;
                upd.fen = test.toFen();
                if (j.contains("flipped") && j["flipped"].is_boolean()) {
                    upd.hasFlipped = true;
                    upd.flipped = j["flipped"].get<bool>();
                }
                if (j.contains("playingAs") && j["playingAs"].is_string()) {
                    std::string pa = j["playingAs"].get<std::string>();
                    if (pa == "w" || pa == "W") { upd.hasPlayingAs = true; upd.playingAs = Side::White; }
                    else if (pa == "b" || pa == "B") { upd.hasPlayingAs = true; upd.playingAs = Side::Black; }
                }
                if (j.contains("rect") && j["rect"].is_object()) {
                    const auto& rj = j["rect"];
                    RectI rr{
                        rj.value("x", 0),
                        rj.value("y", 0),
                        rj.value("w", 0),
                        rj.value("h", 0)
                    };
                    if (rr.valid()) {
                        upd.hasRect = true;
                        upd.rect = rr;
                    }
                }
                upd.site = j.value("site", "Browser");
                upd.timestampMs = bridgeNowMs();

                std::function<void(const BridgeUpdate&)> cb;
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    lastPacketMs_ = upd.timestampMs;
                    lastSite_ = upd.site;
                    cb = onUpdate_;
                }
                if (cb) cb(upd);
                accepted = true;
            }
        } catch (...) {
            accepted = false;
        }

        sendHttp("200 OK", accepted ? "{\"ok\":true}" : "{\"ok\":false}");
        return;
    }

    sendHttp("404 Not Found", "{\"ok\":false}");
}

bool FenBridgeServer::pollClipboardFen(std::string& outFen) {
    if (!IsClipboardFormatAvailable(CF_TEXT)) return false;
    if (!OpenClipboard(nullptr)) return false;
    HANDLE hData = GetClipboardData(CF_TEXT);
    std::string text;
    if (hData) {
        const char* psz = static_cast<const char*>(GlobalLock(hData));
        if (psz) {
            text = psz;
            GlobalUnlock(hData);
        }
    }
    CloseClipboard();

    // Trim whitespace
    while (!text.empty() && (text.back() == '\r' || text.back() == '\n' || text.back() == ' ')) text.pop_back();
    size_t start = 0;
    while (start < text.size() && text[start] == ' ') ++start;
    if (start > 0) text = text.substr(start);

    if (text.size() < 15 || text.size() > 120) return false;
    BoardState b;
    if (!b.setFromFen(text)) return false;
    outFen = b.toFen();
    return true;
}

} // namespace lca
