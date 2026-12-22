#pragma once

#include "config/Config.hpp"
#include "core/Chess.hpp"
#include "core/Hotkeys.hpp"
#include "capture/ScreenCapture.hpp"
#include "recognition/BoardRecognizer.hpp"
#include "engine/EngineManager.hpp"
#include "analysis/Analyzer.hpp"
#include "autoplay/Autoplay.hpp"
#include "bridge/FenBridge.hpp"
#include "ui/Theme.hpp"

#include <imgui.h>
#include <string>
#include <vector>
#include <functional>

namespace lca::ui {

struct AppRuntimeState {
    // Everything OFF at launch until toggled on
    bool overlayVisible = true;
    bool locked = false;
    bool analysisActive = false;
    bool captureActive = false;
    bool streamerMode = false;
    bool puzzleRevealed = false;
    bool selectingRegion = false;
    bool wantsExit = false;

    BoardState currentBoard = BoardState::startingPosition();
    RecognitionResult lastRecognition;
    PositionalReport lastPosReport;
    std::vector<EvalGraphPoint> evalHistory;

    PgnGame pgnGame;
    int pgnCursor = -1;
    std::string pgnInputBuf;
    std::string fenInputBuf;
};

class MainWindow {
public:
    void setFonts(ImFont* bahnFont, ImFont* segoeFont, ImFont* monoFont, ImFont* italicFont, ImFont* titleFont);
    void setBoardPreviewSrv(void* srv) { boardPreviewSrv_ = srv; }
    void setCallbacks(
        std::function<void()> onLockChanged,
        std::function<void()> onStreamerChanged,
        std::function<void()> onVisualChanged,
        std::function<void()> onStartRegionSelect,
        std::function<void(const CapturedFrame&)> onPreviewUpdated,
        std::function<void()> onMinimize,
        std::function<void()> onClose);

    void showToast(const std::string& msg, bool isError = false);

    void render(
        AppConfig& cfg,
        AppRuntimeState& state,
        ScreenCapture& capture,
        BoardRecognizer& recognizer,
        EngineManager& engines,
        AutoplayController& autoplay,
        FenBridgeServer& bridge,
        const ThemePalette& pal);

    AppTab activeTab() const { return activeTab_; }

private:
    void renderTitleBar(AppConfig& cfg, AppRuntimeState& state, AutoplayController& autoplay, const ThemePalette& pal);
    void renderNavRail(const ThemePalette& pal);
    void renderToast(const ImVec2& winSize, const ThemePalette& pal, float dt);

    void renderBoardTab(AppConfig& cfg, AppRuntimeState& state, ScreenCapture& capture, BoardRecognizer& recognizer, EngineManager& engines, FenBridgeServer& bridge, const ThemePalette& pal);
    void renderEngineTab(AppConfig& cfg, AppRuntimeState& state, EngineManager& engines, AutoplayController& autoplay, const ThemePalette& pal);
    void renderVisualTab(AppConfig& cfg, AppRuntimeState& state, const ThemePalette& pal);
    void renderAnalysisTab(AppConfig& cfg, AppRuntimeState& state, EngineManager& engines, const ThemePalette& pal);
    void renderConfigTab(AppConfig& cfg, AppRuntimeState& state, const ThemePalette& pal);
    void renderAboutTab(EngineManager& engines, const ThemePalette& pal);

    void exportBridgeZip();
    void openBridgeFolder();

    AppTab activeTab_ = AppTab::Board;
    AppTab prevTab_ = AppTab::Board;
    float tabAnim_ = 1.0f;

    ImFont* bahnFont_ = nullptr;
    ImFont* segoeFont_ = nullptr;
    ImFont* monoFont_ = nullptr;
    ImFont* italicFont_ = nullptr;
    ImFont* titleFont_ = nullptr;
    void* boardPreviewSrv_ = nullptr;

    int selectedArrowSlot_ = 0;
    char newProfileName_[64] = "New Profile";
    char newBoardProfileBuf_[64] = "Board 2";
    char newPieceSetBuf_[64] = "CustomSet";
    bool calibBlackBottom_ = false;
    std::string statusBanner_;

    std::string toastText_;
    float toastTimer_ = 0.0f;
    bool toastIsError_ = false;

    std::function<void()> onLockChanged_;
    std::function<void()> onStreamerChanged_;
    std::function<void()> onVisualChanged_;
    std::function<void()> onStartRegionSelect_;
    std::function<void(const CapturedFrame&)> onPreviewUpdated_;
    std::function<void()> onMinimize_;
    std::function<void()> onClose_;
};

} // namespace lca::ui
