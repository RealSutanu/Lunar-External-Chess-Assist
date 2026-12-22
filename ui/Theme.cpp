#include "ui/Theme.hpp"
#include <imgui_internal.h>
#include <unordered_map>
#include <type_traits>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <random>

namespace lca::ui {

ThemePalette getPalette(const VisualConfig& vis) {
    ThemePalette p;
    p.accent       = ImVec4(vis.accentColor.r, vis.accentColor.g, vis.accentColor.b, 1.0f);
    p.danger       = ImVec4(0.92f, 0.36f, 0.36f, 1.0f);
    p.success      = ImVec4(0.38f, 0.86f, 0.62f, 1.0f);
    p.warning      = ImVec4(0.94f, 0.78f, 0.42f, 1.0f);
    p.holidayRed   = ImVec4(0.88f, 0.28f, 0.30f, 1.0f);
    p.glowStrength = vis.whiteGlowEnabled ? std::clamp(vis.glowIntensity, 0.0f, 1.5f) : 0.0f;
    p.glow         = vis.whiteGlowEnabled ? ImVec4(0.96f, 0.97f, 1.0f, 1.0f) : p.accent;
    p.isLight      = (vis.theme == ThemeVariant::Light);
    p.isChristmas  = (vis.theme == ThemeVariant::Christmas);

    if (vis.theme == ThemeVariant::OledBlack) {
        p.bg            = ImVec4(0.000f, 0.000f, 0.000f, 1.0f);
        p.panel         = ImVec4(0.032f, 0.032f, 0.038f, 1.0f);
        p.panelElevated = ImVec4(0.055f, 0.055f, 0.066f, 1.0f);
        p.panelHover    = ImVec4(0.088f, 0.088f, 0.104f, 1.0f);
        p.border        = ImVec4(0.130f, 0.130f, 0.155f, 1.0f);
        p.textPrimary   = ImVec4(0.965f, 0.965f, 0.980f, 1.0f);
        p.textSecondary = ImVec4(0.540f, 0.545f, 0.590f, 1.0f);
    } else if (vis.theme == ThemeVariant::Light) {
        p.bg            = ImVec4(0.955f, 0.960f, 0.970f, 1.0f);
        p.panel         = ImVec4(1.000f, 1.000f, 1.000f, 1.0f);
        p.panelElevated = ImVec4(0.980f, 0.982f, 0.990f, 1.0f);
        p.panelHover    = ImVec4(0.915f, 0.922f, 0.940f, 1.0f);
        p.border        = ImVec4(0.830f, 0.840f, 0.870f, 1.0f);
        p.textPrimary   = ImVec4(0.075f, 0.080f, 0.100f, 1.0f);
        p.textSecondary = ImVec4(0.410f, 0.420f, 0.470f, 1.0f);
        p.accent        = ImVec4(0.110f, 0.115f, 0.145f, 1.0f);
        p.glow          = ImVec4(0.55f, 0.58f, 0.68f, 1.0f);
    } else if (vis.theme == ThemeVariant::Christmas) {
        // Midnight pine & frost-white with subtle festive crimson accents
        p.bg            = ImVec4(0.024f, 0.047f, 0.041f, 1.0f);
        p.panel         = ImVec4(0.045f, 0.082f, 0.072f, 1.0f);
        p.panelElevated = ImVec4(0.062f, 0.110f, 0.096f, 1.0f);
        p.panelHover    = ImVec4(0.086f, 0.145f, 0.128f, 1.0f);
        p.border        = ImVec4(0.118f, 0.205f, 0.180f, 1.0f);
        p.textPrimary   = ImVec4(0.950f, 0.975f, 0.968f, 1.0f);
        p.textSecondary = ImVec4(0.510f, 0.630f, 0.595f, 1.0f);
        p.accent        = ImVec4(0.920f, 0.960f, 0.950f, 1.0f);
        p.glow          = ImVec4(0.92f, 0.98f, 0.96f, 1.0f);
        p.success       = ImVec4(0.32f, 0.84f, 0.56f, 1.0f);
    } else {
        // Default Obsidian Black & White (#08080A bg, #111115 panels, #22222A borders)
        p.bg            = ImVec4(0.031f, 0.031f, 0.039f, 1.0f);
        p.panel         = ImVec4(0.063f, 0.063f, 0.076f, 1.0f);
        p.panelElevated = ImVec4(0.086f, 0.086f, 0.104f, 1.0f);
        p.panelHover    = ImVec4(0.118f, 0.118f, 0.142f, 1.0f);
        p.border        = ImVec4(0.145f, 0.145f, 0.175f, 1.0f);
        p.textPrimary   = ImVec4(0.955f, 0.955f, 0.968f, 1.0f);
        p.textSecondary = ImVec4(0.545f, 0.550f, 0.600f, 1.0f);
    }
    return p;
}

void applyImGuiStyle(const VisualConfig& vis) {
    ThemePalette pal = getPalette(vis);
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding    = 10.0f;
    s.ChildRounding     = 9.0f;
    s.FrameRounding     = 6.0f;
    s.PopupRounding     = 8.0f;
    s.ScrollbarRounding = 6.0f;
    s.GrabRounding      = 6.0f;
    s.TabRounding       = 6.0f;

    s.WindowBorderSize  = 1.0f;
    s.ChildBorderSize   = 1.0f;
    s.FrameBorderSize   = 1.0f;
    s.PopupBorderSize   = 1.0f;

    s.WindowPadding     = ImVec2(16, 14);
    s.FramePadding      = ImVec2(12, 7);
    s.ItemSpacing       = ImVec2(10, 9);
    s.ScrollbarSize     = 6.0f;

    auto* c = s.Colors;
    c[ImGuiCol_WindowBg]            = pal.bg;
    c[ImGuiCol_ChildBg]             = pal.panel;
    c[ImGuiCol_PopupBg]             = pal.panelElevated;
    c[ImGuiCol_Border]              = pal.border;
    c[ImGuiCol_BorderShadow]        = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_Text]                = pal.textPrimary;
    c[ImGuiCol_TextDisabled]        = pal.textSecondary;
    c[ImGuiCol_FrameBg]             = pal.panelElevated;
    c[ImGuiCol_FrameBgHovered]      = pal.panelHover;
    c[ImGuiCol_FrameBgActive]       = pal.panelHover;
    c[ImGuiCol_Button]              = pal.panelElevated;
    c[ImGuiCol_ButtonHovered]       = pal.panelHover;
    c[ImGuiCol_ButtonActive]        = ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.22f);
    c[ImGuiCol_Header]              = ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.10f);
    c[ImGuiCol_HeaderHovered]       = ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.16f);
    c[ImGuiCol_HeaderActive]        = ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.22f);
    c[ImGuiCol_CheckMark]           = pal.accent;
    c[ImGuiCol_SliderGrab]          = pal.accent;
    c[ImGuiCol_SliderGrabActive]    = pal.glow;
    c[ImGuiCol_Separator]           = pal.border;
    c[ImGuiCol_ScrollbarBg]         = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab]       = ImVec4(pal.textSecondary.x, pal.textSecondary.y, pal.textSecondary.z, 0.35f);
    c[ImGuiCol_ScrollbarGrabHovered]= ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.55f);
    c[ImGuiCol_ScrollbarGrabActive] = pal.accent;

    ImGui::GetIO().FontGlobalScale = std::clamp(vis.uiFontScale, 0.80f, 1.45f);
}

float animateFloat(ImGuiID id, float target, float durationSec) {
    static std::unordered_map<ImGuiID, float> state;
    if (state.size() > 2048) state.clear();
    float& cur = state[id];
    float dt = std::clamp(ImGui::GetIO().DeltaTime, 0.001f, 0.05f);
    float speed = (durationSec > 0.001f) ? (dt / durationSec) : 1.0f;
    float factor = 1.0f - std::exp(-5.2f * speed);
    cur += (target - cur) * std::clamp(factor, 0.0f, 1.0f);
    if (std::abs(cur - target) < 0.001f) cur = target;
    return cur;
}

void drawSoftGlowRect(ImDrawList* dl, ImVec2 pMin, ImVec2 pMax, float rounding, ImVec4 glowCol, float intensity) {
    if (!dl || intensity <= 0.01f) return;
    static constexpr float kSpread[4] = {1.5f, 4.0f, 7.5f, 12.0f};
    static constexpr float kAlpha[4]  = {0.14f, 0.075f, 0.036f, 0.016f};
    for (int i = 0; i < 4; ++i) {
        float s = kSpread[i];
        ImU32 col = ImGui::ColorConvertFloat4ToU32(
            ImVec4(glowCol.x, glowCol.y, glowCol.z, std::clamp(kAlpha[i] * intensity, 0.0f, 1.0f)));
        dl->AddRect(
            ImVec2(pMin.x - s, pMin.y - s),
            ImVec2(pMax.x + s, pMax.y + s),
            col, rounding + s * 0.55f, 0, 1.6f);
    }
}

void drawSoftGlowCircle(ImDrawList* dl, ImVec2 center, float radius, ImVec4 glowCol, float intensity) {
    if (!dl || intensity <= 0.01f) return;
    static constexpr float kScale[4] = {1.18f, 1.48f, 1.85f, 2.35f};
    static constexpr float kAlpha[4] = {0.14f, 0.075f, 0.035f, 0.015f};
    for (int i = 0; i < 4; ++i) {
        ImU32 col = ImGui::ColorConvertFloat4ToU32(
            ImVec4(glowCol.x, glowCol.y, glowCol.z, std::clamp(kAlpha[i] * intensity, 0.0f, 1.0f)));
        dl->AddCircleFilled(center, radius * kScale[i], col, 28);
    }
}

void drawSoftGlowLine(ImDrawList* dl, ImVec2 a, ImVec2 b, float thickness, ImVec4 glowCol, float intensity) {
    if (!dl || intensity <= 0.01f) return;
    static constexpr float kAdd[3]   = {3.0f, 7.0f, 12.0f};
    static constexpr float kAlpha[3] = {0.14f, 0.065f, 0.025f};
    for (int i = 0; i < 3; ++i) {
        ImU32 col = ImGui::ColorConvertFloat4ToU32(
            ImVec4(glowCol.x, glowCol.y, glowCol.z, std::clamp(kAlpha[i] * intensity, 0.0f, 1.0f)));
        dl->AddLine(a, b, col, thickness + kAdd[i]);
    }
}

SnowSystem::SnowSystem() {
    std::mt19937 rng(20261225u);
    std::uniform_real_distribution<float> u01(0.0f, 1.0f);
    flakes_.resize(72);
    for (size_t i = 0; i < flakes_.size(); ++i) {
        auto& f = flakes_[i];
        f.x = u01(rng);
        f.y = u01(rng);
        float layer = (i < 34) ? 0.45f : (i < 58 ? 0.78f : 1.0f);
        f.speed = (0.022f + u01(rng) * 0.042f) * layer;
        f.radius = (1.1f + u01(rng) * 2.4f) * layer;
        f.phase = u01(rng) * 6.28318f;
        f.sway = 0.008f + u01(rng) * 0.016f;
        f.rot = u01(rng) * 6.28318f;
        f.rotSpeed = (u01(rng) - 0.5f) * 1.1f;
        f.alpha = (0.18f + u01(rng) * 0.42f) * layer;
        f.crystal = (i >= 58);
    }
}

void SnowSystem::updateAndDraw(ImDrawList* dl, ImVec2 origin, ImVec2 size, float dt, float intensity, bool christmasTint, bool drawCrystals) {
    if (!dl || size.x < 10.0f || size.y < 10.0f || intensity <= 0.01f) return;
    float cdt = std::clamp(dt, 0.0f, 0.05f);
    time_ += cdt;
    float dens = std::clamp(intensity, 0.1f, 2.0f);
    size_t count = std::min(flakes_.size(), static_cast<size_t>(36.0f * dens + 10.0f));

    for (size_t i = 0; i < count; ++i) {
        auto& f = flakes_[i];
        f.y += f.speed * cdt * (0.75f + 0.25f * dens);
        f.rot += f.rotSpeed * cdt;
        if (f.y > 1.04f) {
            f.y = -0.04f;
        }
        float px = origin.x + (f.x + std::sin(time_ * 0.7f + f.phase) * f.sway) * size.x;
        float py = origin.y + f.y * size.y;
        ImVec2 pos(px, py);

        float a = std::clamp(f.alpha * (christmasTint ? 1.15f : 0.85f), 0.05f, 0.75f);
        ImVec4 c = christmasTint ? ImVec4(0.92f, 0.98f, 0.99f, a) : ImVec4(0.95f, 0.96f, 1.0f, a);
        ImU32 col = ImGui::ColorConvertFloat4ToU32(c);

        if (drawCrystals && f.crystal) {
            float r = f.radius * 2.2f;
            ImU32 glowCol = ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, a * 0.20f));
            dl->AddCircleFilled(pos, r * 1.4f, glowCol, 12);
            for (int arm = 0; arm < 3; ++arm) {
                float ang = f.rot + arm * 1.047197f;
                float dx = std::cos(ang) * r;
                float dy = std::sin(ang) * r;
                dl->AddLine(ImVec2(px - dx, py - dy), ImVec2(px + dx, py + dy), col, 1.0f);
            }
        } else {
            if (f.radius > 2.2f) {
                ImU32 halo = ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, a * 0.25f));
                dl->AddCircleFilled(pos, f.radius * 2.1f, halo, 10);
            }
            dl->AddCircleFilled(pos, f.radius, col, 10);
        }
    }
}

void drawMoonLogo(ImDrawList* dl, ImVec2 center, float radius, ImU32 color, ImU32 bgCutColor) {
    dl->AddCircleFilled(center, radius, color, 48);
    ImVec2 cutCenter(center.x + radius * 0.42f, center.y - radius * 0.14f);
    dl->AddCircleFilled(cutCenter, radius * 0.84f, bgCutColor, 48);
}

void drawTabIcon(ImDrawList* dl, AppTab tab, ImVec2 c, float s, ImU32 col) {
    float r = s * 0.42f;
    float th = 1.5f;
    switch (tab) {
        case AppTab::Board:
            dl->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), col, 2.0f, 0, th);
            dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y + r), col, th);
            dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), col, th);
            dl->AddRectFilled(ImVec2(c.x - r, c.y - r), c, col & 0x44FFFFFF, 1.0f);
            dl->AddRectFilled(c, ImVec2(c.x + r, c.y + r), col & 0x44FFFFFF, 1.0f);
            break;
        case AppTab::Engine: {
            float ir = r * 0.68f;
            dl->AddRect(ImVec2(c.x - ir, c.y - ir), ImVec2(c.x + ir, c.y + ir), col, 2.0f, 0, th);
            dl->AddRectFilled(ImVec2(c.x - ir * 0.4f, c.y - ir * 0.4f), ImVec2(c.x + ir * 0.4f, c.y + ir * 0.4f), col, 1.0f);
            for (float off : {-ir * 0.45f, ir * 0.45f}) {
                dl->AddLine(ImVec2(c.x + off, c.y - r), ImVec2(c.x + off, c.y - ir), col, th);
                dl->AddLine(ImVec2(c.x + off, c.y + ir), ImVec2(c.x + off, c.y + r), col, th);
                dl->AddLine(ImVec2(c.x - r, c.y + off), ImVec2(c.x - ir, c.y + off), col, th);
                dl->AddLine(ImVec2(c.x + ir, c.y + off), ImVec2(c.x + r, c.y + off), col, th);
            }
            break;
        }
        case AppTab::Visual:
            dl->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r, c.y - r), col, th + 0.3f);
            dl->AddLine(ImVec2(c.x + r, c.y - r), ImVec2(c.x + r * 0.15f, c.y - r), col, th + 0.3f);
            dl->AddLine(ImVec2(c.x + r, c.y - r), ImVec2(c.x + r, c.y - r * 0.15f), col, th + 0.3f);
            dl->AddCircleFilled(ImVec2(c.x - r, c.y + r), 2.0f, col);
            break;
        case AppTab::Analysis:
            dl->AddLine(ImVec2(c.x - r, c.y + r * 0.55f), ImVec2(c.x - r * 0.3f, c.y - r * 0.15f), col, th);
            dl->AddLine(ImVec2(c.x - r * 0.3f, c.y - r * 0.15f), ImVec2(c.x + r * 0.25f, c.y + r * 0.32f), col, th);
            dl->AddLine(ImVec2(c.x + r * 0.25f, c.y + r * 0.32f), ImVec2(c.x + r, c.y - r * 0.7f), col, th);
            dl->AddCircleFilled(ImVec2(c.x + r, c.y - r * 0.7f), 2.0f, col);
            break;
        case AppTab::Config:
            for (float yOff : {-r * 0.55f, 0.0f, r * 0.55f}) {
                dl->AddLine(ImVec2(c.x - r, c.y + yOff), ImVec2(c.x + r, c.y + yOff), col, th);
            }
            dl->AddCircleFilled(ImVec2(c.x - r * 0.35f, c.y - r * 0.55f), 2.4f, col);
            dl->AddCircleFilled(ImVec2(c.x + r * 0.40f, c.y), 2.4f, col);
            dl->AddCircleFilled(ImVec2(c.x - r * 0.10f, c.y + r * 0.55f), 2.4f, col);
            break;
        case AppTab::About:
            dl->AddCircle(c, r, col, 24, th);
            dl->AddLine(ImVec2(c.x, c.y - r * 0.1f), ImVec2(c.x, c.y + r * 0.5f), col, th);
            dl->AddCircleFilled(ImVec2(c.x, c.y - r * 0.45f), 1.4f, col);
            break;
    }
}

void drawLockIcon(ImDrawList* dl, ImVec2 c, float s, bool locked, ImU32 col) {
    float w = s * 0.36f;
    float h = s * 0.28f;
    dl->AddRect(ImVec2(c.x - w, c.y - h * 0.2f), ImVec2(c.x + w, c.y + h * 1.1f), col, 2.0f, 0, 1.4f);
    float shackleOffset = locked ? 0.0f : -w * 0.35f;
    dl->PathClear();
    dl->PathArcTo(ImVec2(c.x + shackleOffset, c.y - h * 0.2f), w * 0.62f, IM_PI, 2.0f * IM_PI, 12);
    dl->PathStroke(col, 0, 1.4f);
}

void drawEyeIcon(ImDrawList* dl, ImVec2 c, float s, bool crossed, ImU32 col) {
    float rx = s * 0.45f;
    float ry = s * 0.25f;
    dl->AddBezierQuadratic(ImVec2(c.x - rx, c.y), ImVec2(c.x, c.y - ry * 1.8f), ImVec2(c.x + rx, c.y), col, 1.4f);
    dl->AddBezierQuadratic(ImVec2(c.x - rx, c.y), ImVec2(c.x, c.y + ry * 1.8f), ImVec2(c.x + rx, c.y), col, 1.4f);
    dl->AddCircle(c, s * 0.13f, col, 16, 1.4f);
    if (crossed) {
        dl->AddLine(ImVec2(c.x - rx * 0.85f, c.y + ry * 1.1f), ImVec2(c.x + rx * 0.85f, c.y - ry * 1.1f), col, 1.5f);
    }
}

void drawSnowflakeIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col) {
    float r = s * 0.46f;
    for (int i = 0; i < 3; ++i) {
        float ang = i * 1.047197f;
        float dx = std::cos(ang) * r;
        float dy = std::sin(ang) * r;
        dl->AddLine(ImVec2(c.x - dx, c.y - dy), ImVec2(c.x + dx, c.y + dy), col, 1.3f);
    }
    dl->AddCircleFilled(c, 1.8f, col, 10);
}

void drawDiscordIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col) {
    float w = s * 0.46f;
    float h = s * 0.34f;
    dl->AddRect(ImVec2(c.x - w, c.y - h), ImVec2(c.x + w, c.y + h * 0.85f), col, h * 0.55f, 0, 1.5f);
    dl->AddCircleFilled(ImVec2(c.x - w * 0.38f, c.y - h * 0.05f), s * 0.09f, col, 12);
    dl->AddCircleFilled(ImVec2(c.x + w * 0.38f, c.y - h * 0.05f), s * 0.09f, col, 12);
    dl->AddLine(ImVec2(c.x - w * 0.4f, c.y + h * 0.42f), ImVec2(c.x + w * 0.4f, c.y + h * 0.42f), col, 1.3f);
}

void drawYouTubeIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col) {
    float w = s * 0.48f;
    float h = s * 0.34f;
    dl->AddRect(ImVec2(c.x - w, c.y - h), ImVec2(c.x + w, c.y + h), col, 4.0f, 0, 1.5f);
    dl->AddTriangleFilled(
        ImVec2(c.x - s * 0.14f, c.y - s * 0.18f),
        ImVec2(c.x - s * 0.14f, c.y + s * 0.18f),
        ImVec2(c.x + s * 0.20f, c.y),
        col);
}

void drawGitHubIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col) {
    float r = s * 0.42f;
    dl->AddCircle(c, r, col, 24, 1.4f);
    dl->AddLine(ImVec2(c.x - r * 0.55f, c.y + r * 0.55f), ImVec2(c.x - r * 0.15f, c.y + r * 0.15f), col, 1.5f);
    dl->AddLine(ImVec2(c.x + r * 0.55f, c.y - r * 0.20f), ImVec2(c.x + r * 0.15f, c.y + r * 0.15f), col, 1.5f);
    dl->AddCircleFilled(ImVec2(c.x - r * 0.25f, c.y - r * 0.25f), 2.1f, col, 10);
    dl->AddCircleFilled(ImVec2(c.x + r * 0.32f, c.y - r * 0.25f), 2.1f, col, 10);
    dl->AddCircleFilled(ImVec2(c.x, c.y + r * 0.25f), 2.1f, col, 10);
}

void drawDownloadIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col) {
    float r = s * 0.40f;
    dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y + r * 0.45f), col, 1.5f);
    dl->AddLine(ImVec2(c.x - r * 0.55f, c.y - r * 0.05f), ImVec2(c.x, c.y + r * 0.5f), col, 1.5f);
    dl->AddLine(ImVec2(c.x + r * 0.55f, c.y - r * 0.05f), ImVec2(c.x, c.y + r * 0.5f), col, 1.5f);
    dl->AddLine(ImVec2(c.x - r * 0.85f, c.y + r * 0.85f), ImVec2(c.x + r * 0.85f, c.y + r * 0.85f), col, 1.5f);
}

void drawFolderIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col) {
    float w = s * 0.44f, h = s * 0.32f;
    dl->AddRect(ImVec2(c.x - w, c.y - h * 0.65f), ImVec2(c.x + w, c.y + h), col, 2.0f, 0, 1.4f);
    dl->AddLine(ImVec2(c.x - w, c.y - h * 0.65f), ImVec2(c.x - w * 0.2f, c.y - h * 0.65f), col, 1.4f);
    dl->AddLine(ImVec2(c.x - w * 0.2f, c.y - h * 0.65f), ImVec2(c.x, c.y - h * 0.98f), col, 1.4f);
    dl->AddLine(ImVec2(c.x - w, c.y - h * 0.98f), ImVec2(c.x, c.y - h * 0.98f), col, 1.4f);
    dl->AddLine(ImVec2(c.x - w, c.y - h * 0.98f), ImVec2(c.x - w, c.y - h * 0.65f), col, 1.4f);
}

void drawExternalIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col) {
    float r = s * 0.36f;
    dl->AddLine(ImVec2(c.x - r * 0.6f, c.y + r * 0.6f), ImVec2(c.x + r, c.y - r), col, 1.4f);
    dl->AddLine(ImVec2(c.x + r * 0.1f, c.y - r), ImVec2(c.x + r, c.y - r), col, 1.4f);
    dl->AddLine(ImVec2(c.x + r, c.y - r), ImVec2(c.x + r, c.y - r * 0.1f), col, 1.4f);
    dl->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r * 0.6f, c.y + r), col, 1.3f);
    dl->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x - r, c.y - r * 0.5f), col, 1.3f);
}

void drawCopyIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col) {
    float r = s * 0.32f;
    dl->AddRect(ImVec2(c.x - r * 0.55f, c.y - r * 0.95f), ImVec2(c.x + r * 0.95f, c.y + r * 0.55f), col, 1.5f, 0, 1.2f);
    dl->AddRect(ImVec2(c.x - r * 0.95f, c.y - r * 0.45f), ImVec2(c.x + r * 0.45f, c.y + r * 0.95f), col, 1.5f, 0, 1.2f);
}

void drawRefreshIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col) {
    float r = s * 0.38f;
    dl->PathClear();
    dl->PathArcTo(c, r, 0.35f, 5.4f, 18);
    dl->PathStroke(col, 0, 1.4f);
    dl->AddTriangleFilled(
        ImVec2(c.x + r * 0.85f, c.y - r * 0.65f),
        ImVec2(c.x + r * 0.30f, c.y - r * 0.72f),
        ImVec2(c.x + r * 0.68f, c.y - r * 0.15f), col);
}

void drawCheckIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col) {
    float r = s * 0.40f;
    dl->AddLine(ImVec2(c.x - r, c.y + r * 0.05f), ImVec2(c.x - r * 0.25f, c.y + r * 0.75f), col, 1.8f);
    dl->AddLine(ImVec2(c.x - r * 0.25f, c.y + r * 0.75f), ImVec2(c.x + r, c.y - r * 0.65f), col, 1.8f);
}

void drawSparkleIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col) {
    float r = s * 0.45f;
    dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y + r), col, 1.4f);
    dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), col, 1.4f);
    dl->AddCircleFilled(c, r * 0.22f, col, 12);
}

bool flatToggle(const char* label, bool* v, const ThemePalette& pal) {
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    if (win->SkipItems) return false;

    ImGui::PushID(label);
    ImVec2 pos = ImGui::GetCursorScreenPos();
    float h = 21.0f;
    float w = 40.0f;
    ImVec2 textSize = ImGui::CalcTextSize(label, nullptr, true);
    float totalW = w + (textSize.x > 0 ? (10.0f + textSize.x) : 0.0f);
    ImRect bb(pos, ImVec2(pos.x + totalW, pos.y + std::max(h, textSize.y)));

    ImGui::ItemSize(bb);
    ImGuiID id = win->GetID("##toggle");
    if (!ImGui::ItemAdd(bb, id)) { ImGui::PopID(); return false; }

    bool hovered = false, held = false;
    bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);
    if (pressed) *v = !(*v);

    float t = animateFloat(id, *v ? 1.0f : 0.0f, 0.14f);
    float hAnim = animateFloat(id ^ 0x517cc1b7u, hovered ? 1.0f : 0.0f, 0.12f);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImVec4 offCol = pal.panelElevated;
    ImVec4 onCol  = pal.isLight
        ? pal.accent
        : ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.28f);
    ImVec4 trackCol(
        offCol.x + (onCol.x - offCol.x) * t,
        offCol.y + (onCol.y - offCol.y) * t,
        offCol.z + (onCol.z - offCol.z) * t,
        offCol.w + (onCol.w - offCol.w) * t);

    float yOff = (bb.GetHeight() - h) * 0.5f;
    ImVec2 pMin(pos.x, pos.y + yOff);
    ImVec2 pMax(pos.x + w, pos.y + yOff + h);

    float glowAmt = std::max(t * 0.90f, hAnim * 0.38f) * pal.glowStrength;
    if (glowAmt > 0.02f) {
        drawSoftGlowRect(dl, pMin, pMax, h * 0.5f, pal.glow, glowAmt);
    }

    dl->AddRectFilled(pMin, pMax, ImGui::ColorConvertFloat4ToU32(trackCol), h * 0.5f);
    ImVec4 borderCol = *v ? pal.accent : ImVec4(pal.border.x + 0.08f * hAnim, pal.border.y + 0.08f * hAnim, pal.border.z + 0.08f * hAnim, 1.0f);
    dl->AddRect(pMin, pMax, ImGui::ColorConvertFloat4ToU32(borderCol), h * 0.5f, 0, 1.0f);

    float knobR = 7.2f;
    float knobX = pMin.x + 10.5f + t * (w - 21.0f);
    float knobY = (pMin.y + pMax.y) * 0.5f;
    if (t > 0.05f && pal.glowStrength > 0.01f) {
        drawSoftGlowCircle(dl, ImVec2(knobX, knobY), knobR, pal.glow, t * 0.85f * pal.glowStrength);
    }
    ImVec4 knobCol = *v ? (pal.isLight ? ImVec4(1, 1, 1, 1) : pal.glow) : pal.textSecondary;
    dl->AddCircleFilled(ImVec2(knobX, knobY), knobR, ImGui::ColorConvertFloat4ToU32(knobCol), 20);

    if (textSize.x > 0) {
        float ty = pos.y + (bb.GetHeight() - textSize.y) * 0.5f;
        dl->AddText(ImVec2(pos.x + w + 10.0f, ty), ImGui::ColorConvertFloat4ToU32(pal.textPrimary), label);
    }

    ImGui::PopID();
    return pressed;
}

template <typename T>
static bool drawCustomThinSlider(const char* label, T* v, T vMin, T vMax, const char* valStr, const ThemePalette& pal) {
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    if (win->SkipItems) return false;

    ImGui::PushID(label);
    float availW = std::max(180.0f, ImGui::GetContentRegionAvail().x);
    float rowH = 38.0f;
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImRect totalBb(pos, ImVec2(pos.x + availW, pos.y + rowH));
    ImGui::ItemSize(totalBb);
    ImGuiID id = win->GetID("##tslider");
    if (!ImGui::ItemAdd(totalBb, id)) { ImGui::PopID(); return false; }

    float trackY = pos.y + 27.0f;
    float trackX0 = pos.x + 2.0f;
    float trackX1 = pos.x + availW - 4.0f;
    float trackW = std::max(20.0f, trackX1 - trackX0);
    ImRect grabBb(ImVec2(trackX0 - 4.0f, trackY - 10.0f), ImVec2(trackX1 + 4.0f, trackY + 10.0f));

    bool hovered = false, held = false;
    ImGui::ButtonBehavior(grabBb, id, &hovered, &held);

    bool changed = false;
    if (held) {
        float mx = ImGui::GetIO().MousePos.x;
        float t = std::clamp((mx - trackX0) / trackW, 0.0f, 1.0f);
        T nv = static_cast<T>(vMin + t * (vMax - vMin));
        if constexpr (std::is_integral_v<T>) {
            nv = static_cast<T>(std::round(static_cast<double>(vMin) + t * static_cast<double>(vMax - vMin)));
        }
        nv = std::clamp(nv, vMin, vMax);
        if (nv != *v) {
            *v = nv;
            changed = true;
        }
    }

    float norm = (vMax > vMin) ? std::clamp(static_cast<float>(*v - vMin) / static_cast<float>(vMax - vMin), 0.0f, 1.0f) : 0.0f;
    float hAnim = animateFloat(id ^ 0x9e3779b9u, (hovered || held) ? 1.0f : 0.0f, 0.12f);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    // Label left + value pill right
    dl->AddText(ImVec2(pos.x, pos.y + 2.0f), ImGui::ColorConvertFloat4ToU32(pal.textPrimary), label);
    ImVec2 vs = ImGui::CalcTextSize(valStr);
    dl->AddText(ImVec2(pos.x + availW - vs.x - 2.0f, pos.y + 2.0f), ImGui::ColorConvertFloat4ToU32(pal.textSecondary), valStr);

    // Base thin track
    ImVec2 tMin(trackX0, trackY - 2.0f);
    ImVec2 tMax(trackX1, trackY + 2.0f);
    dl->AddRectFilled(tMin, tMax, ImGui::ColorConvertFloat4ToU32(pal.border), 2.0f);

    // Active filled track with soft white glow
    float thumbX = trackX0 + norm * trackW;
    if (norm > 0.005f) {
        if (pal.glowStrength > 0.01f) {
            drawSoftGlowLine(dl, ImVec2(trackX0, trackY), ImVec2(thumbX, trackY), 4.0f, pal.glow, (0.45f + 0.55f * hAnim) * pal.glowStrength);
        }
        dl->AddRectFilled(tMin, ImVec2(thumbX, trackY + 2.0f), ImGui::ColorConvertFloat4ToU32(pal.accent), 2.0f);
    }

    // Crisp circular thumb
    float thumbR = 5.5f + 1.5f * hAnim;
    if (pal.glowStrength > 0.01f) {
        drawSoftGlowCircle(dl, ImVec2(thumbX, trackY), thumbR, pal.glow, (0.55f + 0.65f * hAnim) * pal.glowStrength);
    }
    dl->AddCircleFilled(ImVec2(thumbX, trackY), thumbR, ImGui::ColorConvertFloat4ToU32(pal.glow), 20);
    dl->AddCircle(ImVec2(thumbX, trackY), thumbR, ImGui::ColorConvertFloat4ToU32(pal.bg), 20, 1.0f);

    ImGui::PopID();
    return changed;
}

bool thinSliderFloat(const char* label, float* v, float vMin, float vMax, const char* fmt, const ThemePalette& pal) {
    char buf[64]{};
    std::snprintf(buf, sizeof(buf), fmt ? fmt : "%.2f", *v);
    return drawCustomThinSlider<float>(label, v, vMin, vMax, buf, pal);
}

bool thinSliderInt(const char* label, int* v, int vMin, int vMax, const char* fmt, const ThemePalette& pal) {
    char buf[64]{};
    std::snprintf(buf, sizeof(buf), fmt ? fmt : "%d", *v);
    return drawCustomThinSlider<int>(label, v, vMin, vMax, buf, pal);
}

bool ghostButton(const char* label, const ImVec2& size, const ThemePalette& pal, bool active) {
    ImGui::PushID(label);
    ImGuiID id = ImGui::GetID("##gb");
    ImGui::PopID();
    float t = animateFloat(id, active ? 1.0f : 0.0f, 0.14f);
    ImVec4 bg = ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.03f + 0.13f * t);
    ImVec4 hov = ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.11f);
    ImVec4 act = ImVec4(pal.accent.x, pal.accent.y, pal.accent.z, 0.22f);
    ImGui::PushStyleColor(ImGuiCol_Button, bg);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hov);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, act);
    ImGui::PushStyleColor(ImGuiCol_Border, active ? pal.accent : pal.border);
    bool res = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);

    float hAnim = animateFloat(id ^ 0x9e3779b9u, (ImGui::IsItemHovered() || active) ? 1.0f : 0.0f, 0.14f);
    if (hAnim > 0.02f && pal.glowStrength > 0.01f) {
        ImVec2 mn = ImGui::GetItemRectMin();
        ImVec2 mx = ImGui::GetItemRectMax();
        drawSoftGlowRect(ImGui::GetWindowDrawList(), mn, mx, 6.0f, pal.glow, (active ? hAnim : hAnim * 0.65f) * pal.glowStrength);
    }
    return res;
}

bool primaryButton(const char* label, const ImVec2& size, const ThemePalette& pal) {
    ImVec4 bg  = pal.accent;
    ImVec4 hov = ImVec4(std::min(1.0f, bg.x + 0.05f), std::min(1.0f, bg.y + 0.05f), std::min(1.0f, bg.z + 0.05f), 1.0f);
    ImVec4 act = ImVec4(std::max(0.0f, bg.x - 0.08f), std::max(0.0f, bg.y - 0.08f), std::max(0.0f, bg.z - 0.08f), 1.0f);
    ImVec4 txt = pal.isLight ? ImVec4(1, 1, 1, 1) : ImVec4(0.04f, 0.04f, 0.06f, 1.0f);

    ImGui::PushID(label);
    ImGuiID id = ImGui::GetID("##pb");
    ImGui::PopID();

    ImGui::PushStyleColor(ImGuiCol_Button, bg);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hov);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, act);
    ImGui::PushStyleColor(ImGuiCol_Text, txt);
    ImGui::PushStyleColor(ImGuiCol_Border, bg);
    bool res = ImGui::Button(label, size);
    ImGui::PopStyleColor(5);

    float hAnim = animateFloat(id ^ 0x3c6ef372u, ImGui::IsItemHovered() ? 1.0f : 0.45f, 0.14f);
    if (pal.glowStrength > 0.01f) {
        drawSoftGlowRect(ImGui::GetWindowDrawList(), ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                         6.0f, pal.glow, hAnim * pal.glowStrength);
    }
    return res;
}

void statusPill(const char* text, ImVec4 dotColor, const ThemePalette& pal) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImVec2 ts = ImGui::CalcTextSize(text);
    float padX = 9.0f, padY = 4.0f;
    float w = ts.x + padX * 2.0f + 12.0f;
    float h = ts.y + padY * 2.0f;
    ImVec2 pMax(pos.x + w, pos.y + h);

    if (pal.glowStrength > 0.01f) {
        drawSoftGlowRect(dl, pos, pMax, h * 0.5f, dotColor, 0.40f * pal.glowStrength);
    }
    ImU32 bgCol = ImGui::ColorConvertFloat4ToU32(ImVec4(dotColor.x, dotColor.y, dotColor.z, 0.12f));
    ImU32 bdCol = ImGui::ColorConvertFloat4ToU32(ImVec4(dotColor.x, dotColor.y, dotColor.z, 0.45f));
    dl->AddRectFilled(pos, pMax, bgCol, h * 0.5f);
    dl->AddRect(pos, pMax, bdCol, h * 0.5f, 0, 1.0f);

    ImVec2 dotC(pos.x + padX + 2.5f, pos.y + h * 0.5f);
    dl->AddCircleFilled(dotC, 3.0f, ImGui::ColorConvertFloat4ToU32(dotColor), 12);
        dl->AddText(ImVec2(pos.x + padX + 11.0f, pos.y + padY), ImGui::ColorConvertFloat4ToU32(dotColor), text);
    ImGui::Dummy(ImVec2(w, h));
}

void cardBegin(const char* id, const ThemePalette& pal, float height) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.panelElevated);
    ImGui::PushStyleColor(ImGuiCol_Border, pal.border);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 9.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14, 12));
    ImGuiChildFlags cFlags = ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding;
    if (height == 0.0f) cFlags |= ImGuiChildFlags_AutoResizeY;
    ImGui::BeginChild(id, ImVec2(0, height), cFlags, ImGuiWindowFlags_None);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    float ww = ImGui::GetWindowWidth();
    if (!pal.isLight) {
        dl->AddLine(ImVec2(wp.x + 12.0f, wp.y + 0.5f), ImVec2(wp.x + ww - 12.0f, wp.y + 0.5f),
                    IM_COL32(255, 255, 255, static_cast<int>(28 * std::max(0.4f, pal.glowStrength))), 1.0f);
    }
}

void cardEnd() {
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
    ImGui::Spacing();
}

void hairlineSeparator(const ThemePalette& pal) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    ImGui::GetWindowDrawList()->AddLine(p, ImVec2(p.x + w, p.y), ImGui::ColorConvertFloat4ToU32(pal.border), 1.0f);
    ImGui::Dummy(ImVec2(0, 6));
}

void sectionHeader(const char* title, const ThemePalette& pal) {
    ImGui::Spacing();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 dotC(p.x + 3.0f, p.y + ImGui::GetTextLineHeight() * 0.5f);
    if (pal.glowStrength > 0.01f) {
        drawSoftGlowCircle(dl, dotC, 2.5f, pal.glow, 0.8f * pal.glowStrength);
    }
    dl->AddCircleFilled(dotC, 2.5f, ImGui::ColorConvertFloat4ToU32(pal.isChristmas ? pal.holidayRed : pal.accent), 10);
    ImGui::SetCursorScreenPos(ImVec2(p.x + 12.0f, p.y));
    ImGui::PushStyleColor(ImGuiCol_Text, pal.textSecondary);
    ImGui::TextUnformatted(title);
    ImGui::PopStyleColor();
    hairlineSeparator(pal);
}

} // namespace lca::ui
