#pragma once

namespace lca::defaults {

// ============================================================================
// Lunar Chess Assist (LCA) - Compile-Time Default Configuration Block
// ============================================================================
inline constexpr const char* kAppName           = "Lunar Chess Assist";
inline constexpr const char* kAppShortName      = "LCA";
inline constexpr const char* kAuthor            = "Sutanu";
inline constexpr const char* kTagline           = "See The Next Move Before Moonlight";
inline constexpr int         kConfigVersion     = 1;

// Startup & Window
inline constexpr float       kSplashDurationSec = 1.5f;
inline constexpr int         kDefaultWinX       = 100;
inline constexpr int         kDefaultWinY       = 80;
inline constexpr int         kDefaultWinW       = 1080;
inline constexpr int         kDefaultWinH       = 720;
inline constexpr float       kDefaultOpacity    = 0.96f;
inline constexpr bool        kAutoFadeOnBoard   = false;
inline constexpr float       kAutoFadeOpacity   = 0.35f;

// Design Language Colors (RGBA 0..1)
inline constexpr unsigned int kBgNearBlack      = 0xFF0B0A0A; // #0A0A0B
inline constexpr unsigned int kPanelBg          = 0xFF131111; // #111113
inline constexpr unsigned int kBorderColor      = 0xFF221E1E; // #1E1E22
inline constexpr unsigned int kTextPrimary      = 0xFFEAE8E8; // #E8E8EA
inline constexpr unsigned int kTextSecondary    = 0xFF827A7A; // #7A7A82
inline constexpr unsigned int kAccentDefault    = 0xFFFFB49D; // #9DB4FF (ABGR for ImU32)
inline constexpr float        kCornerRadius     = 6.0f;
inline constexpr float        kAnimDurationSec  = 0.15f;      // 150ms ease-out

// Capture & Recognition
inline constexpr int         kCaptureFps        = 10;         // 1-30 fps
inline constexpr int         kDebounceMs        = 120;
inline constexpr int         kDefaultBoardX     = 200;
inline constexpr int         kDefaultBoardY     = 150;
inline constexpr int         kDefaultBoardW     = 640;
inline constexpr int         kDefaultBoardH     = 640;

// Engine Defaults
inline constexpr int         kDefaultThreads    = 4;
inline constexpr int         kDefaultHashMb     = 256;
inline constexpr int         kDefaultMultiPV    = 3;
inline constexpr int         kDefaultDepth      = 18;
inline constexpr int         kDefaultMoveTimeMs = 1500;
inline constexpr int         kDefaultElo        = 2000;
inline constexpr int         kDefaultSkill      = 20;

// Visuals & Arrows
inline constexpr int         kDefaultArrowCount = 3;
inline constexpr float       kArrowThickness    = 8.0f;
inline constexpr float       kArrowHeadSize     = 18.0f;
inline constexpr float       kArrowFadeSec      = 0.15f;
inline constexpr float       kEvalBarWidth      = 22.0f;
inline constexpr int         kPvLinesShown      = 3;
inline constexpr int         kPvMaxMoves        = 8;

// Analysis
inline constexpr int         kMateSearchCap     = 10;

// Autoplay & Humanization (ALL OFF AT LAUNCH)
inline constexpr bool        kAutoplayAtLaunch  = false;
inline constexpr bool        kAnalysisAtLaunch  = false;
inline constexpr bool        kCaptureAtLaunch   = false;
inline constexpr bool        kStreamerAtLaunch  = false;
inline constexpr int         kHumanMinDelayMs   = 220;
inline constexpr int         kHumanMaxDelayMs   = 950;
inline constexpr float       kHumanMouseSpeed   = 1.0f;
inline constexpr float       kHumanCurveFactor  = 0.25f;
inline constexpr float       kHumanJitterPx     = 2.5f;

} // namespace lca::defaults
