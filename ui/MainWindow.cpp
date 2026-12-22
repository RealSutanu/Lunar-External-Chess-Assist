#include "ui/MainWindow.hpp"
#include "core/Defaults.hpp"
#include "core/Logger.hpp"

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <sstream>
#include <iomanip>

namespace fs = std::filesystem;

namespace lca::ui {

static std::string browseFileDialog(const char* filter) {
    char path[MAX_PATH] = {};
    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameA(&ofn)) return std::string(path);
    return "";
}

static void openUrl(const char* url) {
    ShellExecuteA(nullptr, "open", url, nullptr, nullptr, SW_SHOWNORMAL);
}

static void copyTextToClipboard(const char* text) {
    if (!text || !OpenClipboard(nullptr)) return;
    EmptyClipboard();
    size_t len = std::strlen(text) + 1;
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, len);
    if (hg) {
        void* dst = GlobalLock(hg);
        if (dst) {
            std::memcpy(dst, text, len);
            GlobalUnlock(hg);
            SetClipboardData(CF_TEXT, hg);
        }
    }
    CloseClipboard();
}

static void applyHumanPreset(AutoplayConfig& h, int preset) {
    h.preset = preset;
    if (preset == 1) { // Bullet
        h.minDelayMs = 80;  h.maxDelayMs = 310;
        h.complexityScaling = true; h.thinkPauseChance = 0.05f; h.thinkPauseExtraMs = 420;
        h.openingFastMoves = 8; h.openingSpeedMult = 0.60f; h.hoverSettleMs = 20.0f;
        h.mouseSpeed = 1.65f; h.curveFactor = 0.16f; h.jitterPx = 1.8f; h.overshootChance = 0.08f;
        h.clickHoldMinMs = 30; h.clickHoldMaxMs = 68;
        h.mixedDragMode = true; h.dragChance = 0.55f;
        h.randomizeTopN = 2; h.maxCpLoss = 25; h.softmaxSelection = true;
    } else if (preset == 2) { // Blitz
        h.minDelayMs = 240; h.maxDelayMs = 1100;
        h.complexityScaling = true; h.thinkPauseChance = 0.14f; h.thinkPauseExtraMs = 1350;
        h.openingFastMoves = 6; h.openingSpeedMult = 0.65f; h.hoverSettleMs = 45.0f;
        h.mouseSpeed = 1.05f; h.curveFactor = 0.25f; h.jitterPx = 2.4f; h.overshootChance = 0.14f;
        h.clickHoldMinMs = 48; h.clickHoldMaxMs = 115;
        h.mixedDragMode = true; h.dragChance = 0.35f;
        h.randomizeTopN = 2; h.maxCpLoss = 30; h.softmaxSelection = true;
    } else if (preset == 3) { // Rapid
        h.minDelayMs = 850; h.maxDelayMs = 3400;
        h.complexityScaling = true; h.thinkPauseChance = 0.22f; h.thinkPauseExtraMs = 2800;
        h.openingFastMoves = 5; h.openingSpeedMult = 0.55f; h.hoverSettleMs = 65.0f;
        h.mouseSpeed = 0.85f; h.curveFactor = 0.30f; h.jitterPx = 2.6f; h.overshootChance = 0.18f;
        h.clickHoldMinMs = 60; h.clickHoldMaxMs = 135;
        h.mixedDragMode = true; h.dragChance = 0.25f;
        h.randomizeTopN = 2; h.maxCpLoss = 22; h.softmaxSelection = true;
    } else if (preset == 4) { // Human Casual
        h.minDelayMs = 450; h.maxDelayMs = 2200;
        h.complexityScaling = true; h.thinkPauseChance = 0.20f; h.thinkPauseExtraMs = 2000;
        h.openingFastMoves = 4; h.openingSpeedMult = 0.72f; h.hoverSettleMs = 55.0f;
        h.mouseSpeed = 0.92f; h.curveFactor = 0.32f; h.jitterPx = 3.0f; h.overshootChance = 0.20f;
        h.clickHoldMinMs = 55; h.clickHoldMaxMs = 128;
        h.mixedDragMode = true; h.dragChance = 0.30f;
        h.randomizeTopN = 3; h.maxCpLoss = 65; h.softmaxSelection = true;
        h.casualInaccuracyChance = 0.10f;
    }
}

void MainWindow::setFonts(ImFont* bahnFont, ImFont* segoeFont, ImFont* monoFont, ImFont* italicFont, ImFont* titleFont) {
    bahnFont_ = bahnFont;
    segoeFont_ = segoeFont;
    monoFont_ = monoFont;
    italicFont_ = italicFont;
    titleFont_ = titleFont;
}

void MainWindow::setCallbacks(
    std::function<void()> onLockChanged,
    std::function<void()> onStreamerChanged,
    std::function<void()> onVisualChanged,
    std::function<void()> onStartRegionSelect,
    std::function<void(const CapturedFrame&)> onPreviewUpdated,
    std::function<void()> onMinimize,
    std::function<void()> onClose) {
    onLockChanged_ = std::move(onLockChanged);
    onStreamerChanged_ = std::move(onStreamerChanged);
    onVisualChanged_ = std::move(onVisualChanged);
    onStartRegionSelect_ = std::move(onStartRegionSelect);
    onPreviewUpdated_ = std::move(onPreviewUpdated);
    onMinimize_ = std::move(onMinimize);
    onClose_ = std::move(onClose);
}

void MainWindow::showToast(const std::string& msg, bool isError) {
    toastText_ = msg;
    toastTimer_ = 3.2f;
    toastIsError_ = isError;
}

void MainWindow::exportBridgeZip() {
    std::error_code ec;
    fs::path bridgeDir = fs::current_path(ec) / "LCA BRIDGE";
    if (!fs::exists(bridgeDir, ec)) {
        showToast("LCA BRIDGE folder not found next to .exe", true);
        return;
    }
    fs::path outZip = fs::current_path(ec) / "LCA-Bridge-Extension.zip";
    if (fs::exists(outZip, ec)) fs::remove(outZip, ec);

    // Use built-in Windows tar.exe to create a clean standard zip (no PowerShell popup)
    std::string cmd = "tar.exe -a -cf \"" + outZip.string() + "\" -C \"" + fs::current_path(ec).string() + "\" \"LCA BRIDGE\"";
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 8000);
        DWORD exitCode = 1;
        GetExitCodeProcess(pi.hProcess, &exitCode);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        if (exitCode == 0 && fs::exists(outZip, ec)) {
            showToast("Exported LCA-Bridge-Extension.zip!");
            ShellExecuteA(nullptr, "open", "explorer.exe", ("/select,\"" + outZip.string() + "\"").c_str(), nullptr, SW_SHOWNORMAL);
            return;
        }
    }
    showToast("Failed to create zip archive — opening folder instead", true);
    openBridgeFolder();
}

void MainWindow::openBridgeFolder() {
    std::error_code ec;
    fs::path bridgeDir = fs::current_path(ec) / "LCA BRIDGE";
    if (!fs::exists(bridgeDir, ec)) {
        showToast("LCA BRIDGE folder not found", true);
        return;
    }
    ShellExecuteA(nullptr, "open", bridgeDir.string().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    showToast("Opened LCA BRIDGE folder");
}

void MainWindow::render(
    AppConfig& cfg,
    AppRuntimeState& state,
    ScreenCapture& capture,
    BoardRecognizer& recognizer,
    EngineManager& engines,
    AutoplayController& autoplay,
    FenBridgeServer& bridge,
    const ThemePalette& pal) {

    ImVec2 winSz = ImGui::GetWindowSize();
    renderTitleBar(cfg, state, autoplay, pal);
    hairlineSeparator(pal);

    ImVec2 avail = ImGui::GetContentRegionAvail();
    float railW = 80.0f;

    ImGui::PushStyleColor(ImGuiCol_ChildBg, pal.panel);
    ImGui::BeginChild("##NavRail", ImVec2(railW, avail.y), true, ImGuiWindowFlags_NoScrollbar);
    renderNavRail(pal);
    ImGui::EndChild();
    ImGui::PopStyleColor();

    ImGui::SameLine(0, 12);

    if (activeTab_ != prevTab_) {
        prevTab_ = activeTab_;
        tabAnim_ = 0.0f;
    }
    tabAnim_ = std::min(1.0f, tabAnim_ + std::clamp(ImGui::GetIO().DeltaTime, 0.001f, 0.05f) / 0.16f);
    float ease = 1.0f - (1.0f - tabAnim_) * (1.0f - tabAnim_) * (1.0f - tabAnim_);

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::clamp(0.28f + 0.72f * ease, 0.0f, 1.0f));
    ImGui::BeginChild("##TabContent", ImVec2(avail.x - railW - 12.0f, avail.y), true);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (1.0f - ease) * 9.0f);
    switch (activeTab_) {
        case AppTab::Board:    renderBoardTab(cfg, state, capture, recognizer, engines, bridge, pal); break;
        case AppTab::Engine:   renderEngineTab(cfg, state, engines, autoplay, pal); break;
        case AppTab::Visual:   renderVisualTab(cfg, state, pal); break;
        case AppTab::Analysis: renderAnalysisTab(cfg, state, engines, pal); break;
        case AppTab::Config:   renderConfigTab(cfg, state, pal); break;
        case AppTab::About:    renderAboutTab(engines, pal); break;
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    renderToast(winSz, pal, ImGui::GetIO().DeltaTime);
}

void MainWindow::renderToast(const ImVec2& winSize, const ThemePalette& pal, float dt) {
    if (toastTimer_ <= 0.0f || toastText_.empty()) return;
    toastTimer_ -= std::clamp(dt, 0.0f, 0.05f);
    float alpha = std::clamp(toastTimer_ < 0.35f ? (toastTimer_ / 0.35f) : 1.0f, 0.0f, 1.0f);

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 ts = ImGui::CalcTextSize(toastText_.c_str());
    float padX = 16.0f, padY = 9.0f;
    float w = ts.x + padX * 2.0f + 16.0f;
    float h = ts.y + padY * 2.0f;
    float slide = (1.0f - alpha) * 10.0f;
    ImVec2 bMin(winSize.x - w - 22.0f, winSize.y - h - 18.0f + slide);
    ImVec2 bMax(bMin.x + w, bMin.y + h);

    ImVec4 accentCol = toastIsError_ ? pal.danger : pal.glow;
    if (pal.glowStrength > 0.01f) {
        drawSoftGlowRect(dl, bMin, bMax, 8.0f, accentCol, alpha * 0.70f * pal.glowStrength);
    }
    dl->AddRectFilled(bMin, bMax, ImGui::ColorConvertFloat4ToU32(ImVec4(pal.panelElevated.x, pal.panelElevated.y, pal.panelElevated.z, 0.96f * alpha)), 8.0f);
    dl->AddRect(bMin, bMax, ImGui::ColorConvertFloat4ToU32(ImVec4(accentCol.x, accentCol.y, accentCol.z, 0.55f * alpha)), 8.0f, 0, 1.0f);

    ImVec2 ic(bMin.x + padX, bMin.y + h * 0.5f);
    if (!toastIsError_) drawCheckIcon(dl, ic, 11.0f, ImGui::ColorConvertFloat4ToU32(ImVec4(pal.success.x, pal.success.y, pal.success.z, alpha)));
    else dl->AddCircleFilled(ic, 3.5f, ImGui::ColorConvertFloat4ToU32(ImVec4(pal.danger.x, pal.danger.y, pal.danger.z, alpha)));
    dl->AddText(ImVec2(bMin.x + padX + 14.0f, bMin.y + padY), ImGui::ColorConvertFloat4ToU32(ImVec4(pal.textPrimary.x, pal.textPrimary.y, pal.textPrimary.z, alpha)), toastText_.c_str());
}

void MainWindow::renderTitleBar(AppConfig& cfg, AppRuntimeState& state, AutoplayController& autoplay, const ThemePalette& pal) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    float barH = 38.0f;
    auto& vis = cfg.activeProfile().visual;

    // Glowing moon logo
    ImVec2 logoC(pos.x + 15.0f, pos.y + barH * 0.5f);
    float pulse = 0.68f + 0.32f * std::sin(static_cast<float>(ImGui::GetTime()) * 1.9f);
    if (pal.glowStrength > 0.01f) {
        drawSoftGlowCircle(dl, logoC, 11.0f, pal.glow, pulse * 0.90f * pal.glowStrength);
    }
    drawMoonLogo(dl, logoC, 9.5f,
                 ImGui::ColorConvertFloat4ToU32(pal.accent),
                 ImGui::ColorConvertFloat4ToU32(pal.bg));

    ImGui::SetCursorScreenPos(ImVec2(pos.x + 34.0f, pos.y + 9.0f));
    ImGui::TextUnformatted(defaults::kAppName);
    if (pal.isChristmas) {
        ImGui::SameLine(0, 8);
        ImGui::TextColored(pal.holidayRed, "WINTER");
    }

    // Compact glowing status pills
    ImGui::SameLine(0, 14);
    ImGui::SetCursorPosY(pos.y - ImGui::GetWindowPos().y + 7.0f);
    if (state.analysisActive) {
        statusPill("LIVE", pal.success, pal);
        ImGui::SameLine(0, 8);
    }
    if (autoplay.isEnabled()) {
        statusPill("AUTOPLAY", pal.warning, pal);
        ImGui::SameLine(0, 8);
    }
    if (state.streamerMode) {
        statusPill("STREAMER", pal.glow, pal);
    }

    // Right-side title bar icon buttons: Snow, Streamer, Lock, Minimize, Close
    float btnW = 30.0f;
    float rightX = pos.x + w - (btnW * 5 + 24.0f);
    ImGui::SetCursorScreenPos(ImVec2(rightX, pos.y + 6.0f));

    if (ghostButton("##SnowBtn", ImVec2(btnW, 25), pal, vis.snowflakeEffect)) {
        vis.snowflakeEffect = !vis.snowflakeEffect;
        if (onVisualChanged_) onVisualChanged_();
    }
    {
        ImVec2 rMin = ImGui::GetItemRectMin(), rMax = ImGui::GetItemRectMax();
        drawSnowflakeIcon(dl, ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f), 13.0f,
                          ImGui::ColorConvertFloat4ToU32(vis.snowflakeEffect ? pal.glow : pal.textSecondary));
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Toggle Snowflakes");
    }

    ImGui::SameLine(0, 4);
    if (ghostButton("##StreamerBtn", ImVec2(btnW, 25), pal, state.streamerMode)) {
        state.streamerMode = !state.streamerMode;
        if (onStreamerChanged_) onStreamerChanged_();
    }
    {
        ImVec2 rMin = ImGui::GetItemRectMin(), rMax = ImGui::GetItemRectMax();
        drawEyeIcon(dl, ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f), 14.0f, state.streamerMode,
                    ImGui::ColorConvertFloat4ToU32(state.streamerMode ? pal.glow : pal.textSecondary));
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Streamer Mode (Hide from OBS / Capture)");
    }

    ImGui::SameLine(0, 4);
    if (ghostButton("##LockBtn", ImVec2(btnW, 25), pal, state.locked)) {
        state.locked = !state.locked;
        if (onLockChanged_) onLockChanged_();
    }
    {
        ImVec2 rMin = ImGui::GetItemRectMin(), rMax = ImGui::GetItemRectMax();
        drawLockIcon(dl, ImVec2((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f), 13.0f, state.locked,
                     ImGui::ColorConvertFloat4ToU32(state.locked ? pal.glow : pal.textSecondary));
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Lock Window (Click-Through)");
    }

    ImGui::SameLine(0, 4);
    if (ghostButton("_##min", ImVec2(btnW, 25), pal)) {
        if (onMinimize_) onMinimize_();
    }
    ImGui::SameLine(0, 4);
    if (ghostButton("X##cls", ImVec2(btnW, 25), pal)) {
        if (onClose_) onClose_();
    }

    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + barH));
}

void MainWindow::renderNavRail(const ThemePalette& pal) {
    static constexpr const char* kTabNames[6] = {"Board", "Engine", "Visual", "Analysis", "Config", "About"};
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x;

    for (int i = 0; i < 6; ++i) {
        AppTab t = static_cast<AppTab>(i);
        bool selected = (activeTab_ == t);
        ImGui::PushID(i);
        if (ghostButton("##tab", ImVec2(w, 60), pal, selected)) {
            activeTab_ = t;
        }
        ImVec2 mn = ImGui::GetItemRectMin(), mx = ImGui::GetItemRectMax();
        float anim = animateFloat(ImGui::GetID("##tabAnim"), selected ? 1.0f : (ImGui::IsItemHovered() ? 0.48f : 0.0f), 0.14f);
        if (anim > 0.05f) {
            float halfH = 16.0f * anim;
            float midY = (mn.y + mx.y) * 0.5f;
            ImVec2 barMin(mn.x, midY - halfH);
            ImVec2 barMax(mn.x + 3.0f, midY + halfH);
            ImVec4 barCol = pal.isChristmas ? pal.holidayRed : pal.glow;
            dl->AddRectFilled(barMin, barMax,
                              ImGui::ColorConvertFloat4ToU32(ImVec4(barCol.x, barCol.y, barCol.z, anim)), 2.0f);
            if (pal.glowStrength > 0.01f) {
                drawSoftGlowRect(dl, barMin, barMax, 2.0f, barCol, anim * pal.glowStrength);
            }
        }
        ImVec2 iconC((mn.x + mx.x) * 0.5f, mn.y + 22.0f);
        ImVec4 cVec(
            pal.textSecondary.x + (pal.textPrimary.x - pal.textSecondary.x) * anim,
            pal.textSecondary.y + (pal.textPrimary.y - pal.textSecondary.y) * anim,
            pal.textSecondary.z + (pal.textPrimary.z - pal.textSecondary.z) * anim,
            1.0f);
        ImU32 col = ImGui::ColorConvertFloat4ToU32(cVec);
        drawTabIcon(dl, t, iconC, 19.0f, col);

        ImVec2 ts = ImGui::CalcTextSize(kTabNames[i]);
        dl->AddText(ImVec2((mn.x + mx.x - ts.x) * 0.5f, mn.y + 39.0f), col, kTabNames[i]);
        ImGui::PopID();
    }
}

void MainWindow::renderBoardTab(
    AppConfig& cfg,
    AppRuntimeState& state,
    ScreenCapture& capture,
    BoardRecognizer& recognizer,
    EngineManager& engines,
    FenBridgeServer& bridge,
    const ThemePalette& pal) {

    auto& prof = cfg.activeProfile();
    if (prof.boardProfiles.empty()) prof.boardProfiles.push_back(BoardProfile{});
    prof.activeBoardProfileIdx = std::clamp(prof.activeBoardProfileIdx, 0, static_cast<int>(prof.boardProfiles.size()) - 1);
    auto& bp = prof.boardProfiles[prof.activeBoardProfileIdx];

    sectionHeader("INPUT SOURCE & LIVE SYNC", pal);
    cardBegin("##InputCard", pal);

    const char* inputModes[] = {
        "Screen Scan (Capture + Piece Reader)",
        "LCA Bridge (Browser Extension - Recommended)",
        "Clipboard Live (Auto-read copied FEN)",
        "Manual FEN"
    };
    if (ImGui::Combo("Input Source", &prof.inputMode, inputModes, 4)) {
        if (prof.inputMode != 0 && state.captureActive) {
            state.captureActive = false;
            capture.setEnabled(false);
        }
    }

    if (prof.inputMode == 1) {
        bool connected = bridge.hasRecentClient(6000);
        if (connected) {
            statusPill(("CONNECTED  •  " + bridge.lastSite()).c_str(), pal.success, pal);
        } else {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "LISTENING ON 127.0.0.1:%d", bridge.port());
            statusPill(buf, pal.warning, pal);
        }
        ImGui::SameLine(0, 14);
        ImGui::TextDisabled("Rect: %d, %d  (%dx%d)", bp.region.x, bp.region.y, bp.region.w, bp.region.h);
        ImGui::Spacing();

        if (primaryButton("  Export LCA Bridge (.zip)", ImVec2(220, 30), pal)) {
            exportBridgeZip();
        }
        {
            ImVec2 rMin = ImGui::GetItemRectMin(), rMax = ImGui::GetItemRectMax();
            ImU32 ic = ImGui::ColorConvertFloat4ToU32(pal.isLight ? ImVec4(1, 1, 1, 1) : ImVec4(0.05f, 0.05f, 0.07f, 1.0f));
            drawDownloadIcon(ImGui::GetWindowDrawList(), ImVec2(rMin.x + 16.0f, (rMin.y + rMax.y) * 0.5f), 13.0f, ic);
        }
        ImGui::SameLine(0, 10);
        if (ghostButton("   Open Bridge Folder", ImVec2(190, 30), pal)) {
            openBridgeFolder();
        }
        {
            ImVec2 rMin = ImGui::GetItemRectMin(), rMax = ImGui::GetItemRectMax();
            drawFolderIcon(ImGui::GetWindowDrawList(), ImVec2(rMin.x + 16.0f, (rMin.y + rMax.y) * 0.5f), 13.0f,
                           ImGui::ColorConvertFloat4ToU32(pal.textPrimary));
        }
        ImGui::TextDisabled("Install unpacked in Chrome/Edge (chrome://extensions -> Developer mode -> Load unpacked).");
    } else if (prof.inputMode == 0) {
        if (flatToggle("Enable Live Screen Capture", &state.captureActive, pal)) {
            capture.setEnabled(state.captureActive);
            showToast(state.captureActive ? "Screen capture active" : "Screen capture paused");
        }
        ImGui::Spacing();
        if (primaryButton("Auto-Detect Board", ImVec2(180, 30), pal)) {
            int sx = GetSystemMetrics(SM_XVIRTUALSCREEN);
            int sy = GetSystemMetrics(SM_YVIRTUALSCREEN);
            int sw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
            int sh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
            CapturedFrame full;
            if (capture.captureOnce({sx, sy, sw, sh}, full)) {
                RectI detected{};
                if (BoardRecognizer::autoDetectBoardRegion(full, {sx, sy, sw, sh}, detected)) {
                    bp.region = detected;
                    bp.sizePreset = 3;
                    capture.setRegion(bp.region);
                    CapturedFrame crop;
                    if (capture.captureOnce(bp.region, crop) && onPreviewUpdated_) onPreviewUpdated_(crop);
                    statusBanner_ = "Detected board at " + std::to_string(detected.x) + "," + std::to_string(detected.y) +
                                    " (" + std::to_string(detected.w) + "x" + std::to_string(detected.h) + ")";
                    showToast("Board auto-detected!");
                } else {
                    statusBanner_ = "No chessboard found on screen — try Select Board Region.";
                    showToast("No board detected", true);
                }
            } else {
                statusBanner_ = "Screen capture failed during auto-detect.";
                showToast("Screen capture failed", true);
            }
        }
        ImGui::SameLine(0, 8);
        if (ghostButton("Select Region (Drag)", ImVec2(170, 30), pal, state.selectingRegion)) {
            if (onStartRegionSelect_) onStartRegionSelect_();
        }
        ImGui::SameLine(0, 8);
        if (ghostButton("Scan Now", ImVec2(100, 30), pal)) {
            CapturedFrame cf;
            if (capture.captureOnce(bp.region, cf)) {
                if (onPreviewUpdated_) onPreviewUpdated_(cf);
                auto rec = recognizer.recognize(cf, bp.autoDetectOrientation, bp.manualFlipped,
                                                bp.autoInferSideToMove, bp.manualSideToMove == 0 ? Side::White : Side::Black,
                                                &state.currentBoard);
                state.lastRecognition = rec;
                statusBanner_ = rec.statusNote;
                if (rec.valid && rec.hasBothKings) {
                    state.currentBoard = rec.board;
                    state.lastPosReport = Analyzer::analyzePosition(rec.board, prof.analysis);
                    showToast("Scanned " + std::to_string(rec.pieceCount) + " pieces!");
                    if (state.analysisActive && !prof.primaryEngineId.empty()) {
                        const auto* secCfg = (prof.comparisonMode && !prof.secondaryEngineId.empty())
                            ? &prof.engineConfigs[prof.secondaryEngineId] : nullptr;
                        engines.analyzePosition(rec.fen, prof.primaryEngineId, prof.engineConfigs[prof.primaryEngineId],
                                                prof.comparisonMode, prof.secondaryEngineId, secCfg);
                    }
                } else {
                    showToast(rec.statusNote, true);
                }
            } else {
                showToast("Capture failed", true);
            }
        }
    }

    ImGui::Spacing();
    if (flatToggle("Show Board Border Outline on Screen", &prof.visual.showBoardBorder, pal)) {
        if (onVisualChanged_) onVisualChanged_();
    }
    cardEnd();

    sectionHeader("REGION, ORIENTATION & PROFILES", pal);
    cardBegin("##RegionCard", pal);

    if (ImGui::BeginCombo("Board Profile", bp.name.c_str())) {
        for (int i = 0; i < static_cast<int>(prof.boardProfiles.size()); ++i) {
            bool sel = (i == prof.activeBoardProfileIdx);
            if (ImGui::Selectable(prof.boardProfiles[i].name.c_str(), sel)) {
                prof.activeBoardProfileIdx = i;
                capture.setRegion(prof.boardProfiles[i].region);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(120);
    ImGui::InputText("##NewBP", newBoardProfileBuf_, sizeof(newBoardProfileBuf_));
    ImGui::SameLine();
    if (ghostButton("Add##bp", ImVec2(55, 26), pal)) {
        BoardProfile nb = bp;
        nb.name = newBoardProfileBuf_[0] ? newBoardProfileBuf_ : "Board";
        prof.boardProfiles.push_back(nb);
        prof.activeBoardProfileIdx = static_cast<int>(prof.boardProfiles.size()) - 1;
    }
    if (prof.boardProfiles.size() > 1) {
        ImGui::SameLine();
        if (ghostButton("Del##bp", ImVec2(50, 26), pal)) {
            prof.boardProfiles.erase(prof.boardProfiles.begin() + prof.activeBoardProfileIdx);
            prof.activeBoardProfileIdx = 0;
        }
    }

    const char* presets[] = {"Small (480x480)", "Medium (640x640)", "Large (800x800)", "Custom"};
    if (ImGui::Combo("Size Preset", &bp.sizePreset, presets, 4)) {
        if (bp.sizePreset == 0) { bp.region.w = 480; bp.region.h = 480; }
        else if (bp.sizePreset == 1) { bp.region.w = 640; bp.region.h = 640; }
        else if (bp.sizePreset == 2) { bp.region.w = 800; bp.region.h = 800; }
        capture.setRegion(bp.region);
    }

    int xywh[4] = {bp.region.x, bp.region.y, bp.region.w, bp.region.h};
    if (ImGui::InputInt4("X / Y / W / H", xywh)) {
        bp.region.x = xywh[0];
        bp.region.y = xywh[1];
        bp.region.w = std::max(64, xywh[2]);
        bp.region.h = std::max(64, xywh[3]);
        bp.sizePreset = 3;
        capture.setRegion(bp.region);
    }

    flatToggle("Auto-detect Orientation", &bp.autoDetectOrientation, pal);
    if (!bp.autoDetectOrientation) {
        ImGui::SameLine(0, 18);
        flatToggle("Flipped (Black at Bottom)", &bp.manualFlipped, pal);
    }
    flatToggle("Auto-infer Side to Move", &bp.autoInferSideToMove, pal);
    if (!bp.autoInferSideToMove) {
        ImGui::SameLine(0, 18);
        const char* sides[] = {"White to Move", "Black to Move"};
        ImGui::SetNextItemWidth(145);
        ImGui::Combo("##ManualSide", &bp.manualSideToMove, sides, 2);
    }
    cardEnd();

    sectionHeader("CAPTURE & CALIBRATION", pal);
    cardBegin("##CalibCard", pal);

    int backendIdx = static_cast<int>(prof.captureBackend);
    const char* backends[] = {"Windows Graphics Capture (Default)", "DXGI Desktop Duplication"};
    if (ImGui::Combo("Backend", &backendIdx, backends, 2)) {
        prof.captureBackend = static_cast<CaptureBackendType>(backendIdx);
        capture.setBackendType(prof.captureBackend);
    }

    if (thinSliderInt("Capture Rate", &prof.captureFps, 1, 30, "%d fps", pal)) {
        capture.setFps(prof.captureFps);
    }
    thinSliderInt("Change Debounce", &prof.debounceMs, 0, 1000, "%d ms", pal);

    auto sets = recognizer.listPieceSets("piece_sets");
    if (ImGui::BeginCombo("Piece Set Profile", bp.pieceSetName.c_str())) {
        for (const auto& s : sets) {
            if (ImGui::Selectable(s.c_str(), s == bp.pieceSetName)) {
                bp.pieceSetName = s;
                recognizer.loadPieceSet("piece_sets", s);
                showToast("Loaded piece set: " + s);
            }
        }
        ImGui::EndCombo();
    }

    ImGui::SetNextItemWidth(140);
    ImGui::InputText("##SetName", newPieceSetBuf_, sizeof(newPieceSetBuf_));
    ImGui::SameLine();
    ImGui::Checkbox("Black Bottom##cal", &calibBlackBottom_);
    ImGui::SameLine();
    if (ghostButton("Calibrate Start Pos", ImVec2(165, 26), pal)) {
        CapturedFrame cf;
        if (capture.captureOnce(bp.region, cf)) {
            if (onPreviewUpdated_) onPreviewUpdated_(cf);
            if (recognizer.calibrateFromStartingPosition(cf, calibBlackBottom_, newPieceSetBuf_)) {
                bp.pieceSetName = newPieceSetBuf_;
                recognizer.saveActivePieceSet("piece_sets");
                state.lastRecognition = recognizer.recognize(
                    cf, bp.autoDetectOrientation, bp.manualFlipped,
                    bp.autoInferSideToMove, bp.manualSideToMove == 0 ? Side::White : Side::Black, nullptr);
                if (state.lastRecognition.valid) {
                    state.currentBoard = state.lastRecognition.board;
                    state.lastPosReport = Analyzer::analyzePosition(state.currentBoard, prof.analysis);
                }
                statusBanner_ = "Calibrated & saved piece set '" + std::string(newPieceSetBuf_) + "'!";
                showToast("Calibrated piece set!");
            } else {
                statusBanner_ = "Calibration failed: invalid board region.";
                showToast("Calibration failed", true);
            }
        } else {
            statusBanner_ = "Capture failed for calibration.";
            showToast("Capture failed", true);
        }
    }
    if (!statusBanner_.empty()) {
        ImGui::TextColored(pal.textSecondary, "%s", statusBanner_.c_str());
    }

    if (boardPreviewSrv_) {
        ImGui::Spacing();
        ImVec2 pMin = ImGui::GetCursorScreenPos();
        float prevSz = 160.0f;
        ImGui::Image(reinterpret_cast<ImTextureID>(boardPreviewSrv_), ImVec2(prevSz, prevSz));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImU32 gridCol = IM_COL32(240, 240, 245, 95);
        for (int i = 0; i <= 8; ++i) {
            float off = (prevSz * i) / 8.0f;
            dl->AddLine(ImVec2(pMin.x + off, pMin.y), ImVec2(pMin.x + off, pMin.y + prevSz), gridCol, 1.0f);
            dl->AddLine(ImVec2(pMin.x, pMin.y + off), ImVec2(pMin.x + prevSz, pMin.y + off), gridCol, 1.0f);
        }
        dl->AddRect(pMin, ImVec2(pMin.x + prevSz, pMin.y + prevSz), ImGui::ColorConvertFloat4ToU32(pal.border), 4.0f, 0, 1.0f);
        ImGui::SameLine(0, 14);
        ImGui::BeginGroup();
        ImGui::TextUnformatted("Live Capture Preview");
        ImGui::TextColored(pal.textSecondary, "Status: %s",
                           state.lastRecognition.statusNote.empty() ? "Idle" : state.lastRecognition.statusNote.c_str());
        ImGui::TextColored(pal.textSecondary, "Calibrated: %s", recognizer.isCalibrated() ? "Yes" : "No (Heuristic)");
        ImGui::TextColored(pal.textSecondary, "Pieces: %d (W:%d / B:%d)",
                           state.lastRecognition.pieceCount, state.lastRecognition.whiteCount, state.lastRecognition.blackCount);
        ImGui::EndGroup();
    }
    cardEnd();

    sectionHeader("MANUAL FEN & DEBUG", pal);
    cardBegin("##FenCard", pal);
    static char fenBuf[256] = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    ImGui::InputText("FEN", fenBuf, sizeof(fenBuf));
    ImGui::SameLine();
    if (ghostButton("Set Position", ImVec2(115, 26), pal)) {
        BoardState b;
        if (b.setFromFen(fenBuf)) {
            state.currentBoard = b;
            state.lastPosReport = Analyzer::analyzePosition(b, prof.analysis);
            showToast("Position updated");
            if (state.analysisActive && !prof.primaryEngineId.empty()) {
                const auto* secCfg = (prof.comparisonMode && !prof.secondaryEngineId.empty())
                    ? &prof.engineConfigs[prof.secondaryEngineId] : nullptr;
                engines.analyzePosition(b.toFen(), prof.primaryEngineId, prof.engineConfigs[prof.primaryEngineId],
                                        prof.comparisonMode, prof.secondaryEngineId, secCfg);
            }
        } else {
            showToast("Invalid FEN string", true);
        }
    }

    if (ImGui::CollapsingHeader("Recognition Debug View")) {
        if (monoFont_) ImGui::PushFont(monoFont_);
        ImGui::Text("FEN: %s", state.currentBoard.toFen().c_str());
        if (state.lastRecognition.valid) {
            for (int r = 7; r >= 0; --r) {
                std::string rowStr;
                for (int f = 0; f < 8; ++f) {
                    char buf[16];
                    std::snprintf(buf, sizeof(buf), "%c:%.2f ",
                                  state.lastRecognition.board.at(f, r).toFenChar(),
                                  state.lastRecognition.confidence[r * 8 + f]);
                    rowStr += buf;
                }
                ImGui::TextUnformatted(rowStr.c_str());
            }
        }
        if (monoFont_) ImGui::PopFont();
    }
    cardEnd();
}

void MainWindow::renderEngineTab(
    AppConfig& cfg,
    AppRuntimeState& state,
    EngineManager& engines,
    AutoplayController& autoplay,
    const ThemePalette& pal) {

    auto& prof = cfg.activeProfile();

    sectionHeader("CONTROL CENTER", pal);
    cardBegin("##EngineCtrlCard", pal);
    if (flatToggle("Analysis Active", &state.analysisActive, pal)) {
        if (!state.analysisActive) {
            engines.stopSearch();
            showToast("Analysis stopped");
        } else {
            if (!prof.primaryEngineId.empty() && !engines.primaryClient().isRunning()) {
                engines.startPrimaryAsync(prof.primaryEngineId, prof.engineConfigs[prof.primaryEngineId]);
            }
            if (!prof.primaryEngineId.empty() && engines.primaryClient().isRunning()) {
                const auto* secCfg = (prof.comparisonMode && !prof.secondaryEngineId.empty())
                    ? &prof.engineConfigs[prof.secondaryEngineId] : nullptr;
                engines.analyzePosition(state.currentBoard.toFen(), prof.primaryEngineId,
                                        prof.engineConfigs[prof.primaryEngineId],
                                        prof.comparisonMode, prof.secondaryEngineId, secCfg);
            }
            showToast("Analysis enabled");
        }
    }
    ImGui::SameLine(0, 28);
    bool ap = autoplay.isEnabled();
    if (flatToggle("Autoplay (Any Key Stops)", &ap, pal)) {
        autoplay.setEnabled(ap);
        if (ap && onMinimize_) onMinimize_();
    }

    if (ImGui::CollapsingHeader("Humanization & Autoplay Settings")) {
        auto& h = prof.autoplay;
        const char* presets[] = {"Custom", "Bullet / Fast", "Blitz / Natural", "Rapid / Thoughtful", "Human Casual"};
        int prevPreset = h.preset;
        if (ImGui::Combo("Human Preset", &h.preset, presets, 5) && h.preset != 0 && h.preset != prevPreset) {
            applyHumanPreset(h, h.preset);
            showToast(std::string("Applied preset: ") + presets[h.preset]);
        }

        thinSliderInt("Min Reaction Delay", &h.minDelayMs, 40, 3000, "%d ms", pal);
        thinSliderInt("Max Reaction Delay", &h.maxDelayMs, 100, 6000, "%d ms", pal);
        flatToggle("Complexity Scaling (Think longer in sharp spots)", &h.complexityScaling, pal);
        thinSliderFloat("Double-Check Pause Chance", &h.thinkPauseChance, 0.0f, 0.5f, "%.2f", pal);
        thinSliderInt("Double-Check Extra Time", &h.thinkPauseExtraMs, 200, 5000, "%d ms", pal);
        thinSliderInt("Opening Fast Moves", &h.openingFastMoves, 0, 15, "%d moves", pal);
        thinSliderFloat("Opening Speed Mult", &h.openingSpeedMult, 0.35f, 1.0f, "%.2fx", pal);
        thinSliderFloat("Pre-Click Hover Settle", &h.hoverSettleMs, 0.0f, 180.0f, "%.0f ms", pal);

        hairlineSeparator(pal);
        thinSliderFloat("Mouse Speed (Fitts Law)", &h.mouseSpeed, 0.3f, 2.5f, "%.2fx", pal);
        thinSliderFloat("Wrist Arc Curve", &h.curveFactor, 0.0f, 0.6f, "%.2f", pal);
        thinSliderFloat("Micro-Jitter", &h.jitterPx, 0.0f, 7.0f, "%.1f px", pal);
        thinSliderFloat("Overshoot & Correction Chance", &h.overshootChance, 0.0f, 0.5f, "%.2f", pal);
        flatToggle("Mixed Drag & Click-Click", &h.mixedDragMode, pal);
        if (h.mixedDragMode) {
            thinSliderFloat("Drag Probability", &h.dragChance, 0.0f, 1.0f, "%.2f", pal);
        } else {
            flatToggle("Drag Pieces (off = Click-Click)", &h.dragPieces, pal);
        }

        hairlineSeparator(pal);
        thinSliderInt("Randomize Top-N Moves", &h.randomizeTopN, 1, 5, "%d", pal);
        thinSliderInt("Max Eval Loss", &h.maxCpLoss, 0, 150, "%d cp", pal);
        flatToggle("Softmax Eval-Weighted Picker", &h.softmaxSelection, pal);
        thinSliderFloat("Casual Inaccuracy Chance", &h.casualInaccuracyChance, 0.0f, 0.35f, "%.2f", pal);
    }
    cardEnd();

    sectionHeader("ENGINE SELECTION (/engines)", pal);
    cardBegin("##EngineSelCard", pal);

    const auto& list = engines.discoveredEngines();
    std::string curLabel = engines.displayNameFor(prof.primaryEngineId);
    if (ImGui::BeginCombo("Primary Engine", curLabel.c_str())) {
        for (const auto& de : list) {
            std::string label = de.displayName + "  [" + de.kind + "]";
            if (ImGui::Selectable(label.c_str(), de.id == prof.primaryEngineId)) {
                prof.primaryEngineId = de.id;
                prof.engineConfigs[de.id].engineId = de.id;
                engines.startPrimaryAsync(de.id, prof.engineConfigs[de.id]);
                showToast("Loading " + de.displayName + "...");
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ghostButton("Start##eng", ImVec2(60, 26), pal) && !prof.primaryEngineId.empty()) {
        engines.startPrimaryAsync(prof.primaryEngineId, prof.engineConfigs[prof.primaryEngineId]);
    }
    ImGui::SameLine();
    if (ghostButton("Stop##eng", ImVec2(55, 26), pal)) {
        engines.stopPrimary();
    }
    ImGui::SameLine();
    if (ghostButton("Rescan##eng", ImVec2(68, 26), pal)) {
        engines.scanEnginesFolder(engines.enginesDir());
        showToast("Found " + std::to_string(engines.discoveredEngines().size()) + " engines");
    }
    ImGui::SameLine();
    if (ghostButton("Import .exe", ImVec2(95, 26), pal)) {
        auto exePath = browseFileDialog("UCI Engine (*.exe)\0*.exe\0");
        if (!exePath.empty()) {
            std::string dst = engines.enginesDir() + "\\";
            auto sl = exePath.find_last_of("\\/");
            dst += (sl == std::string::npos) ? exePath : exePath.substr(sl + 1);
            CopyFileA(exePath.c_str(), dst.c_str(), FALSE);
            engines.scanEnginesFolder(engines.enginesDir());
            showToast("Imported engine");
        }
    }

    flatToggle("Engine Comparison Mode (Side-by-Side)", &prof.comparisonMode, pal);
    if (prof.comparisonMode) {
        std::string secLabel = engines.displayNameFor(prof.secondaryEngineId);
        if (ImGui::BeginCombo("Secondary Engine", secLabel.c_str())) {
            for (const auto& de : list) {
                std::string label = de.displayName + "  [" + de.kind + "]";
                if (ImGui::Selectable(label.c_str(), de.id == prof.secondaryEngineId)) {
                    prof.secondaryEngineId = de.id;
                    prof.engineConfigs[de.id].engineId = de.id;
                    engines.startSecondaryAsync(de.id, prof.engineConfigs[de.id]);
                }
            }
            ImGui::EndCombo();
        }
    }

    auto snap = engines.primarySnapshot();
    ImGui::Spacing();
    if (engines.isPrimaryStarting()) {
        statusPill("STARTING...", pal.warning, pal);
    } else if (snap.running) {
        statusPill(snap.searching ? "SEARCHING" : "READY", snap.searching ? pal.warning : pal.success, pal);
    } else {
        statusPill("STOPPED", pal.danger, pal);
    }
    ImGui::SameLine(0, 12);
    if (monoFont_) ImGui::PushFont(monoFont_);
    ImGui::TextColored(pal.textSecondary, "%s  |  d:%d/%d  |  %llu nps  |  %dms  |  hash:%d%%",
                       snap.engineName.empty() ? "No Engine" : snap.engineName.c_str(),
                       snap.depth, snap.seldepth,
                       static_cast<unsigned long long>(snap.nps),
                       snap.timeMs, snap.hashfull / 10);
    if (monoFont_) ImGui::PopFont();
    cardEnd();

    if (prof.primaryEngineId.empty()) return;
    auto& ecfg = prof.engineConfigs[prof.primaryEngineId];
    bool cfgChanged = false;
    std::string kind = engines.kindFor(prof.primaryEngineId);

    sectionHeader("PER-ENGINE SETTINGS", pal);
    cardBegin("##EngineCfgCard", pal);
    if (ghostButton("Reset Engine Settings to Default", ImVec2(240, 26), pal)) {
        ecfg = EngineProfileConfig{};
        ecfg.engineId = prof.primaryEngineId;
        cfgChanged = true;
        showToast("Engine settings reset");
    }

    if (ImGui::CollapsingHeader("Strength & Maia Human Weights", ImGuiTreeNodeFlags_DefaultOpen)) {
        cfgChanged |= flatToggle("UCI_LimitStrength", &ecfg.limitStrength, pal);
        cfgChanged |= thinSliderInt("UCI_Elo", &ecfg.uciElo, 800, 3200, "%d Elo", pal);
        cfgChanged |= thinSliderInt("Skill Level", &ecfg.skillLevel, 0, 20, "%d", pal);
        if (kind == "Lc0/Maia" || kind == "Maia 3") {
            cfgChanged |= flatToggle("Authentic Maia Mode (go nodes 1)", &ecfg.maiaNodes1Mode, pal);
        }

        const char* maiaBrackets[] = {
            "maia-1100", "maia-1200", "maia-1300", "maia-1400", "maia-1500",
            "maia-1600", "maia-1700", "maia-1800", "maia-1900"
        };
        if (ImGui::BeginCombo("Maia Rating Bracket", ecfg.maiaWeight.c_str())) {
            for (const char* w : maiaBrackets) {
                if (ImGui::Selectable(w, ecfg.maiaWeight == w)) {
                    ecfg.maiaWeight = w;
                    cfgChanged = true;
                }
            }
            for (const auto& wPath : engines.discoveredMaiaWeights()) {
                std::string stem = fs::path(wPath).filename().string();
                if (ImGui::Selectable(stem.c_str(), ecfg.maiaWeight == stem)) {
                    ecfg.maiaWeight = stem;
                    cfgChanged = true;
                }
            }
            ImGui::EndCombo();
        }
    }

    if (ImGui::CollapsingHeader("Search Limits & Resources", ImGuiTreeNodeFlags_DefaultOpen)) {
        cfgChanged |= flatToggle("Infinite Mode", &ecfg.infiniteMode, pal);
        cfgChanged |= thinSliderInt("Depth Cap (0=off)", &ecfg.depthCap, 0, 40, "%d", pal);
        cfgChanged |= thinSliderInt("Time / Move", &ecfg.moveTimeMs, 100, 15000, "%d ms", pal);
        int nodeK = static_cast<int>(ecfg.nodeCap / 1000);
        if (thinSliderInt("Node Cap (x1000, 0=off)", &nodeK, 0, 5000, "%dk", pal)) {
            ecfg.nodeCap = static_cast<uint64_t>(nodeK) * 1000ULL;
            cfgChanged = true;
        }
        cfgChanged |= thinSliderInt("Threads", &ecfg.threads, 1, 32, "%d", pal);
        cfgChanged |= thinSliderInt("Hash", &ecfg.hashMb, 16, 8192, "%d MB", pal);
        cfgChanged |= thinSliderInt("MultiPV", &ecfg.multiPv, 1, 8, "%d lines", pal);

        char syzBuf[260]{};
        std::snprintf(syzBuf, sizeof(syzBuf), "%s", ecfg.syzygyPath.c_str());
        if (ImGui::InputText("Syzygy Path", syzBuf, sizeof(syzBuf))) {
            ecfg.syzygyPath = syzBuf;
            cfgChanged = true;
        }
    }

    if (ImGui::CollapsingHeader("Playing Style")) {
        const char* styles[] = {"Solid", "Balanced", "Aggressive"};
        cfgChanged |= ImGui::Combo("Preset Style", &ecfg.styleMode, styles, 3);
        cfgChanged |= thinSliderInt("Aggression", &ecfg.aggression, -100, 100, "%d", pal);
        cfgChanged |= thinSliderInt("Draw Avoidance", &ecfg.drawAvoidance, -100, 100, "%d", pal);
        cfgChanged |= thinSliderInt("Risk Level", &ecfg.riskLevel, -100, 100, "%d", pal);
        cfgChanged |= thinSliderInt("Material vs Activity", &ecfg.materialVsActivity, -100, 100, "%d", pal);
    }

    if (ImGui::CollapsingHeader("Opening Book (Polyglot .bin)")) {
        cfgChanged |= flatToggle("Enable Polyglot Book", &ecfg.bookEnabled, pal);
        char bkBuf[260]{};
        std::snprintf(bkBuf, sizeof(bkBuf), "%s", ecfg.bookPath.c_str());
        if (ImGui::InputText("Book Path (.bin)", bkBuf, sizeof(bkBuf))) {
            ecfg.bookPath = bkBuf;
            cfgChanged = true;
        }
        ImGui::SameLine();
        if (ghostButton("Browse##bk", ImVec2(70, 26), pal)) {
            auto p = browseFileDialog("Polyglot Book (*.bin)\0*.bin\0All Files\0*.*\0");
            if (!p.empty()) { ecfg.bookPath = p; cfgChanged = true; }
        }
        cfgChanged |= thinSliderInt("Max Book Depth", &ecfg.bookMaxDepth, 1, 30, "%d moves", pal);
        const char* varieties[] = {"Best Move", "Weighted Random"};
        cfgChanged |= ImGui::Combo("Book Variety", &ecfg.bookVariety, varieties, 2);
        char lpBuf[64]{};
        std::snprintf(lpBuf, sizeof(lpBuf), "%s", ecfg.bookLinePreference.c_str());
        if (ImGui::InputText("Line Preference (UCI/SAN)", lpBuf, sizeof(lpBuf))) {
            ecfg.bookLinePreference = lpBuf;
            cfgChanged = true;
        }
    }

    if (ImGui::CollapsingHeader("Raw UCI Options")) {
        auto opts = engines.primaryClient().options();
        if (opts.empty()) {
            ImGui::TextDisabled("Start an engine to inspect its reported UCI options.");
        }
        for (const auto& o : opts) {
            ImGui::PushID(o.name.c_str());
            if (o.type == UciOptionType::Check) {
                bool b = (o.currentValue == "true");
                if (flatToggle(o.name.c_str(), &b, pal)) {
                    std::string v = b ? "true" : "false";
                    ecfg.rawUciOverrides[o.name] = v;
                    engines.primaryClient().setOption(o.name, v);
                }
            } else if (o.type == UciOptionType::Spin) {
                int v = 0;
                try { v = std::stoi(o.currentValue); } catch (...) {}
                if (thinSliderInt(o.name.c_str(), &v, o.minVal, o.maxVal, "%d", pal)) {
                    ecfg.rawUciOverrides[o.name] = std::to_string(v);
                    engines.primaryClient().setOption(o.name, std::to_string(v));
                }
            } else if (o.type == UciOptionType::Combo) {
                if (ImGui::BeginCombo(o.name.c_str(), o.currentValue.c_str())) {
                    for (const auto& var : o.comboVars) {
                        if (ImGui::Selectable(var.c_str(), var == o.currentValue)) {
                            ecfg.rawUciOverrides[o.name] = var;
                            engines.primaryClient().setOption(o.name, var);
                        }
                    }
                    ImGui::EndCombo();
                }
            } else if (o.type == UciOptionType::Button) {
                if (ghostButton(o.name.c_str(), ImVec2(200, 24), pal)) {
                    engines.primaryClient().setOptionButton(o.name);
                }
            } else {
                char strBuf[256]{};
                std::snprintf(strBuf, sizeof(strBuf), "%s", o.currentValue.c_str());
                if (ImGui::InputText(o.name.c_str(), strBuf, sizeof(strBuf), ImGuiInputTextFlags_EnterReturnsTrue)) {
                    ecfg.rawUciOverrides[o.name] = strBuf;
                    engines.primaryClient().setOption(o.name, strBuf);
                }
            }
            ImGui::PopID();
        }
    }
    cardEnd();

    if (cfgChanged) {
        engines.applyPrimaryConfig(prof.primaryEngineId, ecfg);
    }
}

void MainWindow::renderVisualTab(AppConfig& cfg, AppRuntimeState&, const ThemePalette& pal) {
    auto& vis = cfg.activeProfile().visual;
    bool changed = false;

    sectionHeader("THEME, FONT, GLOW & SNOW", pal);
    cardBegin("##ThemeCard", pal);

    int th = static_cast<int>(vis.theme);
    const char* themes[] = {"Obsidian (Black & White)", "True-Black OLED", "Porcelain Light", "Christmas (Winter Frost)"};
    if (ImGui::Combo("Theme", &th, themes, 4)) {
        vis.theme = static_cast<ThemeVariant>(th);
        if (vis.theme == ThemeVariant::Christmas) {
            vis.snowflakeEffect = true;
            vis.accentColor = Color4::fromHex(0xEBF5F3, 1.0f);
        } else if (vis.theme == ThemeVariant::Dark || vis.theme == ThemeVariant::OledBlack) {
            vis.accentColor = Color4::fromHex(0xF4F4F6, 1.0f);
        }
        changed = true;
    }

    int fsIdx = static_cast<int>(vis.fontStyle);
    const char* fonts[] = {"Bahnschrift (Modern DIN)", "Segoe UI Variable"};
    if (ImGui::Combo("UI Font", &fsIdx, fonts, 2)) {
        vis.fontStyle = static_cast<FontStyle>(fsIdx);
        changed = true;
    }

    changed |= ImGui::ColorEdit3("Accent Color", &vis.accentColor.r, ImGuiColorEditFlags_NoInputs);
    changed |= flatToggle("White Glow", &vis.whiteGlowEnabled, pal);
    if (vis.whiteGlowEnabled) {
        changed |= thinSliderFloat("Glow Intensity", &vis.glowIntensity, 0.1f, 1.4f, "%.2f", pal);
    }

    changed |= flatToggle("Snowflake Effect (Menu)", &vis.snowflakeEffect, pal);
    if (vis.snowflakeEffect) {
        ImGui::SameLine(0, 18);
        changed |= flatToggle("Snow on Overlay", &vis.snowOnOverlay, pal);
        changed |= thinSliderFloat("Snow Intensity", &vis.snowIntensity, 0.2f, 2.0f, "%.2fx", pal);
    }

    changed |= thinSliderFloat("UI Font Scale", &vis.uiFontScale, 0.85f, 1.35f, "%.2fx", pal);
    changed |= thinSliderFloat("Window Opacity", &vis.overlayOpacity, 0.25f, 1.0f, "%.2f", pal);
    changed |= flatToggle("Auto-Fade When Cursor Over Board", &vis.autoFadeOnBoard, pal);
    if (vis.autoFadeOnBoard) {
        changed |= thinSliderFloat("Auto-Fade Opacity", &vis.autoFadeOpacity, 0.1f, 0.9f, "%.2f", pal);
    }
    cardEnd();

    sectionHeader("ARROWS", pal);
    cardBegin("##ArrowsCard", pal);
    flatToggle("Arrows Only (Hide HUD & Eval Bar)", &vis.arrowsOnlyMode, pal);
    flatToggle("Show Board Border Outline", &vis.showBoardBorder, pal);
    thinSliderInt("Arrow Count", &vis.arrowCount, 1, 8, "%d", pal);

    const char* colorModes[] = {"By Rank (B&W Default)", "By Eval (Green/Yellow/Red)", "By Accent", "Custom"};
    ImGui::Combo("Color Mode", &vis.colorMode, colorModes, 4);
    flatToggle("Arrow Outline", &vis.arrowOutline, pal);
    ImGui::SameLine(0, 16);
    flatToggle("1st Arrow White Glow", &vis.arrowGlow, pal);
    flatToggle("Rank Labels (1st / 2nd / 3rd)", &vis.showArrowNumbers, pal);
    ImGui::SameLine(0, 16);
    flatToggle("Eval Label at Tip", &vis.showEvalAtTip, pal);
    if (vis.showEvalAtTip) {
        const char* tipStyles[] = {"Dark Box", "Soft White Pill"};
        ImGui::Combo("Eval Tip Style", &vis.evalTipStyle, tipStyles, 2);
    }
    thinSliderFloat("Fade-In Duration", &vis.arrowFadeSec, 0.0f, 0.5f, "%.2f s", pal);

    ImGui::SliderInt("Edit Arrow Slot", &selectedArrowSlot_, 1, 8, "Slot %d");
    auto& slot = vis.arrows[std::clamp(selectedArrowSlot_ - 1, 0, 7)];
    ImGui::ColorEdit4("Slot Color", &slot.color.r, ImGuiColorEditFlags_NoInputs);
    thinSliderFloat("Slot Opacity", &slot.opacity, 0.1f, 1.0f, "%.2f", pal);
    thinSliderFloat("Thickness", &slot.thickness, 2.0f, 18.0f, "%.1f px", pal);
    thinSliderFloat("Head Size", &slot.headSize, 8.0f, 32.0f, "%.1f px", pal);
    const char* headStyles[] = {"Triangle", "Chevron", "Open"};
    ImGui::Combo("Head Style", &slot.headStyle, headStyles, 3);
    const char* lineStyles[] = {"Solid", "Dashed", "Tapered"};
    ImGui::Combo("Line Style", &slot.lineStyle, lineStyles, 3);
    flatToggle("Curve Knight Moves", &slot.curveKnight, pal);

    flatToggle("Premove Arrow (Likely Reply)", &vis.showPremoveArrow, pal);
    if (vis.showPremoveArrow) {
        ImGui::ColorEdit4("Premove Color", &vis.premoveStyle.color.r, ImGuiColorEditFlags_NoInputs);
        thinSliderFloat("Premove Opacity", &vis.premoveStyle.opacity, 0.1f, 1.0f, "%.2f", pal);
    }
    flatToggle("Threat Arrow", &vis.showThreatArrow, pal);
    cardEnd();

    sectionHeader("EVAL BAR, SQUARES & PV HUD", pal);
    cardBegin("##HudCard", pal);
    flatToggle("Highlight From/To Squares", &vis.highlightFromTo, pal);
    ImGui::SameLine(0, 16);
    flatToggle("Fill (off = Outline)", &vis.highlightFill, pal);
    flatToggle("Highlight Hanging Pieces", &vis.highlightHanging, pal);
    ImGui::SameLine(0, 16);
    flatToggle("Highlight Attacked Squares", &vis.highlightAttacked, pal);
    flatToggle("Coordinates Overlay (a-h, 1-8)", &vis.showCoordinates, pal);

    hairlineSeparator(pal);
    flatToggle("Eval Bar", &vis.evalBarEnabled, pal);
    if (vis.evalBarEnabled) {
        const char* posNames[] = {"Left", "Right", "Top", "Bottom"};
        ImGui::Combo("Eval Bar Position", &vis.evalBarPosition, posNames, 4);
        thinSliderFloat("Eval Bar Width", &vis.evalBarWidth, 14.0f, 40.0f, "%.0f px", pal);
        const char* barStyles[] = {"Minimal", "Pro Glass (Ticks + Glow)"};
        ImGui::Combo("Eval Bar Style", &vis.evalBarStyle, barStyles, 2);
        flatToggle("Flip Eval Bar with Board", &vis.evalBarFlipWithBoard, pal);
        ImGui::DragFloat2("Eval Bar Offset (X, Y)", &vis.evalBarOffset.x, 1.0f, -600.0f, 600.0f);
    }

    hairlineSeparator(pal);
    flatToggle("PV Line Text HUD", &vis.pvHudEnabled, pal);
    if (vis.pvHudEnabled) {
        thinSliderInt("PV Lines Shown", &vis.pvLinesShown, 1, 8, "%d", pal);
        thinSliderFloat("PV Font Size", &vis.pvFontSize, 10.0f, 24.0f, "%.0f px", pal);
        thinSliderInt("PV Max Moves", &vis.pvMaxMoves, 2, 20, "%d", pal);
        flatToggle("Use SAN (off = UCI)", &vis.pvUseSan, pal);
        ImGui::DragFloat2("PV HUD Offset (X, Y)", &vis.pvHudOffset.x, 1.0f, -600.0f, 600.0f);
    }
    cardEnd();

    if (changed && onVisualChanged_) onVisualChanged_();
}

void MainWindow::renderAnalysisTab(AppConfig& cfg, AppRuntimeState& state, EngineManager& engines, const ThemePalette& pal) {
    auto& ana = cfg.activeProfile().analysis;

    sectionHeader("TACTICS & POSITIONAL ANALYSIS", pal);
    cardBegin("##TacticsCard", pal);
    flatToggle("Hanging Pieces", &ana.tacticsHanging, pal);
    ImGui::SameLine(0, 14);
    flatToggle("Forks", &ana.tacticsForks, pal);
    ImGui::SameLine(0, 14);
    flatToggle("Pins", &ana.tacticsPins, pal);
    ImGui::SameLine(0, 14);
    flatToggle("Skewers", &ana.tacticsSkewers, pal);
    ImGui::SameLine(0, 14);
    flatToggle("Discovered", &ana.tacticsDiscovered, pal);

    flatToggle("Mate-in-N Banner", &ana.mateBannerEnabled, pal);
    thinSliderInt("Mate N Cap", &ana.mateSearchCap, 1, 25, "M%d", pal);

    flatToggle("Pawn Structure Summary", &ana.pawnStructureEnabled, pal);
    ImGui::SameLine(0, 16);
    flatToggle("Highlight Pawn Squares", &ana.pawnHighlightSquares, pal);

    flatToggle("King Safety", &ana.kingSafetyEnabled, pal);
    ImGui::SameLine(0, 14);
    flatToggle("Material Balance", &ana.materialBalanceEnabled, pal);
    ImGui::SameLine(0, 14);
    flatToggle("Game Phase", &ana.phaseIndicatorEnabled, pal);

    flatToggle("Puzzle / Training Mode (Hide Arrows Until Reveal)", &ana.puzzleMode, pal);
    if (ana.puzzleMode) {
        ImGui::SameLine();
        if (ghostButton(state.puzzleRevealed ? "Hide Arrows" : "Reveal Arrows", ImVec2(120, 24), pal, state.puzzleRevealed)) {
            state.puzzleRevealed = !state.puzzleRevealed;
        }
    }

    const auto& rep = state.lastPosReport;
    ImGui::Spacing();
    ImGui::Text("Phase: %s  |  Material: %+.2f  |  King Safety: W %d%% / B %d%%",
                rep.gamePhase.c_str(), rep.materialDiffCp / 100.0f,
                rep.whiteKingSafety, rep.blackKingSafety);

    if (ana.pawnStructureEnabled) {
        ImGui::TextColored(pal.textSecondary, "Pawns (W/B) — Passed: %zu/%zu  |  Isolated: %zu/%zu  |  Doubled: %zu/%zu  |  Backward: %zu/%zu",
                           rep.pawns.passedWhite.size(), rep.pawns.passedBlack.size(),
                           rep.pawns.isolatedWhite.size(), rep.pawns.isolatedBlack.size(),
                           rep.pawns.doubledWhite.size(), rep.pawns.doubledBlack.size(),
                           rep.pawns.backwardWhite.size(), rep.pawns.backwardBlack.size());
    }
    if (!rep.tactics.empty()) {
        ImGui::Text("Detected Tactics (%zu):", rep.tactics.size());
        for (size_t i = 0; i < rep.tactics.size() && i < 6; ++i) {
            ImGui::BulletText("%s", rep.tactics[i].description.c_str());
        }
    }
    cardEnd();

    sectionHeader("EVAL GRAPH", pal);
    cardBegin("##EvalGraphCard", pal);
    if (ana.evalGraphEnabled && !state.evalHistory.empty()) {
        ImVec2 gp = ImGui::GetCursorScreenPos();
        float gw = ImGui::GetContentRegionAvail().x;
        float gh = 84.0f;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(gp, ImVec2(gp.x + gw, gp.y + gh), ImGui::ColorConvertFloat4ToU32(pal.bg), 6.0f);
        dl->AddLine(ImVec2(gp.x, gp.y + gh * 0.5f), ImVec2(gp.x + gw, gp.y + gh * 0.5f), ImGui::ColorConvertFloat4ToU32(pal.border), 1.0f);

        size_t n = state.evalHistory.size();
        for (size_t i = 1; i < n; ++i) {
            float x1 = gp.x + (gw * (i - 1)) / std::max<size_t>(1, n - 1);
            float x2 = gp.x + (gw * i) / std::max<size_t>(1, n - 1);
            float y1 = gp.y + gh * 0.5f - std::clamp(state.evalHistory[i - 1].evalPawns / 10.0f, -1.0f, 1.0f) * (gh * 0.44f);
            float y2 = gp.y + gh * 0.5f - std::clamp(state.evalHistory[i].evalPawns / 10.0f, -1.0f, 1.0f) * (gh * 0.44f);
            if (pal.glowStrength > 0.01f) {
                drawSoftGlowLine(dl, ImVec2(x1, y1), ImVec2(x2, y2), 1.8f, pal.glow, 0.55f * pal.glowStrength);
            }
            dl->AddLine(ImVec2(x1, y1), ImVec2(x2, y2), ImGui::ColorConvertFloat4ToU32(pal.accent), 1.8f);
        }
        ImGui::Dummy(ImVec2(gw, gh + 4.0f));
    } else {
        ImGui::TextDisabled("Eval graph populates as positions are analyzed.");
    }
    cardEnd();

    sectionHeader("PGN REVIEW MODE", pal);
    cardBegin("##PgnCard", pal);
    static char pgnText[8192] = "";
    ImGui::InputTextMultiline("##PgnPaste", pgnText, sizeof(pgnText), ImVec2(-1, 68));
    if (ghostButton("Load PGN", ImVec2(100, 26), pal)) {
        state.pgnGame = parsePgn(pgnText);
        state.pgnCursor = state.pgnGame.moves.empty() ? -1 : 0;
        if (state.pgnCursor >= 0) {
            state.currentBoard.setFromFen(state.pgnGame.moves[0].fenAfter);
            state.lastPosReport = Analyzer::analyzePosition(state.currentBoard, ana);
            showToast("Loaded " + std::to_string(state.pgnGame.moves.size()) + " moves");
        }
    }
    ImGui::SameLine();
    if (ghostButton("|<", ImVec2(34, 26), pal) && !state.pgnGame.moves.empty()) {
        state.pgnCursor = 0;
        state.currentBoard.setFromFen(state.pgnGame.moves[0].fenBefore);
    }
    ImGui::SameLine();
    if (ghostButton("<", ImVec2(34, 26), pal) && state.pgnCursor > 0) {
        --state.pgnCursor;
        state.currentBoard.setFromFen(state.pgnGame.moves[state.pgnCursor].fenAfter);
    }
    ImGui::SameLine();
    if (ghostButton(">", ImVec2(34, 26), pal) && state.pgnCursor + 1 < static_cast<int>(state.pgnGame.moves.size())) {
        ++state.pgnCursor;
        state.currentBoard.setFromFen(state.pgnGame.moves[state.pgnCursor].fenAfter);
    }
    ImGui::SameLine();
    if (ghostButton(">|", ImVec2(34, 26), pal) && !state.pgnGame.moves.empty()) {
        state.pgnCursor = static_cast<int>(state.pgnGame.moves.size()) - 1;
        state.currentBoard.setFromFen(state.pgnGame.moves[state.pgnCursor].fenAfter);
    }
    ImGui::SameLine();
    if (ghostButton("Analyze Step", ImVec2(110, 26), pal) && state.analysisActive) {
        auto& prof = cfg.activeProfile();
        if (!prof.primaryEngineId.empty()) {
            engines.analyzePosition(state.currentBoard.toFen(), prof.primaryEngineId,
                                    prof.engineConfigs[prof.primaryEngineId], false, "", nullptr);
        }
    }
    if (!state.pgnGame.moves.empty()) {
        float wAcc = Analyzer::computeAccuracy(state.pgnGame.moves, Side::White);
        float bAcc = Analyzer::computeAccuracy(state.pgnGame.moves, Side::Black);
        ImGui::Text("Moves: %zu | White Acc: %.1f%% | Black Acc: %.1f%% | Result: %s",
                    state.pgnGame.moves.size(), wAcc, bAcc, state.pgnGame.result.c_str());
    }
    cardEnd();
}

void MainWindow::renderConfigTab(AppConfig& cfg, AppRuntimeState& state, const ThemePalette& pal) {
    auto& cm = ConfigManager::instance();
    auto& prof = cfg.activeProfile();

    sectionHeader("PROFILES", pal);
    cardBegin("##ProfCard", pal);
    if (ImGui::BeginCombo("Active Profile", prof.name.c_str())) {
        for (int i = 0; i < static_cast<int>(cfg.profiles.size()); ++i) {
            if (ImGui::Selectable(cfg.profiles[i].name.c_str(), i == cfg.activeProfileIdx)) {
                cfg.activeProfileIdx = i;
                HotkeyManager::instance().setBindings(cfg.activeProfile().hotkeys);
                if (onVisualChanged_) onVisualChanged_();
            }
        }
        ImGui::EndCombo();
    }

    ImGui::SetNextItemWidth(160);
    ImGui::InputText("##NewProf", newProfileName_, sizeof(newProfileName_));
    ImGui::SameLine();
    if (ghostButton("Create", ImVec2(72, 26), pal)) {
        cfg.profiles.push_back(ProfileConfig::makeDefault(newProfileName_));
        cfg.activeProfileIdx = static_cast<int>(cfg.profiles.size()) - 1;
        showToast("Profile created");
    }
    ImGui::SameLine();
    if (ghostButton("Duplicate", ImVec2(85, 26), pal)) {
        ProfileConfig dup = prof;
        dup.name += " Copy";
        cfg.profiles.push_back(std::move(dup));
        cfg.activeProfileIdx = static_cast<int>(cfg.profiles.size()) - 1;
    }
    if (cfg.profiles.size() > 1) {
        ImGui::SameLine();
        if (ghostButton("Delete##prof", ImVec2(72, 26), pal)) {
            cfg.profiles.erase(cfg.profiles.begin() + cfg.activeProfileIdx);
            cfg.activeProfileIdx = 0;
        }
    }
    cardEnd();

    sectionHeader("SAVE / LOAD / EXPORT", pal);
    cardBegin("##SaveCard", pal);
    if (primaryButton("Save Config Now", ImVec2(145, 28), pal)) {
        bool ok = cm.save(cm.configPath());
        showToast(ok ? "Saved lca_config.json" : "Failed to save config", !ok);
    }
    ImGui::SameLine();
    if (ghostButton("Reload Config", ImVec2(120, 28), pal)) {
        cm.load(cm.configPath());
        if (onVisualChanged_) onVisualChanged_();
        showToast("Config reloaded");
    }
    ImGui::SameLine();
    if (ghostButton("Export Profile", ImVec2(120, 28), pal)) {
        bool ok = cm.exportProfileJson(cfg.activeProfileIdx, prof.name + ".lca.json");
        showToast(ok ? ("Exported " + prof.name + ".lca.json") : "Export failed", !ok);
    }
    ImGui::SameLine();
    if (ghostButton("Import Profile", ImVec2(120, 28), pal)) {
        auto p = browseFileDialog("LCA Profile (*.json)\0*.json\0");
        if (!p.empty() && cm.importProfileJson(p)) {
            if (onVisualChanged_) onVisualChanged_();
            showToast("Profile imported");
        }
    }
    ImGui::Spacing();
    if (ghostButton("Restore Board Defaults", ImVec2(170, 25), pal)) cm.resetTabDefaults(AppTab::Board);
    ImGui::SameLine();
    if (ghostButton("Restore Visual Defaults", ImVec2(170, 25), pal)) {
        cm.resetTabDefaults(AppTab::Visual);
        if (onVisualChanged_) onVisualChanged_();
    }
    ImGui::SameLine();
    if (ghostButton("Reset All", ImVec2(100, 25), pal)) {
        cm.resetAll();
        if (onVisualChanged_) onVisualChanged_();
        showToast("Restored defaults");
    }
    cardEnd();

    sectionHeader("HOTKEYS", pal);
    cardBegin("##HotkeysCard", pal);
    auto& hkMgr = HotkeyManager::instance();
    for (int i = 0; i < static_cast<int>(HotkeyAction::Count); ++i) {
        HotkeyAction act = static_cast<HotkeyAction>(i);
        bool capturingThis = hkMgr.isCapturing() && hkMgr.captureTarget() == act;
        std::string btnLabel = capturingThis ? "Press Key (Esc cancels)..." : prof.hotkeys[i].toString();
        ImGui::PushID(i);
        ImGui::Text("%-30s", HotkeyManager::actionName(act));
        ImGui::SameLine(265);
        if (ghostButton(btnLabel.c_str(), ImVec2(190, 24), pal, capturingThis)) {
            hkMgr.beginCapture(act);
        }
        ImGui::PopID();
    }
    if (!hkMgr.isCapturing()) {
        prof.hotkeys = hkMgr.bindings();
    }
    cardEnd();

    sectionHeader("GENERAL & BRIDGE EXTENSION", pal);
    cardBegin("##GeneralCard", pal);
    if (flatToggle("Streamer Mode (Exclude from OBS / Screen Capture)", &state.streamerMode, pal)) {
        if (onStreamerChanged_) onStreamerChanged_();
    }
    if (flatToggle("Debug File Logging (logs/lca.log)", &cfg.debugLogging, pal)) {
        Logger::instance().setDebugEnabled(cfg.debugLogging);
    }
    ImGui::Spacing();
    if (ghostButton("   Export LCA Bridge (.zip)", ImVec2(220, 28), pal)) {
        exportBridgeZip();
    }
    {
        ImVec2 rMin = ImGui::GetItemRectMin(), rMax = ImGui::GetItemRectMax();
        drawDownloadIcon(ImGui::GetWindowDrawList(), ImVec2(rMin.x + 15.0f, (rMin.y + rMax.y) * 0.5f), 12.0f,
                         ImGui::ColorConvertFloat4ToU32(pal.textPrimary));
    }
    ImGui::SameLine(0, 10);
    if (ghostButton("   Open LCA Bridge Folder", ImVec2(205, 28), pal)) {
        openBridgeFolder();
    }
    {
        ImVec2 rMin = ImGui::GetItemRectMin(), rMax = ImGui::GetItemRectMax();
        drawFolderIcon(ImGui::GetWindowDrawList(), ImVec2(rMin.x + 15.0f, (rMin.y + rMax.y) * 0.5f), 12.0f,
                       ImGui::ColorConvertFloat4ToU32(pal.textPrimary));
    }
    cardEnd();
}

void MainWindow::renderAboutTab(EngineManager& engines, const ThemePalette& pal) {
    ImDrawList* dl = ImGui::GetWindowDrawList();

    // Hero card with glowing crescent moon
    cardBegin("##AboutHero", pal);
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 logoC(p.x + 30.0f, p.y + 30.0f);
    if (pal.glowStrength > 0.01f) {
        drawSoftGlowCircle(dl, logoC, 24.0f, pal.glow, 0.85f * pal.glowStrength);
    }
    drawMoonLogo(dl, logoC, 22.0f,
                 ImGui::ColorConvertFloat4ToU32(pal.accent),
                 ImGui::ColorConvertFloat4ToU32(pal.panelElevated));

    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 72.0f);
    ImGui::BeginGroup();
    if (titleFont_) ImGui::PushFont(titleFont_);
    ImGui::TextUnformatted(defaults::kAppName);
    if (titleFont_) ImGui::PopFont();
    ImGui::TextColored(pal.textSecondary, "Made By %s  •  v1.1", defaults::kAuthor);
    if (italicFont_) ImGui::PushFont(italicFont_);
    ImGui::TextColored(pal.glow, "%s", defaults::kTagline);
    if (italicFont_) ImGui::PopFont();
    ImGui::EndGroup();
    ImGui::Spacing();
    cardEnd();

    // Social / Community Link Cards (Discord, YouTube, GitHub)
    sectionHeader("COMMUNITY & LINKS", pal);

    struct SocialLink {
        const char* id;
        const char* name;
        const char* handle;
        const char* url;
        ImVec4 tint;
        int iconType; // 0=Discord, 1=YouTube, 2=GitHub
    };
    static const SocialLink kLinks[3] = {
        {"##lnkDiscord", "Discord", "discord.gg/W7GMvUuNc",         "https://discord.gg/W7GMvUuNc",              ImVec4(0.58f, 0.65f, 1.00f, 1.0f), 0},
        {"##lnkYT",      "YouTube", "youtube.com/@HUNTERXRANDOM",   "https://www.youtube.com/@HUNTERXRANDOM",    ImVec4(1.00f, 0.36f, 0.36f, 1.0f), 1},
        {"##lnkGH",      "GitHub",  "github.com/RealSutanu",        "https://github.com/RealSutanu",             ImVec4(0.94f, 0.94f, 0.97f, 1.0f), 2},
    };

    for (const auto& lnk : kLinks) {
        ImGui::PushID(lnk.id);
        cardBegin(lnk.id, pal);
        ImVec2 rowP = ImGui::GetCursorScreenPos();
        ImDrawList* cdl = ImGui::GetWindowDrawList();
        ImVec2 ic(rowP.x + 16.0f, rowP.y + 16.0f);
        if (pal.glowStrength > 0.01f) {
            drawSoftGlowCircle(cdl, ic, 14.0f, lnk.tint, 0.45f * pal.glowStrength);
        }
        ImU32 iconCol = ImGui::ColorConvertFloat4ToU32(lnk.tint);
        if (lnk.iconType == 0) drawDiscordIcon(cdl, ic, 22.0f, iconCol);
        else if (lnk.iconType == 1) drawYouTubeIcon(cdl, ic, 22.0f, iconCol);
        else drawGitHubIcon(cdl, ic, 22.0f, iconCol);

        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 44.0f);
        ImGui::BeginGroup();
        ImGui::TextUnformatted(lnk.name);
        ImGui::TextColored(pal.textSecondary, "%s", lnk.handle);
        ImGui::EndGroup();

        float btnAreaW = 160.0f;
        ImGui::SameLine(std::max(260.0f, ImGui::GetWindowWidth() - btnAreaW - 18.0f));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 3.0f);
        if (ghostButton("  Open", ImVec2(76, 26), pal)) {
            openUrl(lnk.url);
            showToast(std::string("Opening ") + lnk.name);
        }
        {
            ImVec2 rMin = ImGui::GetItemRectMin(), rMax = ImGui::GetItemRectMax();
            drawExternalIcon(cdl, ImVec2(rMin.x + 14.0f, (rMin.y + rMax.y) * 0.5f), 11.0f,
                             ImGui::ColorConvertFloat4ToU32(pal.textPrimary));
        }
        ImGui::SameLine(0, 6);
        if (ghostButton("  Copy", ImVec2(72, 26), pal)) {
            copyTextToClipboard(lnk.url);
            showToast(std::string("Copied ") + lnk.name + " URL");
        }
        {
            ImVec2 rMin = ImGui::GetItemRectMin(), rMax = ImGui::GetItemRectMax();
            drawCopyIcon(cdl, ImVec2(rMin.x + 14.0f, (rMin.y + rMax.y) * 0.5f), 11.0f,
                         ImGui::ColorConvertFloat4ToU32(pal.textPrimary));
        }
        cardEnd();
        ImGui::PopID();
    }

    // Supported Engines live status card
    sectionHeader("INSTALLED ENGINES (/engines)", pal);
    cardBegin("##EngStatusCard", pal);
    auto engRow = [&](const char* name, const char* note, bool installed) {
        statusPill(installed ? "INSTALLED" : "OPTIONAL", installed ? pal.success : pal.textSecondary, pal);
        ImGui::SameLine(0, 12);
        ImGui::Text("%s", name);
        ImGui::SameLine(0, 8);
        ImGui::TextColored(pal.textSecondary, "— %s", note);
    };
    engRow("Stockfish 19",       "x86-64 Universal UCI", engines.hasStockfish());
    engRow("Patricia 5.1",       "Aggressive Neural Engine", engines.hasPatricia());
    engRow("Maia (Lc0 v0.32.1)", "Weights 1100–1900 (.pb.gz)", engines.hasMaiaLc0());
    engRow("Maia 3 (Transformer)", "Optional Python setup in engines/maia3/INSTALL_MAIA3.bat", engines.hasMaia3());
    cardEnd();
}

} // namespace lca::ui
