#include "ui/StartupFlow.hpp"
#include "core/Defaults.hpp"
#include <algorithm>
#include <cmath>

namespace lca::ui {

StartupFlow::StartupFlow() = default;

void StartupFlow::setFontPointers(ImFont* uiFont, ImFont* monoFont, ImFont* italicFont) {
    uiFont_ = uiFont;
    monoFont_ = monoFont;
    italicFont_ = italicFont;
}

void StartupFlow::advanceLoadingStep(float progress, const std::string& stepLabel) {
    loadProgress_ = std::clamp(progress, 0.0f, 1.0f);
    loadStepText_ = stepLabel;
}

void StartupFlow::finishLoading(bool skipGreeting) {
    loadProgress_ = 1.0f;
    loadingComplete_ = true;
    skipGreeting_ = skipGreeting;
    if (stage_ == StartupStage::Loading) {
        stage_ = skipGreeting_ ? StartupStage::Done : StartupStage::Greeting;
    }
}

void StartupFlow::render(const ImVec2& winSize, const ThemePalette& pal, AppConfig& cfg, float dt, const std::function<void()>& onConfigChanged) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 winPos = ImGui::GetWindowPos();
    ImVec2 center(winPos.x + winSize.x * 0.5f, winPos.y + winSize.y * 0.5f);

    if (stage_ == StartupStage::Splash) {
        splashTimer_ += std::clamp(dt, 0.0f, 0.05f);
        float dur = defaults::kSplashDurationSec;
        float alpha = 1.0f;
        if (splashTimer_ < 0.45f) alpha = splashTimer_ / 0.45f;
        else if (splashTimer_ > dur - 0.45f) alpha = std::max(0.0f, (dur - splashTimer_) / 0.45f);
        // Smooth ease-out curve
        alpha = 1.0f - (1.0f - std::clamp(alpha, 0.0f, 1.0f)) * (1.0f - std::clamp(alpha, 0.0f, 1.0f));

        ImU32 bgCol = ImGui::ColorConvertFloat4ToU32(pal.bg);
        ImU32 accCol = ImGui::ColorConvertFloat4ToU32(ImVec4(pal.glow.x, pal.glow.y, pal.glow.z, alpha));
        ImU32 txtCol = ImGui::ColorConvertFloat4ToU32(ImVec4(pal.textPrimary.x, pal.textPrimary.y, pal.textPrimary.z, alpha));

        ImVec2 logoC(center.x, center.y - 26.0f);
        drawSoftGlowCircle(dl, logoC, 34.0f, pal.glow, alpha * 0.85f);
        drawMoonLogo(dl, logoC, 30.0f, accCol, bgCol);

        const char* title = defaults::kAppName;
        ImVec2 ts = ImGui::CalcTextSize(title);
        dl->AddText(ImVec2(center.x - ts.x * 0.5f, center.y + 24.0f), txtCol, title);

        if (splashTimer_ >= dur) {
            stage_ = loadingComplete_
                ? (skipGreeting_ ? StartupStage::Done : StartupStage::Greeting)
                : StartupStage::Loading;
        }
        return;
    }

    if (stage_ == StartupStage::Loading) {
        ImU32 bgCol = ImGui::ColorConvertFloat4ToU32(pal.bg);
        ImU32 accCol = ImGui::ColorConvertFloat4ToU32(pal.glow);
        ImU32 txtCol = ImGui::ColorConvertFloat4ToU32(pal.textPrimary);
        ImU32 secCol = ImGui::ColorConvertFloat4ToU32(pal.textSecondary);
        ImU32 trkCol = ImGui::ColorConvertFloat4ToU32(pal.border);

        ImVec2 logoC(center.x, center.y - 54.0f);
        drawSoftGlowCircle(dl, logoC, 24.0f, pal.glow, 0.70f);
        drawMoonLogo(dl, logoC, 22.0f, accCol, bgCol);

        const char* heading = "Loading Lunar Chess Assist";
        ImVec2 hs = ImGui::CalcTextSize(heading);
        dl->AddText(ImVec2(center.x - hs.x * 0.5f, center.y - 14.0f), txtCol, heading);

        float barW = 300.0f;
        float barH = 3.0f;
        ImVec2 bMin(center.x - barW * 0.5f, center.y + 18.0f);
        ImVec2 bMax(center.x + barW * 0.5f, center.y + 18.0f + barH);
        dl->AddRectFilled(bMin, bMax, trkCol, 1.5f);
        ImVec2 fillMax(bMin.x + barW * loadProgress_, bMax.y);
        if (loadProgress_ > 0.01f) {
            drawSoftGlowLine(dl, ImVec2(bMin.x, bMin.y + 1.5f), ImVec2(fillMax.x, bMin.y + 1.5f), 3.0f, pal.glow, 0.9f);
            dl->AddRectFilled(bMin, fillMax, accCol, 1.5f);
        }

        ImVec2 ss = ImGui::CalcTextSize(loadStepText_.c_str());
        dl->AddText(ImVec2(center.x - ss.x * 0.5f, center.y + 32.0f), secCol, loadStepText_.c_str());
        return;
    }

    if (stage_ == StartupStage::Greeting) {
        float cardW = 400.0f;
        float cardH = 264.0f;
        ImVec2 cMin(center.x - cardW * 0.5f, center.y - cardH * 0.5f);
        ImVec2 cMax(center.x + cardW * 0.5f, center.y + cardH * 0.5f);

        drawSoftGlowRect(dl, cMin, cMax, 12.0f, pal.glow, 0.55f * pal.glowStrength);
        dl->AddRectFilled(cMin, cMax, ImGui::ColorConvertFloat4ToU32(pal.panelElevated), 12.0f);
        dl->AddRect(cMin, cMax, ImGui::ColorConvertFloat4ToU32(pal.border), 12.0f, 0, 1.0f);
        dl->AddLine(ImVec2(cMin.x + 16.0f, cMin.y + 0.5f), ImVec2(cMax.x - 16.0f, cMin.y + 0.5f),
                    IM_COL32(255, 255, 255, 42), 1.0f);

        ImVec2 logoC(center.x, cMin.y + 48.0f);
        drawSoftGlowCircle(dl, logoC, 22.0f, pal.glow, 0.75f * pal.glowStrength);
        drawMoonLogo(dl, logoC, 20.0f,
                     ImGui::ColorConvertFloat4ToU32(pal.accent),
                     ImGui::ColorConvertFloat4ToU32(pal.panelElevated));

        ImGui::SetCursorScreenPos(ImVec2(cMin.x + 24.0f, cMin.y + 84.0f));
        ImGui::BeginGroup();

        auto centerText = [&](const char* txt, ImVec4 col, ImFont* font = nullptr) {
            if (font) ImGui::PushFont(font);
            ImVec2 ts = ImGui::CalcTextSize(txt);
            ImGui::SetCursorPosX((winSize.x - ts.x) * 0.5f);
            ImGui::PushStyleColor(ImGuiCol_Text, col);
            ImGui::TextUnformatted(txt);
            ImGui::PopStyleColor();
            if (font) ImGui::PopFont();
        };

        centerText(defaults::kAppName, pal.textPrimary);
        centerText("Made By Sutanu", pal.textSecondary);
        ImGui::Spacing();
        centerText(defaults::kTagline, pal.glow, italicFont_);

        ImGui::Spacing();
        ImGui::Spacing();

        ImGui::SetCursorPosX((winSize.x - 170.0f) * 0.5f);
        if (flatToggle("Don't show again", &cfg.dontShowGreetingAgain, pal)) {
            if (onConfigChanged) onConfigChanged();
        }

        ImGui::Spacing();
        ImGui::SetCursorPosX((winSize.x - 148.0f) * 0.5f);
        if (primaryButton("Continue", ImVec2(148, 32), pal) ||
            ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)) {
            stage_ = StartupStage::Done;
        }

        ImGui::EndGroup();
    }
}

} // namespace lca::ui
