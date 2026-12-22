#pragma once

#include "core/Types.hpp"
#include "config/Config.hpp"
#include <imgui.h>
#include <string>
#include <vector>

namespace lca::ui {

struct ThemePalette {
    ImVec4 bg;
    ImVec4 panel;
    ImVec4 panelElevated;
    ImVec4 panelHover;
    ImVec4 border;
    ImVec4 textPrimary;
    ImVec4 textSecondary;
    ImVec4 accent;
    ImVec4 glow;       // Always crisp white when whiteGlowEnabled is true
    ImVec4 danger;
    ImVec4 success;
    ImVec4 warning;
    ImVec4 holidayRed;
    bool isLight = false;
    bool isChristmas = false;
    float glowStrength = 0.9f;
};

ThemePalette getPalette(const VisualConfig& vis);
void applyImGuiStyle(const VisualConfig& vis);

// Smooth ease-out animation tracker by ImGui ID
float animateFloat(ImGuiID id, float target, float durationSec = 0.15f);

// Soft layered white/accent glow helpers
void drawSoftGlowRect(ImDrawList* dl, ImVec2 pMin, ImVec2 pMax, float rounding, ImVec4 glowCol, float intensity);
void drawSoftGlowCircle(ImDrawList* dl, ImVec2 center, float radius, ImVec4 glowCol, float intensity);
void drawSoftGlowLine(ImDrawList* dl, ImVec2 a, ImVec2 b, float thickness, ImVec4 glowCol, float intensity);

// Gentle parallax snowflake particle effect
class SnowSystem {
public:
    SnowSystem();
    void updateAndDraw(ImDrawList* dl, ImVec2 origin, ImVec2 size, float dt, float intensity, bool christmasTint, bool drawCrystals);

private:
    struct Flake {
        float x = 0.0f;       // normalized 0..1
        float y = 0.0f;       // normalized 0..1
        float speed = 0.05f;
        float radius = 2.0f;
        float phase = 0.0f;
        float sway = 0.015f;
        float rot = 0.0f;
        float rotSpeed = 0.5f;
        float alpha = 0.6f;
        bool crystal = false;
    };
    std::vector<Flake> flakes_;
    float time_ = 0.0f;
};

// Vector branding & thin-stroke line icons (no bitmaps)
void drawMoonLogo(ImDrawList* dl, ImVec2 center, float radius, ImU32 color, ImU32 bgCutColor);
void drawTabIcon(ImDrawList* dl, AppTab tab, ImVec2 center, float size, ImU32 color);
void drawLockIcon(ImDrawList* dl, ImVec2 center, float size, bool locked, ImU32 color);
void drawEyeIcon(ImDrawList* dl, ImVec2 center, float size, bool crossed, ImU32 color);
void drawSnowflakeIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 color);
void drawDiscordIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 color);
void drawYouTubeIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 color);
void drawGitHubIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 color);
void drawDownloadIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 color);
void drawFolderIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 color);
void drawExternalIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 color);
void drawCopyIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 color);
void drawRefreshIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 color);
void drawCheckIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 color);
void drawSparkleIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 color);

// Custom Lunar controls (no default ImGui chrome)
bool flatToggle(const char* label, bool* v, const ThemePalette& pal);
bool thinSliderFloat(const char* label, float* v, float vMin, float vMax, const char* fmt, const ThemePalette& pal);
bool thinSliderInt(const char* label, int* v, int vMin, int vMax, const char* fmt, const ThemePalette& pal);
bool ghostButton(const char* label, const ImVec2& size, const ThemePalette& pal, bool active = false);
bool primaryButton(const char* label, const ImVec2& size, const ThemePalette& pal);
void statusPill(const char* text, ImVec4 dotColor, const ThemePalette& pal);
void cardBegin(const char* id, const ThemePalette& pal, float height = 0.0f);
void cardEnd();
void hairlineSeparator(const ThemePalette& pal);
void sectionHeader(const char* title, const ThemePalette& pal);

} // namespace lca::ui
