#pragma once

#include "ui/Theme.hpp"
#include "config/Config.hpp"
#include <string>
#include <functional>

namespace lca::ui {

enum class StartupStage {
    Splash = 0,
    Loading,
    Greeting,
    Done
};

class StartupFlow {
public:
    StartupFlow();

    void setFontPointers(ImFont* uiFont, ImFont* monoFont, ImFont* italicFont);
    void advanceLoadingStep(float progress, const std::string& stepLabel);
    void finishLoading(bool skipGreeting);

    StartupStage stage() const { return stage_; }
    void render(const ImVec2& winSize, const ThemePalette& pal, AppConfig& cfg, float dt, const std::function<void()>& onConfigChanged);

private:
    StartupStage stage_ = StartupStage::Splash;
    float splashTimer_ = 0.0f;
    float loadProgress_ = 0.0f;
    std::string loadStepText_ = "Initializing D3D11...";
    bool loadingComplete_ = false;
    bool skipGreeting_ = false;

    ImFont* uiFont_ = nullptr;
    ImFont* monoFont_ = nullptr;
    ImFont* italicFont_ = nullptr;
};

} // namespace lca::ui
