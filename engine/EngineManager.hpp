#pragma once

#include "config/Config.hpp"
#include "engine/UciClient.hpp"
#include "engine/PolyglotBook.hpp"
#include "core/Chess.hpp"

#include <atomic>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace lca {

struct DiscoveredEngine {
    std::string id;          // filename stem
    std::string displayName; // clean human-readable name
    std::string exePath;
    std::string kind;        // "Stockfish", "Patricia", "Lc0/Maia", "Maia 3", "Komodo", "UCI"
};

class EngineManager {
public:
    EngineManager() = default;
    ~EngineManager();

    void scanEnginesFolder(const std::string& enginesDir);
    const std::vector<DiscoveredEngine>& discoveredEngines() const { return discovered_; }
    const std::vector<std::string>& discoveredMaiaWeights() const { return maiaWeights_; }
    std::string displayNameFor(const std::string& engineId) const;
    std::string kindFor(const std::string& engineId) const;

    bool startPrimary(const std::string& engineId, const EngineProfileConfig& cfg);
    bool startSecondary(const std::string& engineId, const EngineProfileConfig& cfg);
    void startPrimaryAsync(const std::string& engineId, const EngineProfileConfig& cfg);
    void startSecondaryAsync(const std::string& engineId, const EngineProfileConfig& cfg);
    bool isPrimaryStarting() const { return primaryStarting_.load(); }
    bool isSecondaryStarting() const { return secondaryStarting_.load(); }

    void stopPrimary();
    void stopSecondary();
    void stopAll();

    void applyConfig(UciClient& client, const std::string& engineId, const EngineProfileConfig& cfg);
    void applyPrimaryConfig(const std::string& engineId, const EngineProfileConfig& cfg);
    void applySecondaryConfig(const std::string& engineId, const EngineProfileConfig& cfg);

    void analyzePosition(const std::string& fen, const std::string& primaryId, const EngineProfileConfig& primaryCfg,
                         bool comparisonMode, const std::string& secondaryId, const EngineProfileConfig* secondaryCfg);
    void stopSearch();

    EngineSnapshot primarySnapshot() const;
    EngineSnapshot secondarySnapshot() const;

    UciClient& primaryClient() { return primary_; }
    UciClient& secondaryClient() { return secondary_; }

    void setEnginesDir(const std::string& dir) { enginesDir_ = dir; }
    const std::string& enginesDir() const { return enginesDir_; }

    bool hasStockfish() const;
    bool hasPatricia() const;
    bool hasMaiaLc0() const;
    bool hasMaia3() const;

    // Populate SAN moves on a snapshot
    static void populateSan(EngineSnapshot& snap, const BoardState& board);

private:
    static std::string detectKind(const std::string& filename);
    static std::string makeDisplayName(const std::string& id, const std::string& kind);
    std::string resolveLaunchArgs(const DiscoveredEngine& de, const EngineProfileConfig& cfg) const;

    std::string enginesDir_ = "engines";
    std::vector<DiscoveredEngine> discovered_;
    std::vector<std::string> maiaWeights_;

    mutable std::mutex startMutex_;
    std::atomic<bool> primaryStarting_{false};
    std::atomic<bool> secondaryStarting_{false};
    std::thread primaryStartThread_;
    std::thread secondaryStartThread_;

    UciClient primary_;
    UciClient secondary_;
    PolyglotBook book_;
    std::string loadedBookPath_;
    std::string lastMaiaWeightApplied_;
};

} // namespace lca
