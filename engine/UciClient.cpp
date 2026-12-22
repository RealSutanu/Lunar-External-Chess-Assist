#include "engine/UciClient.hpp"
#include "core/Logger.hpp"

#include <sstream>
#include <algorithm>
#include <chrono>

namespace lca {

static std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int sz = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(sz > 0 ? sz - 1 : 0, L'\0');
    if (sz > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), sz);
    return w;
}

UciClient::~UciClient() {
    stop();
}

bool UciClient::start(const std::string& exePath, const std::string& id, const std::string& args) {
    stop();
    exePath_ = exePath;
    args_ = args;
    id_ = id;
    stopRequested_.store(false);
    restarting_.store(false);
    crashRestarts_ = 0;

    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        snap_ = EngineSnapshot{};
        snap_.engineId = id;
        snap_.engineName = id;
        pendingStops_ = 0;
        options_.clear();
        logLines_.clear();
    }

    if (!spawnProcess()) return false;
    readerThread_ = std::thread(&UciClient::readerLoop, this);

    sendRaw("uci");
    std::unique_lock<std::mutex> lk(cvMutex_);
    cv_.wait_for(lk, std::chrono::milliseconds(6000), [&] { return uciOk_.load() || !running_.load(); });
    return uciOk_.load();
}

void UciClient::stop() {
    stopRequested_.store(true);
    if (running_.load()) {
        sendRaw("quit");
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }
    killProcess();
    if (readerThread_.joinable()) {
        readerThread_.join();
    }
    running_.store(false);
}

bool UciClient::spawnProcess() {
    killProcess();
    uciOk_.store(false);
    readyOk_.store(false);

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE childOutRead = nullptr, childOutWrite = nullptr;
    HANDLE childInRead = nullptr, childInWrite = nullptr;
    if (!CreatePipe(&childOutRead, &childOutWrite, &sa, 0)) return false;
    SetHandleInformation(childOutRead, HANDLE_FLAG_INHERIT, 0);

    if (!CreatePipe(&childInRead, &childInWrite, &sa, 0)) {
        CloseHandle(childOutRead);
        CloseHandle(childOutWrite);
        return false;
    }
    SetHandleInformation(childInWrite, HANDLE_FLAG_INHERIT, 0);

    hJob_ = CreateJobObjectW(nullptr, nullptr);
    if (hJob_) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
        jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(hJob_, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli));
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = childOutWrite;
    si.hStdError  = childOutWrite;
    si.hStdInput  = childInRead;

    PROCESS_INFORMATION pi{};
    std::wstring wExe = utf8ToWide(exePath_);
    std::wstring wArgs = utf8ToWide(args_);
    bool isBatch = false;
    if (wExe.size() >= 4) {
        std::wstring tail = wExe.substr(wExe.size() - 4);
        for (auto& ch : tail) ch = static_cast<wchar_t>(towlower(ch));
        isBatch = (tail == L".bat" || tail == L".cmd");
    }

    std::wstring cmdLine;
    if (isBatch) {
        cmdLine = L"cmd.exe /c \"\"" + wExe + L"\"" + (wArgs.empty() ? L"" : L" " + wArgs) + L"\"";
    } else {
        cmdLine = L"\"" + wExe + L"\"" + (wArgs.empty() ? L"" : L" " + wArgs);
    }

    std::wstring workDir;
    auto slash = wExe.find_last_of(L"\\/");
    if (slash != std::wstring::npos) workDir = wExe.substr(0, slash);

    BOOL ok = CreateProcessW(
        isBatch ? nullptr : wExe.c_str(),
        cmdLine.data(),
        nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW | CREATE_SUSPENDED,
        nullptr,
        workDir.empty() ? nullptr : workDir.c_str(),
        &si, &pi);

    CloseHandle(childOutWrite);
    CloseHandle(childInRead);

    if (!ok) {
        CloseHandle(childOutRead);
        CloseHandle(childInWrite);
        if (hJob_) { CloseHandle(hJob_); hJob_ = nullptr; }
        LCA_LOG_ERROR("UciClient", "CreateProcessW failed for " + exePath_);
        return false;
    }

    if (hJob_) AssignProcessToJobObject(hJob_, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);

    hProcess_ = pi.hProcess;
    hChildStdinWrite_ = childInWrite;
    hChildStdoutRead_ = childOutRead;
    running_.store(true);
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        snap_.running = true;
    }
    LCA_LOG_INFO("UciClient", "Spawned engine: " + exePath_);
    return true;
}

void UciClient::killProcess() {
    // Terminate child process & job first so its stdout write-end closes and unblocks ReadFile cleanly
    if (hProcess_) {
        TerminateProcess(hProcess_, 0);
        CloseHandle(hProcess_);
        hProcess_ = nullptr;
    }
    if (hJob_) {
        CloseHandle(hJob_);
        hJob_ = nullptr;
    }
    if (hChildStdinWrite_) { CloseHandle(hChildStdinWrite_); hChildStdinWrite_ = nullptr; }
    if (readerThread_.joinable() && readerThread_.get_id() != std::this_thread::get_id()) {
        CancelSynchronousIo(reinterpret_cast<HANDLE>(readerThread_.native_handle()));
    }
    if (hChildStdoutRead_) { CloseHandle(hChildStdoutRead_); hChildStdoutRead_ = nullptr; }
    running_.store(false);
    std::lock_guard<std::mutex> lock(stateMutex_);
    snap_.running = false;
    snap_.searching = false;
    pendingStops_ = 0;
}

void UciClient::sendRaw(const std::string& cmd) {
    std::lock_guard<std::mutex> lock(writeMutex_);
    if (!hChildStdinWrite_) return;
    std::string line = cmd + "\n";
    DWORD written = 0;
    WriteFile(hChildStdinWrite_, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
}

void UciClient::setOption(const std::string& name, const std::string& value) {
    sendRaw("setoption name " + name + " value " + value);
    std::lock_guard<std::mutex> lock(stateMutex_);
    for (auto& o : options_) {
        if (o.name == name) {
            o.currentValue = value;
            break;
        }
    }
}

void UciClient::setOptionButton(const std::string& name) {
    sendRaw("setoption name " + name);
}

void UciClient::newGame() {
    sendRaw("ucinewgame");
}

void UciClient::startSearch(const std::string& fen, const SearchLimits& limits) {
    if (!running_.load()) return;
    stopSearch();
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        snap_.currentFen = fen;
        snap_.lines.clear();
        snap_.bestMoveUci.clear();
        snap_.ponderMoveUci.clear();
        snap_.searching = true;
    }
    sendRaw("position fen " + fen);
    std::ostringstream go;
    go << "go";
    if (limits.infinite) {
        go << " infinite";
    } else {
        if (limits.depth > 0) go << " depth " << limits.depth;
        if (limits.moveTimeMs > 0) go << " movetime " << limits.moveTimeMs;
        if (limits.nodes > 0) go << " nodes " << limits.nodes;
        if (limits.depth <= 0 && limits.moveTimeMs <= 0 && limits.nodes == 0) {
            go << " movetime 1500";
        }
    }
    sendRaw(go.str());
}

void UciClient::stopSearch() {
    if (!running_.load()) return;
    bool sendStop = false;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (snap_.searching) {
            snap_.searching = false;
            ++pendingStops_;
            sendStop = true;
        }
    }
    if (sendStop) {
        sendRaw("stop");
    }
}

bool UciClient::waitReady(int timeoutMs) {
    if (!running_.load()) return false;
    readyOk_.store(false);
    sendRaw("isready");
    std::unique_lock<std::mutex> lk(cvMutex_);
    return cv_.wait_for(lk, std::chrono::milliseconds(timeoutMs), [&] { return readyOk_.load() || !running_.load(); });
}

EngineSnapshot UciClient::snapshot() const {
    std::lock_guard<std::mutex> lock(stateMutex_);
    return snap_;
}

std::vector<UciOption> UciClient::options() const {
    std::lock_guard<std::mutex> lock(stateMutex_);
    return options_;
}

std::vector<std::string> UciClient::recentLogLines() const {
    std::lock_guard<std::mutex> lock(stateMutex_);
    return logLines_;
}

void UciClient::readerLoop() {
    std::string buffer;
    char chunk[4096];

    while (!stopRequested_.load()) {
        DWORD bytesRead = 0;
        BOOL ok = ReadFile(hChildStdoutRead_, chunk, sizeof(chunk), &bytesRead, nullptr);
        if (!ok || bytesRead == 0) {
            if (stopRequested_.load()) break;

            // Unexpected engine crash: attempt auto-restart
            LCA_LOG_WARN("UciClient", "Engine pipe closed unexpectedly: " + id_);
            running_.store(false);
            {
                std::lock_guard<std::mutex> lock(stateMutex_);
                snap_.running = false;
                snap_.searching = false;
            }
            if (crashRestarts_ < 5) {
                ++crashRestarts_;
                restarting_.store(true);
                std::this_thread::sleep_for(std::chrono::milliseconds(300 * crashRestarts_));
                if (!stopRequested_.load() && spawnProcess()) {
                    restarting_.store(false);
                    sendRaw("uci");
                    continue;
                }
                restarting_.store(false);
            }
            break;
        }

        buffer.append(chunk, bytesRead);
        size_t pos = 0;
        while (true) {
            size_t nl = buffer.find('\n', pos);
            if (nl == std::string::npos) {
                buffer.erase(0, pos);
                break;
            }
            std::string line = buffer.substr(pos, nl - pos);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            pos = nl + 1;
            if (!line.empty()) handleLine(line);
        }
    }
}

void UciClient::handleLine(const std::string& line) {
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (logLines_.size() > 150) logLines_.erase(logLines_.begin());
        logLines_.push_back(line);
    }

    if (line.rfind("id name ", 0) == 0) {
        std::lock_guard<std::mutex> lock(stateMutex_);
        snap_.engineName = line.substr(8);
        return;
    }
    if (line == "uciok") {
        uciOk_.store(true);
        cv_.notify_all();
        return;
    }
    if (line == "readyok") {
        readyOk_.store(true);
        cv_.notify_all();
        return;
    }
    if (line.rfind("option ", 0) == 0) {
        UciOption opt;
        if (UciOption::parseLine(line, opt)) {
            std::lock_guard<std::mutex> lock(stateMutex_);
            options_.push_back(std::move(opt));
        }
        return;
    }
    if (line.rfind("bestmove ", 0) == 0) {
        std::istringstream iss(line);
        std::string kw, bm, pkw, pm;
        iss >> kw >> bm;
        if (iss >> pkw >> pm && pkw == "ponder") {}
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (pendingStops_ > 0) {
            --pendingStops_;
            return;
        }
        snap_.bestMoveUci = (bm == "(none)") ? "" : bm;
        snap_.ponderMoveUci = pm;
        snap_.searching = false;
        return;
    }
    if (line.rfind("info ", 0) == 0) {
        std::istringstream iss(line);
        std::string tok;
        iss >> tok; // "info"
        PvLine pv;
        bool hasPv = false;
        bool hasScore = false;
        while (iss >> tok) {
            if (tok == "depth" && (iss >> tok)) {
                try { pv.depth = std::stoi(tok); } catch (...) {}
            } else if (tok == "seldepth" && (iss >> tok)) {
                try { pv.seldepth = std::stoi(tok); } catch (...) {}
            } else if (tok == "multipv" && (iss >> tok)) {
                try { pv.multipv = std::stoi(tok); } catch (...) {}
            } else if (tok == "time" && (iss >> tok)) {
                try { pv.timeMs = std::stoi(tok); } catch (...) {}
            } else if (tok == "nodes" && (iss >> tok)) {
                try { pv.nodes = std::stoull(tok); } catch (...) {}
            } else if (tok == "nps" && (iss >> tok)) {
                try { pv.nps = std::stoull(tok); } catch (...) {}
            } else if (tok == "hashfull" && (iss >> tok)) {
                try { pv.hashfull = std::stoi(tok); } catch (...) {}
            } else if (tok == "score" && (iss >> tok)) {
                hasScore = true;
                if (tok == "cp" && (iss >> tok)) {
                    pv.isMate = false;
                    try { pv.scoreCp = std::stoi(tok); } catch (...) {}
                } else if (tok == "mate" && (iss >> tok)) {
                    pv.isMate = true;
                    try { pv.mateIn = std::stoi(tok); } catch (...) {}
                    pv.scoreCp = (pv.mateIn > 0) ? 30000 - pv.mateIn : -30000 - pv.mateIn;
                }
            } else if (tok == "pv") {
                hasPv = true;
                while (iss >> tok) {
                    pv.movesUci.push_back(tok);
                }
                break;
            }
        }
        if (hasPv || hasScore) {
            std::lock_guard<std::mutex> lock(stateMutex_);
            if (pendingStops_ > 0) return;
            if (pv.depth > 0) snap_.depth = std::max(snap_.depth, pv.depth);
            if (pv.seldepth > 0) snap_.seldepth = std::max(snap_.seldepth, pv.seldepth);
            if (pv.nps > 0) snap_.nps = pv.nps;
            if (pv.timeMs > 0) snap_.timeMs = pv.timeMs;
            if (pv.hashfull > 0) snap_.hashfull = pv.hashfull;

            if (hasPv && !pv.movesUci.empty()) {
                bool replaced = false;
                for (auto& existing : snap_.lines) {
                    if (existing.multipv == pv.multipv) {
                        existing = std::move(pv);
                        replaced = true;
                        break;
                    }
                }
                if (!replaced) snap_.lines.push_back(std::move(pv));
                std::sort(snap_.lines.begin(), snap_.lines.end(), [](const PvLine& a, const PvLine& b) {
                    return a.multipv < b.multipv;
                });
                if (!snap_.lines.empty() && !snap_.lines[0].movesUci.empty()) {
                    snap_.bestMoveUci = snap_.lines[0].movesUci[0];
                    if (snap_.lines[0].movesUci.size() > 1) {
                        snap_.ponderMoveUci = snap_.lines[0].movesUci[1];
                    }
                }
            }
        }
    }
}

} // namespace lca
