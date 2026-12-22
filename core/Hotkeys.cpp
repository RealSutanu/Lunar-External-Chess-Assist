#include "core/Hotkeys.hpp"
#include "core/Logger.hpp"

namespace lca {

std::string KeyBinding::toString() const {
    if (vk == 0) return "Unbound";
    std::string s;
    if (ctrl)  s += "Ctrl+";
    if (alt)   s += "Alt+";
    if (shift) s += "Shift+";
    s += HotkeyManager::vkToString(vk);
    return s;
}

HotkeyManager& HotkeyManager::instance() {
    static HotkeyManager inst;
    return inst;
}

HotkeyManager::~HotkeyManager() {
    uninstallHook();
}

void HotkeyManager::installHook() {
    if (hook_) return;
    hook_ = SetWindowsHookExW(WH_KEYBOARD_LL, lowLevelKeyProc, GetModuleHandleW(nullptr), 0);
    if (!hook_) {
        LCA_LOG_ERROR("Hotkeys", "Failed to install WH_KEYBOARD_LL hook");
    } else {
        LCA_LOG_INFO("Hotkeys", "Installed WH_KEYBOARD_LL hook");
    }
}

void HotkeyManager::uninstallHook() {
    if (hook_) {
        UnhookWindowsHookEx(hook_);
        hook_ = nullptr;
    }
}

void HotkeyManager::setBindings(const std::array<KeyBinding, static_cast<size_t>(HotkeyAction::Count)>& bindings) {
    bindings_ = bindings;
}

void HotkeyManager::setActionCallback(std::function<void(HotkeyAction)> cb) {
    onAction_ = std::move(cb);
}

void HotkeyManager::setAnyKeyCallback(std::function<void(UINT)> cb) {
    onAnyKey_ = std::move(cb);
}

void HotkeyManager::beginCapture(HotkeyAction target) {
    captureTarget_ = target;
    capturing_.store(true);
}

void HotkeyManager::cancelCapture() {
    capturing_.store(false);
}

LRESULT CALLBACK HotkeyManager::lowLevelKeyProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)) {
        auto* kb = reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);
        if (kb && !(kb->flags & LLKHF_INJECTED)) {
            UINT vk = kb->vkCode;
            bool isModifier = (vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL ||
                               vk == VK_MENU    || vk == VK_LMENU    || vk == VK_RMENU    ||
                               vk == VK_SHIFT   || vk == VK_LSHIFT   || vk == VK_RSHIFT   ||
                               vk == VK_LWIN    || vk == VK_RWIN);

            auto& mgr = HotkeyManager::instance();

            // Stop autoplay immediately on ANY non-injected key press
            if (mgr.onAnyKey_) {
                mgr.onAnyKey_(vk);
            }

            if (!isModifier) {
                bool ctrl  = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
                bool alt   = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
                bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;

                if (mgr.capturing_.load()) {
                    if (vk == VK_ESCAPE) {
                        mgr.capturing_.store(false);
                    } else {
                        mgr.bindings_[static_cast<size_t>(mgr.captureTarget_)] = {vk, ctrl, alt, shift};
                        mgr.capturing_.store(false);
                    }
                    return 1; // swallow key during rebind
                }

                for (size_t i = 0; i < mgr.bindings_.size(); ++i) {
                    if (mgr.bindings_[i].matches(vk, ctrl, alt, shift)) {
                        if (mgr.onAction_) {
                            mgr.onAction_(static_cast<HotkeyAction>(i));
                        }
                        break;
                    }
                }
            }
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

std::string HotkeyManager::vkToString(UINT vk) {
    if (vk >= 'A' && vk <= 'Z') return std::string(1, static_cast<char>(vk));
    if (vk >= '0' && vk <= '9') return std::string(1, static_cast<char>(vk));
    if (vk >= VK_F1 && vk <= VK_F12) return "F" + std::to_string(vk - VK_F1 + 1);
    switch (vk) {
        case VK_SPACE:  return "Space";
        case VK_RETURN: return "Enter";
        case VK_ESCAPE: return "Esc";
        case VK_TAB:    return "Tab";
        case VK_BACK:   return "Backspace";
        case VK_INSERT: return "Insert";
        case VK_DELETE: return "Delete";
        case VK_HOME:   return "Home";
        case VK_END:    return "End";
        case VK_PRIOR:  return "PgUp";
        case VK_NEXT:   return "PgDn";
        case VK_LEFT:   return "Left";
        case VK_RIGHT:  return "Right";
        case VK_UP:     return "Up";
        case VK_DOWN:   return "Down";
        case VK_OEM_3:  return "`";
        case VK_OEM_MINUS: return "-";
        case VK_OEM_PLUS:  return "=";
        case VK_OEM_4:  return "[";
        case VK_OEM_6:  return "]";
        default: break;
    }
    UINT scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    wchar_t buf[64]{};
    if (GetKeyNameTextW(static_cast<LONG>(scan << 16), buf, 64) > 0) {
        std::string out;
        for (int i = 0; buf[i]; ++i) {
            if (buf[i] < 128) out.push_back(static_cast<char>(buf[i]));
        }
        if (!out.empty()) return out;
    }
    return "Key(" + std::to_string(vk) + ")";
}

const char* HotkeyManager::actionName(HotkeyAction act) {
    switch (act) {
        case HotkeyAction::ToggleLock:     return "Toggle Lock (Click-Through)";
        case HotkeyAction::ToggleOverlay:  return "Toggle Overlay Visibility";
        case HotkeyAction::ToggleAnalysis: return "Toggle Analysis On/Off";
        case HotkeyAction::ToggleAutoplay: return "Toggle Autoplay On/Off";
        case HotkeyAction::ToggleStreamer: return "Toggle Streamer Mode";
        case HotkeyAction::CycleEngine:    return "Cycle Active Engine";
        case HotkeyAction::NextArrowSet:   return "Next Arrow Set";
        case HotkeyAction::PrevArrowSet:   return "Previous Arrow Set";
        case HotkeyAction::RevealPuzzle:   return "Reveal Puzzle Arrows";
        case HotkeyAction::ExitApp:        return "Exit Application";
        default: return "Unknown";
    }
}

} // namespace lca
