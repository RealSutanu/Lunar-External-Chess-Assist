#include "config/Config.hpp"
#include "core/Logger.hpp"

#include <windows.h>
#include <nlohmann/json.hpp>
#include <fstream>

using json = nlohmann::json;

namespace lca {

static void to_json(json& j, const Color4& c) {
    j = json{{"r", c.r}, {"g", c.g}, {"b", c.b}, {"a", c.a}};
}
static void from_json(const json& j, Color4& c) {
    c.r = j.value("r", 1.0f);
    c.g = j.value("g", 1.0f);
    c.b = j.value("b", 1.0f);
    c.a = j.value("a", 1.0f);
}

static void to_json(json& j, const Vec2f& v) {
    j = json{{"x", v.x}, {"y", v.y}};
}
static void from_json(const json& j, Vec2f& v) {
    v.x = j.value("x", 0.0f);
    v.y = j.value("y", 0.0f);
}

static void to_json(json& j, const RectI& r) {
    j = json{{"x", r.x}, {"y", r.y}, {"w", r.w}, {"h", r.h}};
}
static void from_json(const json& j, RectI& r) {
    r.x = j.value("x", 200);
    r.y = j.value("y", 150);
    r.w = j.value("w", 640);
    r.h = j.value("h", 640);
}

static void to_json(json& j, const KeyBinding& k) {
    j = json{{"vk", k.vk}, {"ctrl", k.ctrl}, {"alt", k.alt}, {"shift", k.shift}};
}
static void from_json(const json& j, KeyBinding& k) {
    k.vk = j.value("vk", 0u);
    k.ctrl = j.value("ctrl", false);
    k.alt = j.value("alt", false);
    k.shift = j.value("shift", false);
}

static void to_json(json& j, const ArrowSlotStyle& a) {
    j = json{
        {"color", a.color}, {"opacity", a.opacity}, {"thickness", a.thickness},
        {"headSize", a.headSize}, {"headStyle", a.headStyle},
        {"lineStyle", a.lineStyle}, {"curveKnight", a.curveKnight}
    };
}
static void from_json(const json& j, ArrowSlotStyle& a) {
    if (j.contains("color")) a.color = j["color"].get<Color4>();
    a.opacity = j.value("opacity", 0.88f);
    a.thickness = j.value("thickness", defaults::kArrowThickness);
    a.headSize = j.value("headSize", defaults::kArrowHeadSize);
    a.headStyle = j.value("headStyle", 0);
    a.lineStyle = j.value("lineStyle", 0);
    a.curveKnight = j.value("curveKnight", true);
}

static void to_json(json& j, const BoardProfile& b) {
    j = json{
        {"name", b.name}, {"region", b.region}, {"sizePreset", b.sizePreset},
        {"pieceSetName", b.pieceSetName},
        {"autoDetectOrientation", b.autoDetectOrientation},
        {"manualFlipped", b.manualFlipped},
        {"autoInferSideToMove", b.autoInferSideToMove},
        {"manualSideToMove", b.manualSideToMove}
    };
}
static void from_json(const json& j, BoardProfile& b) {
    b.name = j.value("name", "Default");
    if (j.contains("region")) b.region = j["region"].get<RectI>();
    b.sizePreset = j.value("sizePreset", 1);
    b.pieceSetName = j.value("pieceSetName", "Default");
    b.autoDetectOrientation = j.value("autoDetectOrientation", true);
    b.manualFlipped = j.value("manualFlipped", false);
    b.autoInferSideToMove = j.value("autoInferSideToMove", true);
    b.manualSideToMove = j.value("manualSideToMove", 0);
}

static void to_json(json& j, const EngineProfileConfig& e) {
    j = json{
        {"engineId", e.engineId},
        {"limitStrength", e.limitStrength}, {"uciElo", e.uciElo},
        {"skillLevel", e.skillLevel}, {"maiaWeight", e.maiaWeight},
        {"maiaNodes1Mode", e.maiaNodes1Mode},
        {"depthCap", e.depthCap}, {"moveTimeMs", e.moveTimeMs},
        {"nodeCap", e.nodeCap}, {"infiniteMode", e.infiniteMode},
        {"threads", e.threads}, {"hashMb", e.hashMb},
        {"multiPv", e.multiPv}, {"syzygyPath", e.syzygyPath},
        {"styleMode", e.styleMode}, {"aggression", e.aggression},
        {"drawAvoidance", e.drawAvoidance}, {"riskLevel", e.riskLevel},
        {"materialVsActivity", e.materialVsActivity},
        {"bookEnabled", e.bookEnabled}, {"bookPath", e.bookPath},
        {"bookMaxDepth", e.bookMaxDepth}, {"bookVariety", e.bookVariety},
        {"bookLinePreference", e.bookLinePreference},
        {"rawUciOverrides", e.rawUciOverrides}
    };
}
static void from_json(const json& j, EngineProfileConfig& e) {
    e.engineId = j.value("engineId", "");
    e.limitStrength = j.value("limitStrength", false);
    e.uciElo = j.value("uciElo", defaults::kDefaultElo);
    e.skillLevel = j.value("skillLevel", defaults::kDefaultSkill);
    e.maiaWeight = j.value("maiaWeight", "maia-1500");
    e.maiaNodes1Mode = j.value("maiaNodes1Mode", true);
    e.depthCap = j.value("depthCap", defaults::kDefaultDepth);
    e.moveTimeMs = j.value("moveTimeMs", defaults::kDefaultMoveTimeMs);
    e.nodeCap = j.value("nodeCap", 0ULL);
    e.infiniteMode = j.value("infiniteMode", false);
    e.threads = j.value("threads", defaults::kDefaultThreads);
    e.hashMb = j.value("hashMb", defaults::kDefaultHashMb);
    e.multiPv = j.value("multiPv", defaults::kDefaultMultiPV);
    e.syzygyPath = j.value("syzygyPath", "");
    e.styleMode = j.value("styleMode", 1);
    e.aggression = j.value("aggression", 0);
    e.drawAvoidance = j.value("drawAvoidance", 0);
    e.riskLevel = j.value("riskLevel", 0);
    e.materialVsActivity = j.value("materialVsActivity", 0);
    e.bookEnabled = j.value("bookEnabled", false);
    e.bookPath = j.value("bookPath", "");
    e.bookMaxDepth = j.value("bookMaxDepth", 12);
    e.bookVariety = j.value("bookVariety", 1);
    e.bookLinePreference = j.value("bookLinePreference", "");
    if (j.contains("rawUciOverrides") && j["rawUciOverrides"].is_object()) {
        e.rawUciOverrides = j["rawUciOverrides"].get<std::map<std::string, std::string>>();
    }
}

static void to_json(json& j, const VisualConfig& v) {
    j = json{
        {"arrowCount", v.arrowCount}, {"arrows", v.arrows},
        {"colorMode", v.colorMode}, {"showArrowNumbers", v.showArrowNumbers},
        {"showEvalAtTip", v.showEvalAtTip}, {"evalTipStyle", v.evalTipStyle},
        {"arrowOutline", v.arrowOutline}, {"arrowGlow", v.arrowGlow}, {"arrowFadeSec", v.arrowFadeSec},
        {"showPremoveArrow", v.showPremoveArrow}, {"premoveStyle", v.premoveStyle},
        {"showThreatArrow", v.showThreatArrow}, {"threatColor", v.threatColor},
        {"highlightFromTo", v.highlightFromTo}, {"highlightFill", v.highlightFill},
        {"highlightColor", v.highlightColor}, {"highlightOpacity", v.highlightOpacity},
        {"highlightHanging", v.highlightHanging}, {"highlightAttacked", v.highlightAttacked},
        {"showCoordinates", v.showCoordinates}, {"showBoardBorder", v.showBoardBorder},
        {"arrowsOnlyMode", v.arrowsOnlyMode},
        {"evalBarEnabled", v.evalBarEnabled}, {"evalBarPosition", v.evalBarPosition},
        {"evalBarWidth", v.evalBarWidth}, {"evalBarStyle", v.evalBarStyle},
        {"evalBarFlipWithBoard", v.evalBarFlipWithBoard}, {"evalBarOffset", v.evalBarOffset},
        {"pvHudEnabled", v.pvHudEnabled}, {"pvLinesShown", v.pvLinesShown},
        {"pvFontSize", v.pvFontSize}, {"pvUseSan", v.pvUseSan},
        {"pvMaxMoves", v.pvMaxMoves}, {"pvHudOffset", v.pvHudOffset},
        {"theme", static_cast<int>(v.theme)}, {"fontStyle", static_cast<int>(v.fontStyle)},
        {"accentColor", v.accentColor},
        {"whiteGlowEnabled", v.whiteGlowEnabled}, {"glowIntensity", v.glowIntensity},
        {"snowflakeEffect", v.snowflakeEffect}, {"snowOnOverlay", v.snowOnOverlay},
        {"snowIntensity", v.snowIntensity},
        {"uiFontScale", v.uiFontScale}, {"overlayOpacity", v.overlayOpacity},
        {"autoFadeOnBoard", v.autoFadeOnBoard}, {"autoFadeOpacity", v.autoFadeOpacity}
    };
}
static void from_json(const json& j, VisualConfig& v) {
    v.arrowCount = j.value("arrowCount", defaults::kDefaultArrowCount);
    if (j.contains("arrows") && j["arrows"].is_array()) {
        for (size_t i = 0; i < 8 && i < j["arrows"].size(); ++i) {
            v.arrows[i] = j["arrows"][i].get<ArrowSlotStyle>();
        }
    }
    v.colorMode = j.value("colorMode", 0);
    v.showArrowNumbers = j.value("showArrowNumbers", true);
    v.showEvalAtTip = j.value("showEvalAtTip", true);
    v.evalTipStyle = j.value("evalTipStyle", 1);
    v.arrowOutline = j.value("arrowOutline", true);
    v.arrowGlow = j.value("arrowGlow", true);
    v.arrowFadeSec = j.value("arrowFadeSec", defaults::kArrowFadeSec);
    v.showPremoveArrow = j.value("showPremoveArrow", false);
    if (j.contains("premoveStyle")) v.premoveStyle = j["premoveStyle"].get<ArrowSlotStyle>();
    v.showThreatArrow = j.value("showThreatArrow", false);
    if (j.contains("threatColor")) v.threatColor = j["threatColor"].get<Color4>();
    v.highlightFromTo = j.value("highlightFromTo", false);
    v.highlightFill = j.value("highlightFill", false);
    if (j.contains("highlightColor")) v.highlightColor = j["highlightColor"].get<Color4>();
    v.highlightOpacity = j.value("highlightOpacity", 0.22f);
    v.highlightHanging = j.value("highlightHanging", false);
    v.highlightAttacked = j.value("highlightAttacked", false);
    v.showCoordinates = j.value("showCoordinates", false);
    v.showBoardBorder = j.value("showBoardBorder", false);
    v.arrowsOnlyMode = j.value("arrowsOnlyMode", false);
    v.evalBarEnabled = j.value("evalBarEnabled", true);
    v.evalBarPosition = j.value("evalBarPosition", 0);
    v.evalBarWidth = j.value("evalBarWidth", 24.0f);
    v.evalBarStyle = j.value("evalBarStyle", 1);
    v.evalBarFlipWithBoard = j.value("evalBarFlipWithBoard", true);
    if (j.contains("evalBarOffset")) v.evalBarOffset = j["evalBarOffset"].get<Vec2f>();
    v.pvHudEnabled = j.value("pvHudEnabled", true);
    v.pvLinesShown = j.value("pvLinesShown", defaults::kPvLinesShown);
    v.pvFontSize = j.value("pvFontSize", 13.5f);
    v.pvUseSan = j.value("pvUseSan", true);
    v.pvMaxMoves = j.value("pvMaxMoves", defaults::kPvMaxMoves);
    if (j.contains("pvHudOffset")) v.pvHudOffset = j["pvHudOffset"].get<Vec2f>();
    v.theme = static_cast<ThemeVariant>(j.value("theme", 0));
    v.fontStyle = static_cast<FontStyle>(j.value("fontStyle", 0));
    if (j.contains("accentColor")) v.accentColor = j["accentColor"].get<Color4>();
    else v.accentColor = Color4::fromHex(0xF4F4F6, 1.0f);
    v.whiteGlowEnabled = j.value("whiteGlowEnabled", true);
    v.glowIntensity = j.value("glowIntensity", 0.90f);
    v.snowflakeEffect = j.value("snowflakeEffect", false);
    v.snowOnOverlay = j.value("snowOnOverlay", false);
    v.snowIntensity = j.value("snowIntensity", 1.0f);
    v.uiFontScale = j.value("uiFontScale", 1.0f);
    v.overlayOpacity = j.value("overlayOpacity", defaults::kDefaultOpacity);
    v.autoFadeOnBoard = j.value("autoFadeOnBoard", defaults::kAutoFadeOnBoard);
    v.autoFadeOpacity = j.value("autoFadeOpacity", defaults::kAutoFadeOpacity);
}

static void to_json(json& j, const AnalysisConfig& a) {
    j = json{
        {"tacticsHanging", a.tacticsHanging}, {"tacticsForks", a.tacticsForks},
        {"tacticsPins", a.tacticsPins}, {"tacticsSkewers", a.tacticsSkewers},
        {"tacticsDiscovered", a.tacticsDiscovered},
        {"mateBannerEnabled", a.mateBannerEnabled}, {"mateSearchCap", a.mateSearchCap},
        {"pawnStructureEnabled", a.pawnStructureEnabled},
        {"pawnHighlightSquares", a.pawnHighlightSquares},
        {"kingSafetyEnabled", a.kingSafetyEnabled},
        {"materialBalanceEnabled", a.materialBalanceEnabled},
        {"phaseIndicatorEnabled", a.phaseIndicatorEnabled},
        {"evalGraphEnabled", a.evalGraphEnabled},
        {"puzzleMode", a.puzzleMode}
    };
}
static void from_json(const json& j, AnalysisConfig& a) {
    a.tacticsHanging = j.value("tacticsHanging", true);
    a.tacticsForks = j.value("tacticsForks", true);
    a.tacticsPins = j.value("tacticsPins", true);
    a.tacticsSkewers = j.value("tacticsSkewers", false);
    a.tacticsDiscovered = j.value("tacticsDiscovered", false);
    a.mateBannerEnabled = j.value("mateBannerEnabled", true);
    a.mateSearchCap = j.value("mateSearchCap", defaults::kMateSearchCap);
    a.pawnStructureEnabled = j.value("pawnStructureEnabled", true);
    a.pawnHighlightSquares = j.value("pawnHighlightSquares", false);
    a.kingSafetyEnabled = j.value("kingSafetyEnabled", true);
    a.materialBalanceEnabled = j.value("materialBalanceEnabled", true);
    a.phaseIndicatorEnabled = j.value("phaseIndicatorEnabled", true);
    a.evalGraphEnabled = j.value("evalGraphEnabled", true);
    a.puzzleMode = j.value("puzzleMode", false);
}

static void to_json(json& j, const AutoplayConfig& ap) {
    j = json{
        {"preset", ap.preset},
        {"minDelayMs", ap.minDelayMs}, {"maxDelayMs", ap.maxDelayMs},
        {"complexityScaling", ap.complexityScaling},
        {"thinkPauseChance", ap.thinkPauseChance},
        {"thinkPauseExtraMs", ap.thinkPauseExtraMs},
        {"openingFastMoves", ap.openingFastMoves},
        {"openingSpeedMult", ap.openingSpeedMult},
        {"hoverSettleMs", ap.hoverSettleMs},
        {"mouseSpeed", ap.mouseSpeed}, {"curveFactor", ap.curveFactor},
        {"jitterPx", ap.jitterPx}, {"overshootChance", ap.overshootChance},
        {"clickHoldMinMs", ap.clickHoldMinMs}, {"clickHoldMaxMs", ap.clickHoldMaxMs},
        {"randomizeTopN", ap.randomizeTopN}, {"maxCpLoss", ap.maxCpLoss},
        {"softmaxSelection", ap.softmaxSelection},
        {"casualInaccuracyChance", ap.casualInaccuracyChance},
        {"dragPieces", ap.dragPieces},
        {"mixedDragMode", ap.mixedDragMode},
        {"dragChance", ap.dragChance}
    };
}
static void from_json(const json& j, AutoplayConfig& ap) {
    ap.preset = j.value("preset", 2);
    ap.minDelayMs = j.value("minDelayMs", defaults::kHumanMinDelayMs);
    ap.maxDelayMs = j.value("maxDelayMs", defaults::kHumanMaxDelayMs);
    ap.complexityScaling = j.value("complexityScaling", true);
    ap.thinkPauseChance = j.value("thinkPauseChance", 0.14f);
    ap.thinkPauseExtraMs = j.value("thinkPauseExtraMs", 1200);
    ap.openingFastMoves = j.value("openingFastMoves", 6);
    ap.openingSpeedMult = j.value("openingSpeedMult", 0.65f);
    ap.hoverSettleMs = j.value("hoverSettleMs", 45.0f);
    ap.mouseSpeed = j.value("mouseSpeed", defaults::kHumanMouseSpeed);
    ap.curveFactor = j.value("curveFactor", defaults::kHumanCurveFactor);
    ap.jitterPx = j.value("jitterPx", defaults::kHumanJitterPx);
    ap.overshootChance = j.value("overshootChance", 0.14f);
    ap.clickHoldMinMs = j.value("clickHoldMinMs", 48);
    ap.clickHoldMaxMs = j.value("clickHoldMaxMs", 115);
    ap.randomizeTopN = j.value("randomizeTopN", 1);
    ap.maxCpLoss = j.value("maxCpLoss", 35);
    ap.softmaxSelection = j.value("softmaxSelection", true);
    ap.casualInaccuracyChance = j.value("casualInaccuracyChance", 0.0f);
    ap.dragPieces = j.value("dragPieces", false);
    ap.mixedDragMode = j.value("mixedDragMode", true);
    ap.dragChance = j.value("dragChance", 0.35f);
}

static void to_json(json& j, const ProfileConfig& p) {
    j = json{
        {"name", p.name}, {"winX", p.winX}, {"winY", p.winY},
        {"winW", p.winW}, {"winH", p.winH},
        {"captureBackend", static_cast<int>(p.captureBackend)},
        {"inputMode", p.inputMode},
        {"captureFps", p.captureFps}, {"debounceMs", p.debounceMs},
        {"activeBoardProfileIdx", p.activeBoardProfileIdx},
        {"boardProfiles", p.boardProfiles},
        {"primaryEngineId", p.primaryEngineId},
        {"secondaryEngineId", p.secondaryEngineId},
        {"comparisonMode", p.comparisonMode},
        {"engineConfigs", p.engineConfigs},
        {"visual", p.visual},
        {"analysis", p.analysis},
        {"autoplay", p.autoplay},
        {"hotkeys", p.hotkeys}
    };
}
static void from_json(const json& j, ProfileConfig& p) {
    p.name = j.value("name", "Default");
    p.winX = j.value("winX", defaults::kDefaultWinX);
    p.winY = j.value("winY", defaults::kDefaultWinY);
    p.winW = j.value("winW", defaults::kDefaultWinW);
    p.winH = j.value("winH", defaults::kDefaultWinH);
    p.captureBackend = static_cast<CaptureBackendType>(j.value("captureBackend", 0));
    p.inputMode = j.value("inputMode", 1);
    p.captureFps = j.value("captureFps", defaults::kCaptureFps);
    p.debounceMs = j.value("debounceMs", defaults::kDebounceMs);
    p.activeBoardProfileIdx = j.value("activeBoardProfileIdx", 0);
    if (j.contains("boardProfiles") && j["boardProfiles"].is_array() && !j["boardProfiles"].empty()) {
        p.boardProfiles = j["boardProfiles"].get<std::vector<BoardProfile>>();
    } else {
        p.boardProfiles = {BoardProfile{}};
    }
    p.primaryEngineId = j.value("primaryEngineId", "");
    p.secondaryEngineId = j.value("secondaryEngineId", "");
    p.comparisonMode = j.value("comparisonMode", false);
    if (j.contains("engineConfigs") && j["engineConfigs"].is_object()) {
        p.engineConfigs = j["engineConfigs"].get<std::map<std::string, EngineProfileConfig>>();
    }
    if (j.contains("visual")) p.visual = j["visual"].get<VisualConfig>();
    if (j.contains("analysis")) p.analysis = j["analysis"].get<AnalysisConfig>();
    if (j.contains("autoplay")) p.autoplay = j["autoplay"].get<AutoplayConfig>();
    if (j.contains("hotkeys") && j["hotkeys"].is_array()) {
        for (size_t i = 0; i < p.hotkeys.size() && i < j["hotkeys"].size(); ++i) {
            p.hotkeys[i] = j["hotkeys"][i].get<KeyBinding>();
        }
    }
}

ProfileConfig ProfileConfig::makeDefault(const std::string& profileName) {
    ProfileConfig p;
    p.name = profileName;
    p.boardProfiles.push_back(BoardProfile{});

    // Default arrow slot palette (Calm Black & White / Monochrome)
    static constexpr uint32_t kSlotHex[8] = {
        0xF2F2F4, 0xA8AAB4, 0x6E707A, 0x50525A,
        0x42444C, 0x363840, 0x2C2E34, 0x22242A
    };
    static constexpr float kSlotOpacity[8] = {
        0.92f, 0.80f, 0.68f, 0.56f, 0.48f, 0.42f, 0.36f, 0.32f
    };
    for (int i = 0; i < 8; ++i) {
        p.visual.arrows[i].color = Color4::fromHex(kSlotHex[i], kSlotOpacity[i]);
        p.visual.arrows[i].opacity = kSlotOpacity[i];
        p.visual.arrows[i].thickness = std::max(4.5f, 8.5f - i * 0.7f);
        p.visual.arrows[i].headSize = std::max(13.0f, 19.0f - i * 0.8f);
    }
    p.visual.showArrowNumbers = true;
    p.visual.premoveStyle.color = Color4::fromHex(0xD8D8E0, 0.38f);
    p.visual.premoveStyle.lineStyle = 1; // Dashed
    p.visual.premoveStyle.thickness = 5.5f;

    // Default hotkeys
    p.hotkeys[static_cast<size_t>(HotkeyAction::ToggleLock)]     = {VK_F8, false, false, false};
    p.hotkeys[static_cast<size_t>(HotkeyAction::ToggleOverlay)]  = {VK_F9, false, false, false};
    p.hotkeys[static_cast<size_t>(HotkeyAction::ToggleAnalysis)] = {VK_F6, false, false, false};
    p.hotkeys[static_cast<size_t>(HotkeyAction::ToggleAutoplay)] = {VK_F7, false, false, false};
    p.hotkeys[static_cast<size_t>(HotkeyAction::ToggleStreamer)] = {VK_F10, false, false, false};
    p.hotkeys[static_cast<size_t>(HotkeyAction::CycleEngine)]    = {'E', true, true, false};
    p.hotkeys[static_cast<size_t>(HotkeyAction::NextArrowSet)]   = {VK_OEM_6, true, false, false};
    p.hotkeys[static_cast<size_t>(HotkeyAction::PrevArrowSet)]   = {VK_OEM_4, true, false, false};
    p.hotkeys[static_cast<size_t>(HotkeyAction::RevealPuzzle)]   = {VK_SPACE, true, false, false};
    p.hotkeys[static_cast<size_t>(HotkeyAction::ExitApp)]        = {VK_END, true, true, false};

    return p;
}

AppConfig AppConfig::makeDefault() {
    AppConfig c;
    c.profiles.push_back(ProfileConfig::makeDefault("Default"));
    return c;
}

ProfileConfig& AppConfig::activeProfile() {
    if (profiles.empty()) profiles.push_back(ProfileConfig::makeDefault("Default"));
    if (activeProfileIdx < 0 || activeProfileIdx >= static_cast<int>(profiles.size())) {
        activeProfileIdx = 0;
    }
    return profiles[activeProfileIdx];
}

const ProfileConfig& AppConfig::activeProfile() const {
    return const_cast<AppConfig*>(this)->activeProfile();
}

ConfigManager& ConfigManager::instance() {
    static ConfigManager inst;
    return inst;
}

ConfigManager::ConfigManager() {
    config_ = AppConfig::makeDefault();
}

bool ConfigManager::load(const std::string& path) {
    configPath_ = path;
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        LCA_LOG_INFO("Config", "No existing config at " + path + ", using defaults");
        return false;
    }
    try {
        json j;
        ifs >> j;
        int fileVer = j.value("version", 1);
        // Future migration hook
        if (fileVer < defaults::kConfigVersion) {
            LCA_LOG_INFO("Config", "Migrating config from version " + std::to_string(fileVer));
        }
        config_.version = defaults::kConfigVersion;
        config_.dontShowGreetingAgain = j.value("dontShowGreetingAgain", false);
        config_.language = j.value("language", "English");
        config_.debugLogging = j.value("debugLogging", false);
        config_.activeProfileIdx = j.value("activeProfileIdx", 0);
        if (j.contains("profiles") && j["profiles"].is_array() && !j["profiles"].empty()) {
            config_.profiles = j["profiles"].get<std::vector<ProfileConfig>>();
        } else {
            config_.profiles = {ProfileConfig::makeDefault("Default")};
        }
        Logger::instance().setDebugEnabled(config_.debugLogging);
        return true;
    } catch (const std::exception& ex) {
        LCA_LOG_ERROR("Config", std::string("Failed to parse config: ") + ex.what());
        return false;
    }
}

bool ConfigManager::save(const std::string& path) const {
    try {
        json j = {
            {"version", defaults::kConfigVersion},
            {"dontShowGreetingAgain", config_.dontShowGreetingAgain},
            {"language", config_.language},
            {"debugLogging", config_.debugLogging},
            {"activeProfileIdx", config_.activeProfileIdx},
            {"profiles", config_.profiles}
        };
        std::string tmpPath = path + ".tmp";
        std::ofstream ofs(tmpPath, std::ios::trunc);
        if (!ofs.is_open()) return false;
        ofs << j.dump(2);
        ofs.flush();
        ofs.close();
        if (!ofs) return false;
        MoveFileExA(tmpPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        return true;
    } catch (const std::exception& ex) {
        LCA_LOG_ERROR("Config", std::string("Failed to save config: ") + ex.what());
        return false;
    }
}

bool ConfigManager::exportProfileJson(int idx, const std::string& path) const {
    if (idx < 0 || idx >= static_cast<int>(config_.profiles.size())) return false;
    try {
        json j = {
            {"version", defaults::kConfigVersion},
            {"profile", config_.profiles[idx]}
        };
        std::string tmpPath = path + ".tmp";
        std::ofstream ofs(tmpPath, std::ios::trunc);
        if (!ofs.is_open()) return false;
        ofs << j.dump(2);
        ofs.flush();
        ofs.close();
        if (!ofs) return false;
        MoveFileExA(tmpPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        return true;
    } catch (...) {
        return false;
    }
}

bool ConfigManager::importProfileJson(const std::string& path) {
    try {
        std::ifstream ifs(path);
        if (!ifs.is_open()) return false;
        json j;
        ifs >> j;
        if (!j.contains("profile")) return false;
        ProfileConfig p = j["profile"].get<ProfileConfig>();
        p.name += " (Imported)";
        config_.profiles.push_back(std::move(p));
        config_.activeProfileIdx = static_cast<int>(config_.profiles.size()) - 1;
        return true;
    } catch (...) {
        return false;
    }
}

void ConfigManager::resetAll() {
    config_ = AppConfig::makeDefault();
}

void ConfigManager::resetTabDefaults(AppTab tab) {
    auto& prof = config_.activeProfile();
    auto def = ProfileConfig::makeDefault(prof.name);
    switch (tab) {
        case AppTab::Board:
            prof.captureBackend = def.captureBackend;
            prof.captureFps = def.captureFps;
            prof.debounceMs = def.debounceMs;
            prof.boardProfiles = def.boardProfiles;
            prof.activeBoardProfileIdx = 0;
            break;
        case AppTab::Visual:
            prof.visual = def.visual;
            break;
        case AppTab::Analysis:
            prof.analysis = def.analysis;
            break;
        case AppTab::Config:
            prof.hotkeys = def.hotkeys;
            break;
        default:
            break;
    }
}

} // namespace lca
