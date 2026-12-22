#pragma once

#include <windows.h>
#include <string>
#include <functional>
#include <atomic>
#include <array>

namespace lca {

enum class HotkeyAction : int {
    ToggleLock = 0,
    ToggleOverlay,
    ToggleAnalysis,
    ToggleAutoplay,
    ToggleStreamer,
    CycleEngine,
    NextArrowSet,
    PrevArrowSet,
    RevealPuzzle,
    ExitApp,
    Count
};

struct KeyBinding {
    UINT vk = 0;
    bool ctrl = false;
    bool alt = false;
    bool shift = false;

    bool empty() const { return vk == 0; }
    bool matches(UINT key, bool c, bool a, bool s) const {
        return vk != 0 && vk == key && ctrl == c && alt == a && shift == s;
    }
    std::string toString() const;
};

class HotkeyManager {
public:
    static HotkeyManager& instance();

    void installHook();
    void uninstallHook();

    void setBindings(const std::array<KeyBinding, static_cast<size_t>(HotkeyAction::Count)>& bindings);
    const std::array<KeyBinding, static_cast<size_t>(HotkeyAction::Count)>& bindings() const { return bindings_; }

    void setActionCallback(std::function<void(HotkeyAction)> cb);
    void setAnyKeyCallback(std::function<void(UINT vk)> cb);

    // Capturing mode for rebinding UI
    void beginCapture(HotkeyAction target);
    void cancelCapture();
    bool isCapturing() const { return capturing_.load(); }
    HotkeyAction captureTarget() const { return captureTarget_; }

    static std::string vkToString(UINT vk);
    static const char* actionName(HotkeyAction act);

private:
    HotkeyManager() = default;
    ~HotkeyManager();

    static LRESULT CALLBACK lowLevelKeyProc(int nCode, WPARAM wParam, LPARAM lParam);

    HHOOK hook_ = nullptr;
    std::array<KeyBinding, static_cast<size_t>(HotkeyAction::Count)> bindings_{};
    std::function<void(HotkeyAction)> onAction_;
    std::function<void(UINT)> onAnyKey_;

    std::atomic<bool> capturing_{false};
    HotkeyAction captureTarget_ = HotkeyAction::ToggleLock;
};

} // namespace lca
