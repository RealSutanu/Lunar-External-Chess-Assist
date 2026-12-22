#pragma once

#include "config/Config.hpp"
#include "core/Chess.hpp"
#include "core/Types.hpp"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace lca {

class AutoplayController {
public:
    AutoplayController();
    ~AutoplayController();

    void setEnabled(bool enabled);
    bool isEnabled() const { return enabled_.load(); }

    // Called immediately on ANY physical key press
    void emergencyStop();

    void triggerMoveIfReady(
        const BoardState& board,
        const std::string& fen,
        const EngineSnapshot& snap,
        const RectI& boardRegion,
        bool boardFlipped,
        Side playerSide,
        const AutoplayConfig& cfg);

    bool isExecuting() const { return executing_.load(); }
    std::string lastExecutedFen() const;

private:
    void executeMoveAsync(
        std::string fen,
        ChessMove move,
        RectI boardRegion,
        bool boardFlipped,
        AutoplayConfig cfg);

    void moveCursorHumanized(float toX, float toY, const AutoplayConfig& cfg);
    void sendMouseMoveAbs(float screenX, float screenY);
    void sendMouseButton(bool down);
    bool sleepInterruptible(int ms);

    std::atomic<bool> enabled_{false}; // Off at launch
    std::atomic<bool> abortFlag_{false};
    std::atomic<bool> executing_{false};

    mutable std::mutex fenMutex_;
    std::string lastExecutedFen_;
    std::thread worker_;
};

} // namespace lca
