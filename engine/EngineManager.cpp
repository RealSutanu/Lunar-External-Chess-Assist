#include "engine/EngineManager.hpp"
#include "core/Logger.hpp"

#include <filesystem>
#include <algorithm>
#include <cctype>

namespace fs = std::filesystem;

namespace lca {

EngineManager::~EngineManager() {
    stopAll();
}

std::string EngineManager::detectKind(const std::string& filename) {
    std::string low = filename;
    std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (low.find("stockfish") != std::string::npos) return "Stockfish";
    if (low.find("patricia") != std::string::npos)  return "Patricia";
    if (low.find("maia3") != std::string::npos || low.find("maia-3") != std::string::npos) return "Maia 3";
    if (low.find("lc0") != std::string::npos || low.find("maia") != std::string::npos) return "Lc0/Maia";
    if (low.find("komodo") != std::string::npos || low.find("dragon") != std::string::npos) return "Komodo";
    return "UCI";
}

std::string EngineManager::makeDisplayName(const std::string& id, const std::string& kind) {
    if (kind == "Stockfish") return "Stockfish 19";
    if (kind == "Patricia")  return "Patricia 5.1";
    if (kind == "Lc0/Maia")  return "Maia (Lc0 v0.32.1)";
    if (kind == "Maia 3")    return "Maia 3 (Transformer)";
    if (kind == "Komodo")    return "Komodo / Dragon";
    return id;
}

void EngineManager::scanEnginesFolder(const std::string& enginesDir) {
    enginesDir_ = enginesDir;
    discovered_.clear();
    maiaWeights_.clear();

    std::error_code ec;
    fs::create_directories(enginesDir_, ec);

    for (const auto& entry : fs::recursive_directory_iterator(enginesDir_, ec)) {
        if (!entry.is_regular_file()) continue;
        std::string stem = entry.path().stem().string();
        std::string lowStem = stem;
        std::transform(lowStem.begin(), lowStem.end(), lowStem.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        // Skip helper/install scripts
        if (lowStem.find("install_") == 0 || lowStem.find("setup_") == 0) continue;

        if (ext == ".exe" || (lowStem.find("maia3") != std::string::npos && (ext == ".bat" || ext == ".cmd"))) {
            DiscoveredEngine de;
            de.id = stem;
            de.exePath = entry.path().string();
            de.kind = detectKind(de.id);
            de.displayName = makeDisplayName(de.id, de.kind);
            discovered_.push_back(std::move(de));
        } else if (ext == ".gz" || ext == ".pb" || ext == ".onnx") {
            std::string name = entry.path().filename().string();
            std::string low = name;
            std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (low.find("maia") != std::string::npos || ext == ".gz" || ext == ".pb") {
                maiaWeights_.push_back(entry.path().string());
            }
        }
    }

    // Sort cleanly: Stockfish -> Patricia -> Lc0/Maia -> Maia 3 -> Komodo -> others
    auto rankOf = [](const std::string& k) {
        if (k == "Stockfish") return 0;
        if (k == "Patricia")  return 1;
        if (k == "Lc0/Maia")  return 2;
        if (k == "Maia 3")    return 3;
        if (k == "Komodo")    return 4;
        return 5;
    };
    std::sort(discovered_.begin(), discovered_.end(), [&](const DiscoveredEngine& a, const DiscoveredEngine& b) {
        int ra = rankOf(a.kind), rb = rankOf(b.kind);
        return (ra != rb) ? (ra < rb) : (a.id < b.id);
    });
    std::sort(maiaWeights_.begin(), maiaWeights_.end());

    LCA_LOG_INFO("EngineManager", "Found " + std::to_string(discovered_.size()) + " engine(s) and " +
                 std::to_string(maiaWeights_.size()) + " weight file(s) in " + enginesDir_);
}

std::string EngineManager::displayNameFor(const std::string& engineId) const {
    for (const auto& de : discovered_) {
        if (de.id == engineId) return de.displayName;
    }
    return engineId.empty() ? "<None>" : engineId;
}

std::string EngineManager::kindFor(const std::string& engineId) const {
    for (const auto& de : discovered_) {
        if (de.id == engineId) return de.kind;
    }
    return "";
}

bool EngineManager::hasStockfish() const {
    for (const auto& d : discovered_) if (d.kind == "Stockfish") return true;
    return false;
}
bool EngineManager::hasPatricia() const {
    for (const auto& d : discovered_) if (d.kind == "Patricia") return true;
    return false;
}
bool EngineManager::hasMaiaLc0() const {
    for (const auto& d : discovered_) if (d.kind == "Lc0/Maia") return true;
    return false;
}
bool EngineManager::hasMaia3() const {
    for (const auto& d : discovered_) if (d.kind == "Maia 3") return true;
    return false;
}

std::string EngineManager::resolveLaunchArgs(const DiscoveredEngine& de, const EngineProfileConfig& cfg) const {
    if (de.kind == "Lc0/Maia") {
        std::string match;
        for (const auto& wPath : maiaWeights_) {
            if (!cfg.maiaWeight.empty() && wPath.find(cfg.maiaWeight) != std::string::npos) {
                match = wPath;
                break;
            }
        }
        if (match.empty() && !maiaWeights_.empty()) {
            // Prefer maia-1500 if present
            for (const auto& wPath : maiaWeights_) {
                if (wPath.find("maia-1500") != std::string::npos) { match = wPath; break; }
            }
            if (match.empty()) match = maiaWeights_.front();
        }
        if (!match.empty()) {
            std::error_code ec;
            std::string absPath = fs::absolute(match, ec).string();
            return "\"--weights=" + (ec ? match : absPath) + "\"";
        }
    }
    return "";
}

bool EngineManager::startPrimary(const std::string& engineId, const EngineProfileConfig& cfg) {
    if (engineId.empty()) return false;
    for (const auto& de : discovered_) {
        if (de.id == engineId) {
            std::string args = resolveLaunchArgs(de, cfg);
            if (primary_.start(de.exePath, de.id, args)) {
                lastMaiaWeightApplied_ = cfg.maiaWeight;
                applyConfig(primary_, de.id, cfg);
                return true;
            }
            return false;
        }
    }
    return false;
}

bool EngineManager::startSecondary(const std::string& engineId, const EngineProfileConfig& cfg) {
    if (engineId.empty()) return false;
    for (const auto& de : discovered_) {
        if (de.id == engineId) {
            std::string args = resolveLaunchArgs(de, cfg);
            if (secondary_.start(de.exePath, de.id, args)) {
                applyConfig(secondary_, de.id, cfg);
                return true;
            }
            return false;
        }
    }
    return false;
}

void EngineManager::startPrimaryAsync(const std::string& engineId, const EngineProfileConfig& cfg) {
    if (engineId.empty()) return;
    std::lock_guard<std::mutex> lock(startMutex_);
    if (primaryStarting_.load()) return;
    if (primaryStartThread_.joinable()) primaryStartThread_.join();
    primaryStarting_.store(true);
    EngineProfileConfig copyCfg = cfg;
    primaryStartThread_ = std::thread([this, engineId, copyCfg]() {
        startPrimary(engineId, copyCfg);
        primaryStarting_.store(false);
    });
}

void EngineManager::startSecondaryAsync(const std::string& engineId, const EngineProfileConfig& cfg) {
    if (engineId.empty()) return;
    std::lock_guard<std::mutex> lock(startMutex_);
    if (secondaryStarting_.load()) return;
    if (secondaryStartThread_.joinable()) secondaryStartThread_.join();
    secondaryStarting_.store(true);
    EngineProfileConfig copyCfg = cfg;
    secondaryStartThread_ = std::thread([this, engineId, copyCfg]() {
        startSecondary(engineId, copyCfg);
        secondaryStarting_.store(false);
    });
}

void EngineManager::stopPrimary() { primary_.stop(); }
void EngineManager::stopSecondary() { secondary_.stop(); }
void EngineManager::stopAll() {
    primary_.stop();
    secondary_.stop();
    std::lock_guard<std::mutex> lock(startMutex_);
    if (primaryStartThread_.joinable()) primaryStartThread_.join();
    if (secondaryStartThread_.joinable()) secondaryStartThread_.join();
}

void EngineManager::applyPrimaryConfig(const std::string& engineId, const EngineProfileConfig& cfg) {
    // If Lc0 weight bracket changed, restart Lc0 cleanly with new --weights=
    if (kindFor(engineId) == "Lc0/Maia" && !cfg.maiaWeight.empty() && cfg.maiaWeight != lastMaiaWeightApplied_ && primary_.isRunning()) {
        startPrimaryAsync(engineId, cfg);
        return;
    }
    applyConfig(primary_, engineId, cfg);
}

void EngineManager::applySecondaryConfig(const std::string& engineId, const EngineProfileConfig& cfg) {
    applyConfig(secondary_, engineId, cfg);
}

void EngineManager::applyConfig(UciClient& client, const std::string& engineId, const EngineProfileConfig& cfg) {
    if (!client.isRunning()) return;
    auto opts = client.options();

    auto hasOpt = [&](const std::string& name) -> const UciOption* {
        for (const auto& o : opts) {
            if (o.name == name) return &o;
        }
        return nullptr;
    };

    std::string kind = kindFor(engineId);

    if (hasOpt("Threads")) client.setOption("Threads", std::to_string(std::max(1, cfg.threads)));
    if (hasOpt("Hash"))    client.setOption("Hash", std::to_string(std::max(16, cfg.hashMb)));
    if (hasOpt("MultiPV")) client.setOption("MultiPV", std::to_string(std::clamp(cfg.multiPv, 1, 8)));

    if (hasOpt("UCI_LimitStrength")) {
        client.setOption("UCI_LimitStrength", cfg.limitStrength ? "true" : "false");
    }
    if (const auto* eloOpt = hasOpt("UCI_Elo")) {
        int minE = (eloOpt->minVal > 0) ? eloOpt->minVal : 800;
        int maxE = (eloOpt->maxVal > 0) ? eloOpt->maxVal : 3500;
        client.setOption("UCI_Elo", std::to_string(std::clamp(cfg.uciElo, minE, maxE)));
    }
    if (const auto* skillOpt = hasOpt("Skill Level")) {
        int maxS = (skillOpt->maxVal > 0) ? skillOpt->maxVal : 20;
        client.setOption("Skill Level", std::to_string(std::clamp(cfg.skillLevel, skillOpt->minVal, maxS)));
    }
    // Maia 3 UCI Elo options
    if (kind == "Maia 3") {
        if (hasOpt("Elo"))     client.setOption("Elo", std::to_string(std::clamp(cfg.uciElo, 600, 2600)));
        if (hasOpt("SelfElo")) client.setOption("SelfElo", std::to_string(std::clamp(cfg.uciElo, 600, 2600)));
        if (hasOpt("OppoElo")) client.setOption("OppoElo", std::to_string(std::clamp(cfg.uciElo, 600, 2600)));
    }
    if (!cfg.syzygyPath.empty() && hasOpt("SyzygyPath")) {
        client.setOption("SyzygyPath", cfg.syzygyPath);
    }

    // Dynamic playing style mapping to whatever options the engine exposes
    int styleOffset = (cfg.styleMode == 2) ? 25 : (cfg.styleMode == 0 ? -25 : 0);
    int effAgg = std::clamp(cfg.aggression + styleOffset, -100, 100);

    for (const auto& o : opts) {
        if (o.type != UciOptionType::Spin) continue;
        std::string low = o.name;
        std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (low == "contempt" || low == "uci_contempt" || low == "drawcontempt") {
            int val = std::clamp((effAgg + cfg.drawAvoidance) / 2, o.minVal, o.maxVal);
            client.setOption(o.name, std::to_string(val));
        } else if (low == "aggressiveness" || low == "dynamism" || low == "attack") {
            int mid = (o.minVal + o.maxVal) / 2;
            int span = std::max(1, (o.maxVal - o.minVal) / 2);
            int val = std::clamp(mid + (effAgg * span) / 100, o.minVal, o.maxVal);
            client.setOption(o.name, std::to_string(val));
        } else if (low == "risk" || low == "king safety" || low == "selectivity") {
            int mid = (o.minVal + o.maxVal) / 2;
            int span = std::max(1, (o.maxVal - o.minVal) / 2);
            int val = std::clamp(mid + (cfg.riskLevel * span) / 100, o.minVal, o.maxVal);
            client.setOption(o.name, std::to_string(val));
        }
    }

    // Raw UCI overrides always win
    for (const auto& [k, v] : cfg.rawUciOverrides) {
        if (hasOpt(k)) client.setOption(k, v);
    }

    // Polyglot book
    if (cfg.bookEnabled && !cfg.bookPath.empty() && cfg.bookPath != loadedBookPath_) {
        if (book_.load(cfg.bookPath)) {
            loadedBookPath_ = cfg.bookPath;
        }
    }
}

void EngineManager::analyzePosition(const std::string& fen, const std::string& primaryId, const EngineProfileConfig& primaryCfg,
                                    bool comparisonMode, const std::string& secondaryId, const EngineProfileConfig* secondaryCfg) {
    BoardState b;
    b.setFromFen(fen);

    if (primaryCfg.bookEnabled && book_.isLoaded() && b.fullmoveNumber <= primaryCfg.bookMaxDepth) {
        ChessMove bookMove = book_.pickMove(b, primaryCfg.bookVariety, primaryCfg.bookLinePreference);
        if (bookMove.valid()) {
            LCA_LOG_DEBUG("EngineManager", "Polyglot book hit: " + bookMove.toUci());
        }
    }

    SearchLimits lim;
    std::string pKind = kindFor(primaryId);
    if ((pKind == "Lc0/Maia" || pKind == "Maia 3") && primaryCfg.maiaNodes1Mode) {
        // Authentic human move prediction uses 1 node in Maia
        lim.nodes = 1;
        lim.depth = 0;
        lim.moveTimeMs = 0;
        lim.infinite = false;
    } else {
        lim.depth = primaryCfg.depthCap;
        lim.moveTimeMs = primaryCfg.moveTimeMs;
        lim.nodes = primaryCfg.nodeCap;
        lim.infinite = primaryCfg.infiniteMode;
    }

    if (primary_.isRunning()) {
        primary_.startSearch(fen, lim);
    }
    if (comparisonMode && secondary_.isRunning()) {
        SearchLimits secLim = lim;
        std::string sKind = kindFor(secondaryId);
        if (secondaryCfg) {
            if ((sKind == "Lc0/Maia" || sKind == "Maia 3") && secondaryCfg->maiaNodes1Mode) {
                secLim.nodes = 1; secLim.depth = 0; secLim.moveTimeMs = 0; secLim.infinite = false;
            } else {
                secLim.depth = secondaryCfg->depthCap;
                secLim.moveTimeMs = secondaryCfg->moveTimeMs;
                secLim.nodes = secondaryCfg->nodeCap;
                secLim.infinite = secondaryCfg->infiniteMode;
            }
        }
        secondary_.startSearch(fen, secLim);
    }
}

void EngineManager::stopSearch() {
    primary_.stopSearch();
    secondary_.stopSearch();
}

EngineSnapshot EngineManager::primarySnapshot() const {
    return primary_.snapshot();
}

EngineSnapshot EngineManager::secondarySnapshot() const {
    return secondary_.snapshot();
}

void EngineManager::populateSan(EngineSnapshot& snap, const BoardState& board) {
    for (auto& line : snap.lines) {
        line.movesSan.clear();
        BoardState cur = board;
        for (const auto& uci : line.movesUci) {
            ChessMove m = ChessMove::fromUci(uci);
            if (!m.valid()) break;
            line.movesSan.push_back(cur.moveToSan(m));
            cur.makeMove(m);
        }
    }
}

} // namespace lca
