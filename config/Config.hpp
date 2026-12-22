#pragma once

#include "core/Defaults.hpp"
#include "core/Types.hpp"
#include "core/Hotkeys.hpp"

#include <string>
#include <vector>
#include <map>
#include <array>

namespace lca {

struct ArrowSlotStyle {
    Color4 color = Color4::fromHex(0x9DB4FF, 0.88f);
    float opacity = 0.88f;
    float thickness = defaults::kArrowThickness;
    float headSize = defaults::kArrowHeadSize;
    int headStyle = 0; // 0=Triangle, 1=Chevron, 2=Open
    int lineStyle = 0; // 0=Solid, 1=Dashed, 2=Tapered
    bool curveKnight = true;
};

struct BoardProfile {
    std::string name = "Default";
    RectI region{defaults::kDefaultBoardX, defaults::kDefaultBoardY, defaults::kDefaultBoardW, defaults::kDefaultBoardH};
    int sizePreset = 1; // 0=Small(480), 1=Medium(640), 2=Large(800), 3=Custom
    std::string pieceSetName = "Default";
    bool autoDetectOrientation = true;
    bool manualFlipped = false;
    bool autoInferSideToMove = true;
    int manualSideToMove = 0; // 0=White, 1=Black
};

struct EngineProfileConfig {
    std::string engineId;
    bool limitStrength = false;
    int uciElo = defaults::kDefaultElo;
    int skillLevel = defaults::kDefaultSkill;
    std::string maiaWeight = "maia-1500";
    bool maiaNodes1Mode = true; // Use "go nodes 1" for authentic Maia human move prediction

    int depthCap = defaults::kDefaultDepth;
    int moveTimeMs = defaults::kDefaultMoveTimeMs;
    uint64_t nodeCap = 0; // 0 = unlimited
    bool infiniteMode = false;

    int threads = defaults::kDefaultThreads;
    int hashMb = defaults::kDefaultHashMb;
    int multiPv = defaults::kDefaultMultiPV;
    std::string syzygyPath;

    // Playing style (-50..50 or 0..100)
    int styleMode = 1; // 0=Solid, 1=Balanced, 2=Aggressive
    int aggression = 0;       // -100..100
    int drawAvoidance = 0;    // -100..100
    int riskLevel = 0;        // -100..100
    int materialVsActivity = 0; // -100..100

    // Openings
    bool bookEnabled = false;
    std::string bookPath;
    int bookMaxDepth = 12;
    int bookVariety = 1; // 0=Best, 1=WeightedRandom
    std::string bookLinePreference;

    std::map<std::string, std::string> rawUciOverrides;
};

struct VisualConfig {
    int arrowCount = defaults::kDefaultArrowCount;
    std::array<ArrowSlotStyle, 8> arrows;
    int colorMode = 0; // 0=Rank, 1=Eval, 2=Engine, 3=Custom
    bool showArrowNumbers = true;
    bool showEvalAtTip = true;
    int evalTipStyle = 1; // 0=Dark Box, 1=White Pill Badge (Classic)
    bool arrowOutline = true;
    bool arrowGlow = true;
    float arrowFadeSec = defaults::kArrowFadeSec;

    bool showPremoveArrow = false;
    ArrowSlotStyle premoveStyle;

    bool showThreatArrow = false;
    Color4 threatColor = Color4::fromHex(0xFF6B6B, 0.72f);

    bool highlightFromTo = false;
    bool highlightFill = false;
    Color4 highlightColor = Color4::fromHex(0xF2F2F5, 0.22f);
    float highlightOpacity = 0.22f;
    bool highlightHanging = false;
    bool highlightAttacked = false;
    bool showCoordinates = false;
    bool showBoardBorder = false; // OFF by default (removes blue board outline)
    bool arrowsOnlyMode = false;

    // Eval Bar
    bool evalBarEnabled = true;
    int evalBarPosition = 0; // 0=Left, 1=Right, 2=Top, 3=Bottom
    float evalBarWidth = 24.0f;
    int evalBarStyle = 1; // 0=Minimal, 1=Pro Glass (Segmented + Glow)
    bool evalBarFlipWithBoard = true;
    Vec2f evalBarOffset{0.0f, 0.0f};

    // PV HUD
    bool pvHudEnabled = true;
    int pvLinesShown = defaults::kPvLinesShown;
    float pvFontSize = 13.5f;
    bool pvUseSan = true;
    int pvMaxMoves = defaults::kPvMaxMoves;
    Vec2f pvHudOffset{0.0f, 0.0f};

    // Theme, Font, Glow & Snow
    ThemeVariant theme = ThemeVariant::Dark;
    FontStyle fontStyle = FontStyle::Bahnschrift;
    Color4 accentColor = Color4::fromHex(0xF4F4F6, 1.0f);
    bool whiteGlowEnabled = true;
    float glowIntensity = 0.90f;
    bool snowflakeEffect = false;
    bool snowOnOverlay = false;
    float snowIntensity = 1.0f;
    float uiFontScale = 1.0f;
    float overlayOpacity = defaults::kDefaultOpacity;
    bool autoFadeOnBoard = defaults::kAutoFadeOnBoard;
    float autoFadeOpacity = defaults::kAutoFadeOpacity;
};

struct AnalysisConfig {
    bool tacticsHanging = true;
    bool tacticsForks = true;
    bool tacticsPins = true;
    bool tacticsSkewers = false;
    bool tacticsDiscovered = false;

    bool mateBannerEnabled = true;
    int mateSearchCap = defaults::kMateSearchCap;

    bool pawnStructureEnabled = true;
    bool pawnHighlightSquares = false;

    bool kingSafetyEnabled = true;
    bool materialBalanceEnabled = true;
    bool phaseIndicatorEnabled = true;
    bool evalGraphEnabled = true;

    bool puzzleMode = false;
};

struct AutoplayConfig {
    // Always false on launch; runtime flag lives in AppRuntimeState
    int preset = 2; // 0=Custom, 1=Bullet, 2=Blitz, 3=Rapid, 4=HumanCasual
    int minDelayMs = defaults::kHumanMinDelayMs;
    int maxDelayMs = defaults::kHumanMaxDelayMs;
    bool complexityScaling = true;     // Think longer on sharp/tactical positions
    float thinkPauseChance = 0.14f;    // Occasional extra pause ("double check")
    int thinkPauseExtraMs = 1200;
    int openingFastMoves = 6;          // Move slightly faster in first N moves
    float openingSpeedMult = 0.65f;
    float hoverSettleMs = 45.0f;       // Brief natural hover settle before clicking

    float mouseSpeed = defaults::kHumanMouseSpeed;
    float curveFactor = defaults::kHumanCurveFactor;
    float jitterPx = defaults::kHumanJitterPx;
    float overshootChance = 0.14f;
    int clickHoldMinMs = 48;
    int clickHoldMaxMs = 115;

    int randomizeTopN = 1;             // 1 = always top move; >1 = weighted among top N within maxCpLoss
    int maxCpLoss = 35;
    bool softmaxSelection = true;      // Eval-weighted softmax instead of flat uniform random
    float casualInaccuracyChance = 0.0f; // Optional occasional 2nd/3rd move for casual bot games

    bool dragPieces = false;           // false = click-click, true = drag-and-drop
    bool mixedDragMode = true;         // Mix drag and click-click naturally
    float dragChance = 0.35f;          // Probability of dragging when mixedDragMode is on
};

struct ProfileConfig {
    std::string name = "Default";
    int winX = defaults::kDefaultWinX;
    int winY = defaults::kDefaultWinY;
    int winW = defaults::kDefaultWinW;
    int winH = defaults::kDefaultWinH;

    CaptureBackendType captureBackend = CaptureBackendType::WGC;
    int inputMode = 1; // 0=ScreenScan, 1=BridgeExtension, 2=ClipboardLive, 3=Manual
    int captureFps = defaults::kCaptureFps;
    int debounceMs = defaults::kDebounceMs;

    int activeBoardProfileIdx = 0;
    std::vector<BoardProfile> boardProfiles;

    std::string primaryEngineId;
    std::string secondaryEngineId;
    bool comparisonMode = false;
    std::map<std::string, EngineProfileConfig> engineConfigs;

    VisualConfig visual;
    AnalysisConfig analysis;
    AutoplayConfig autoplay;
    std::array<KeyBinding, static_cast<size_t>(HotkeyAction::Count)> hotkeys;

    static ProfileConfig makeDefault(const std::string& profileName = "Default");
};

struct AppConfig {
    int version = defaults::kConfigVersion;
    bool dontShowGreetingAgain = false;
    std::string language = "English";
    bool debugLogging = false;
    int activeProfileIdx = 0;
    std::vector<ProfileConfig> profiles;

    ProfileConfig& activeProfile();
    const ProfileConfig& activeProfile() const;

    static AppConfig makeDefault();
};

class ConfigManager {
public:
    static ConfigManager& instance();

    bool load(const std::string& path);
    bool save(const std::string& path) const;
    bool exportProfileJson(int idx, const std::string& path) const;
    bool importProfileJson(const std::string& path);

    void resetAll();
    void resetTabDefaults(AppTab tab);

    AppConfig& config() { return config_; }
    const AppConfig& config() const { return config_; }
    const std::string& configPath() const { return configPath_; }

private:
    ConfigManager();
    AppConfig config_;
    std::string configPath_ = "lca_config.json";
};

} // namespace lca
