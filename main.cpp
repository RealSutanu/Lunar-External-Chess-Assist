#include "core/Defaults.hpp"
#include "core/Types.hpp"
#include "core/Logger.hpp"
#include "core/Hotkeys.hpp"
#include "core/Chess.hpp"
#include "config/Config.hpp"
#include "capture/ScreenCapture.hpp"
#include "recognition/BoardRecognizer.hpp"
#include "engine/EngineManager.hpp"
#include "analysis/Analyzer.hpp"
#include "autoplay/Autoplay.hpp"
#include "bridge/FenBridge.hpp"
#include "overlay/OverlayRenderer.hpp"
#include "ui/Theme.hpp"
#include "ui/StartupFlow.hpp"
#include "ui/MainWindow.hpp"

#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <mutex>
#include <thread>
#include <algorithm>
#include <cstring>

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace fs = std::filesystem;

namespace {

struct AppContext {
    HWND hwndMain = nullptr;
    HWND hwndOverlay = nullptr;
    HWND hwndSelector = nullptr;

    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    Microsoft::WRL::ComPtr<IDXGISwapChain> mainSwap;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> mainRtv;
    Microsoft::WRL::ComPtr<IDXGISwapChain> ovSwap;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> ovRtv;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> previewTex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> previewSrv;
    uint64_t lastPreviewTs = 0;

    ImGuiContext* imguiMain = nullptr;
    ImGuiContext* imguiOv = nullptr;

    ImFont* bahnFont = nullptr;
    ImFont* segoeFont = nullptr;
    ImFont* monoFont = nullptr;
    ImFont* italicFont = nullptr;
    ImFont* titleFont = nullptr;

    lca::ui::AppRuntimeState state;
    lca::ui::StartupFlow startup;
    lca::ui::MainWindow mainWindow;
    lca::ui::SnowSystem mainSnow;
    lca::ui::SnowSystem mainSnowFg;
    lca::ui::SnowSystem ovSnow;
    lca::OverlayRenderer overlayRenderer;

    lca::ScreenCapture capture;
    lca::BoardRecognizer recognizer;
    lca::EngineManager engines;
    lca::AutoplayController autoplay;
    lca::FenBridgeServer bridge;

    // Region selector drag state
    bool draggingRegion = false;
    POINT dragStart{0, 0};
    POINT dragEnd{0, 0};

    // Cached style / window flag state (prevents per-frame Win32 churn & stutters)
    std::atomic<bool> styleDirty{true};
    bool lastLocked = false;
    BYTE lastAlphaByte = 245;

    // Debounce & FEN tracking state (guarded by recMutex)
    std::mutex recMutex;
    std::string pendingBoardKey;
    std::chrono::steady_clock::time_point pendingChangeTime;
    bool hasPendingAnalysis = false;
    bool hasPendingRect = false;
    lca::RectI pendingRect{};
    std::string lastAnalyzedFen;
    std::string lastBridgeFen;
    bool bridgeHasFlipped = false;
    bool bridgeFlipped = false;
    bool bridgeHasPlayingAs = false;
    lca::Side bridgePlayingAs = lca::Side::White;
    std::string lastClipboardFen;
    std::chrono::steady_clock::time_point lastClipboardCheck;

    // Cached SAN conversion keys (prevents legal move gen every frame)
    std::string lastPriSanKey;
    std::string lastSecSanKey;
    lca::EngineSnapshot cachedPriSnap;
    lca::EngineSnapshot cachedSecSnap;
};

AppContext* g_app = nullptr;

void createRtv(IDXGISwapChain* swap, ID3D11Device* dev, Microsoft::WRL::ComPtr<ID3D11RenderTargetView>& rtv) {
    rtv.Reset();
    if (!swap || !dev) return;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuf;
    if (SUCCEEDED(swap->GetBuffer(0, IID_PPV_ARGS(&backBuf)))) {
        dev->CreateRenderTargetView(backBuf.Get(), nullptr, &rtv);
    }
}

void uploadPreviewFrame(AppContext& app, const lca::CapturedFrame& lf) {
    if (!app.previewTex || !app.context || !lf.valid()) return;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(app.context->Map(app.previewTex.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)) && mapped.pData) {
        for (int y = 0; y < 160; ++y) {
            int sy = std::clamp((y * lf.height) / 160, 0, lf.height - 1);
            uint8_t* dstRow = static_cast<uint8_t*>(mapped.pData) + static_cast<size_t>(y) * mapped.RowPitch;
            for (int x = 0; x < 160; ++x) {
                int sx = std::clamp((x * lf.width) / 160, 0, lf.width - 1);
                size_t sIdx = (static_cast<size_t>(sy) * lf.width + sx) * 4;
                dstRow[x * 4 + 0] = lf.bgra[sIdx + 0];
                dstRow[x * 4 + 1] = lf.bgra[sIdx + 1];
                dstRow[x * 4 + 2] = lf.bgra[sIdx + 2];
                dstRow[x * 4 + 3] = 255;
            }
        }
        app.context->Unmap(app.previewTex.Get(), 0);
    }
}

void updateWindowFlags(AppContext& app, bool force = false) {
    auto& prof = lca::ConfigManager::instance().config().activeProfile();

    if (force || app.state.locked != app.lastLocked) {
        app.lastLocked = app.state.locked;
        LONG_PTR ex = GetWindowLongPtrW(app.hwndMain, GWL_EXSTYLE);
        ex |= WS_EX_LAYERED | WS_EX_TOPMOST;
        if (app.state.locked) ex |= WS_EX_TRANSPARENT;
        else ex &= ~WS_EX_TRANSPARENT;
        SetWindowLongPtrW(app.hwndMain, GWL_EXSTYLE, ex);
    }

    float opacity = prof.visual.overlayOpacity;
    if (prof.visual.autoFadeOnBoard && !prof.boardProfiles.empty()) {
        const auto& reg = prof.boardProfiles[std::clamp(prof.activeBoardProfileIdx, 0, static_cast<int>(prof.boardProfiles.size()) - 1)].region;
        POINT pt{};
        GetCursorPos(&pt);
        if (reg.contains(pt.x, pt.y)) {
            opacity = std::min(opacity, prof.visual.autoFadeOpacity);
        }
    }
    BYTE alpha = static_cast<BYTE>(std::clamp(opacity, 0.15f, 1.0f) * 255.0f);
    if (force || alpha != app.lastAlphaByte) {
        app.lastAlphaByte = alpha;
        SetLayeredWindowAttributes(app.hwndMain, 0, alpha, LWA_ALPHA);
    }

    if (force) {
        LONG_PTR ovEx = GetWindowLongPtrW(app.hwndOverlay, GWL_EXSTYLE);
        ovEx |= WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT;
        SetWindowLongPtrW(app.hwndOverlay, GWL_EXSTYLE, ovEx);
    }
}

void beginRegionSelection(AppContext& app) {
    app.state.selectingRegion = true;
    app.draggingRegion = false;
    ShowWindow(app.hwndMain, SW_HIDE);
    ShowWindow(app.hwndSelector, SW_SHOW);
    SetForegroundWindow(app.hwndSelector);
    SetFocus(app.hwndSelector);
    InvalidateRect(app.hwndSelector, nullptr, TRUE);
}

void endRegionSelection(AppContext& app, bool apply) {
    ReleaseCapture();
    app.draggingRegion = false;
    app.state.selectingRegion = false;
    ShowWindow(app.hwndSelector, SW_HIDE);
    if (apply) {
        int x1 = std::min(app.dragStart.x, app.dragEnd.x);
        int y1 = std::min(app.dragStart.y, app.dragEnd.y);
        int x2 = std::max(app.dragStart.x, app.dragEnd.x);
        int y2 = std::max(app.dragStart.y, app.dragEnd.y);
        if (x2 - x1 >= 64 && y2 - y1 >= 64) {
            auto& prof = lca::ConfigManager::instance().config().activeProfile();
            if (!prof.boardProfiles.empty()) {
                auto& bp = prof.boardProfiles[std::clamp(prof.activeBoardProfileIdx, 0, static_cast<int>(prof.boardProfiles.size()) - 1)];
                bp.region = {x1, y1, x2 - x1, y2 - y1};
                bp.sizePreset = 3;
                app.capture.setRegion(bp.region);
                lca::CapturedFrame crop;
                if (app.capture.captureOnce(bp.region, crop)) {
                    uploadPreviewFrame(app, crop);
                }
            }
        }
    }
    ShowWindow(app.hwndMain, SW_SHOW);
    SetForegroundWindow(app.hwndMain);
}

void updateStreamerAffinity(AppContext& app) {
    DWORD aff = app.state.streamerMode ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE;
    SetWindowDisplayAffinity(app.hwndMain, aff);
    SetWindowDisplayAffinity(app.hwndOverlay, aff);
}

LRESULT CALLBACK MainWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g_app && g_app->imguiMain) {
        ImGui::SetCurrentContext(g_app->imguiMain);
        if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;
    }

    switch (msg) {
        case WM_NCHITTEST: {
            if (!g_app || g_app->state.locked) return HTTRANSPARENT;
            POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ScreenToClient(hWnd, &pt);
            RECT rc{};
            GetClientRect(hWnd, &rc);
            int border = 6;
            if (pt.x < border && pt.y < border) return HTTOPLEFT;
            if (pt.x >= rc.right - border && pt.y < border) return HTTOPRIGHT;
            if (pt.x < border && pt.y >= rc.bottom - border) return HTBOTTOMLEFT;
            if (pt.x >= rc.right - border && pt.y >= rc.bottom - border) return HTBOTTOMRIGHT;
            if (pt.x < border) return HTLEFT;
            if (pt.x >= rc.right - border) return HTRIGHT;
            if (pt.y < border) return HTTOP;
            if (pt.y >= rc.bottom - border) return HTBOTTOM;
            // Custom title bar drag area (exclude 5 right-side icon buttons)
            if (pt.y < 42 && pt.x < rc.right - 196) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_SIZE: {
            if (g_app && g_app->mainSwap && wParam != SIZE_MINIMIZED) {
                UINT nw = LOWORD(lParam);
                UINT nh = HIWORD(lParam);
                if (nw > 0 && nh > 0) {
                    g_app->mainRtv.Reset();
                    g_app->mainSwap->ResizeBuffers(0, nw, nh, DXGI_FORMAT_UNKNOWN, 0);
                    createRtv(g_app->mainSwap.Get(), g_app->device.Get(), g_app->mainRtv);

                    RECT wr{};
                    GetWindowRect(hWnd, &wr);
                    auto& prof = lca::ConfigManager::instance().config().activeProfile();
                    prof.winX = wr.left;
                    prof.winY = wr.top;
                    prof.winW = wr.right - wr.left;
                    prof.winH = wr.bottom - wr.top;
                }
            }
            return 0;
        }
        case WM_MOVE: {
            if (g_app && !IsIconic(hWnd)) {
                RECT wr{};
                GetWindowRect(hWnd, &wr);
                auto& prof = lca::ConfigManager::instance().config().activeProfile();
                prof.winX = wr.left;
                prof.winY = wr.top;
            }
            return 0;
        }
        case WM_DISPLAYCHANGE: {
            if (g_app && g_app->hwndOverlay && g_app->ovSwap) {
                int vL = GetSystemMetrics(SM_XVIRTUALSCREEN);
                int vT = GetSystemMetrics(SM_YVIRTUALSCREEN);
                int vW = std::max(1280, GetSystemMetrics(SM_CXVIRTUALSCREEN));
                int vH = std::max(720, GetSystemMetrics(SM_CYVIRTUALSCREEN));
                SetWindowPos(g_app->hwndOverlay, HWND_TOPMOST, vL, vT, vW, vH, SWP_NOACTIVATE);
                g_app->ovRtv.Reset();
                g_app->ovSwap->ResizeBuffers(0, static_cast<UINT>(vW), static_cast<UINT>(vH), DXGI_FORMAT_UNKNOWN, 0);
                createRtv(g_app->ovSwap.Get(), g_app->device.Get(), g_app->ovRtv);
            }
            return 0;
        }
        case WM_CLOSE:
            if (g_app) g_app->state.wantsExit = true;
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

LRESULT CALLBACK OverlayWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

LRESULT CALLBACK SelectorWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (!g_app) return DefWindowProcW(hWnd, msg, wParam, lParam);
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_LBUTTONDOWN: {
            g_app->draggingRegion = true;
            GetCursorPos(&g_app->dragStart);
            g_app->dragEnd = g_app->dragStart;
            SetCapture(hWnd);
            InvalidateRect(hWnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSEMOVE: {
            if (g_app->draggingRegion) {
                GetCursorPos(&g_app->dragEnd);
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            if (g_app->draggingRegion) {
                GetCursorPos(&g_app->dragEnd);
                endRegionSelection(*g_app, true);
            }
            return 0;
        }
        case WM_RBUTTONDOWN:
        case WM_KEYDOWN: {
            if (msg == WM_RBUTTONDOWN || wParam == VK_ESCAPE) {
                endRegionSelection(*g_app, false);
            }
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hWnd, &ps);
            RECT rc{};
            GetClientRect(hWnd, &rc);
            HBRUSH bgBrush = CreateSolidBrush(RGB(10, 10, 14));
            FillRect(hdc, &rc, bgBrush);
            DeleteObject(bgBrush);

            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(244, 244, 248));
            const wchar_t* hint = L"Click and drag over the chess board  (Esc or Right-Click to cancel)";
            TextOutW(hdc, 40, 40, hint, lstrlenW(hint));

            if (g_app->draggingRegion) {
                int vLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
                int vTop  = GetSystemMetrics(SM_YVIRTUALSCREEN);
                int x1 = std::min(g_app->dragStart.x, g_app->dragEnd.x) - vLeft;
                int y1 = std::min(g_app->dragStart.y, g_app->dragEnd.y) - vTop;
                int x2 = std::max(g_app->dragStart.x, g_app->dragEnd.x) - vLeft;
                int y2 = std::max(g_app->dragStart.y, g_app->dragEnd.y) - vTop;

                RECT sel{x1, y1, x2, y2};
                HBRUSH selFill = CreateSolidBrush(RGB(52, 54, 62));
                FillRect(hdc, &sel, selFill);
                DeleteObject(selFill);

                HPEN pen = CreatePen(PS_SOLID, 2, RGB(244, 244, 248));
                HGDIOBJ oldPen = SelectObject(hdc, pen);
                HGDIOBJ oldBr  = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, x1, y1, x2, y2);
                SelectObject(hdc, oldBr);
                SelectObject(hdc, oldPen);
                DeleteObject(pen);

                wchar_t dimBuf[64]{};
                wsprintfW(dimBuf, L"%d x %d", x2 - x1, y2 - y1);
                TextOutW(hdc, x1 + 6, std::max(8, y1 - 22), dimBuf, lstrlenW(dimBuf));
            }
            EndPaint(hWnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

ImFont* loadEmbeddedFont(ImGuiIO& io, HINSTANCE hInst, int resId, float pxSize) {
    HRSRC hRes = FindResourceW(hInst, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!hRes) return nullptr;
    HGLOBAL hMem = LoadResource(hInst, hRes);
    if (!hMem) return nullptr;
    void* ptr = LockResource(hMem);
    DWORD sz = SizeofResource(hInst, hRes);
    if (!ptr || sz == 0) return nullptr;
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    cfg.OversampleH = 3;
    cfg.OversampleV = 2;
    cfg.PixelSnapH = false;
    return io.Fonts->AddFontFromMemoryTTF(ptr, static_cast<int>(sz), pxSize, &cfg);
}

std::string buildSanCacheKey(const lca::EngineSnapshot& s, const std::string& fen) {
    return fen + "|" + std::to_string(s.depth) + "|" + s.bestMoveUci + "|" + std::to_string(s.lines.size());
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    wchar_t exePathBuf[MAX_PATH]{};
    if (GetModuleFileNameW(nullptr, exePathBuf, MAX_PATH) > 0) {
        fs::path exeDir = fs::path(exePathBuf).parent_path();
        std::error_code ec;
        fs::current_path(exeDir, ec);
    }

    AppContext app;
    g_app = &app;

    lca::Logger::instance().init("logs");
    LCA_LOG_INFO("Main", "Starting Lunar Chess Assist v1.1");

    WNDCLASSEXW wcMain{sizeof(wcMain), CS_CLASSDC, MainWndProc, 0, 0, hInstance, nullptr, LoadCursorW(nullptr, IDC_ARROW), nullptr, nullptr, L"LCA_MainWnd", nullptr};
    RegisterClassExW(&wcMain);

    WNDCLASSEXW wcOv{sizeof(wcOv), CS_CLASSDC, OverlayWndProc, 0, 0, hInstance, nullptr, LoadCursorW(nullptr, IDC_CROSS), nullptr, nullptr, L"LCA_OverlayWnd", nullptr};
    RegisterClassExW(&wcOv);

    WNDCLASSEXW wcSel{sizeof(wcSel), CS_HREDRAW | CS_VREDRAW, SelectorWndProc, 0, 0, hInstance, nullptr, LoadCursorW(nullptr, IDC_CROSS), nullptr, nullptr, L"LCA_SelectorWnd", nullptr};
    RegisterClassExW(&wcSel);

    int vLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int vTop  = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vW    = std::max(1280, GetSystemMetrics(SM_CXVIRTUALSCREEN));
    int vH    = std::max(720, GetSystemMetrics(SM_CYVIRTUALSCREEN));

    app.hwndSelector = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
        L"LCA_SelectorWnd", L"LCA Region Selector", WS_POPUP,
        vLeft, vTop, vW, vH, nullptr, nullptr, hInstance, nullptr);
    SetLayeredWindowAttributes(app.hwndSelector, 0, 120, LWA_ALPHA);

    app.hwndOverlay = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"LCA_OverlayWnd", L"LCA Overlay", WS_POPUP,
        vLeft, vTop, vW, vH, nullptr, nullptr, hInstance, nullptr);
    SetLayeredWindowAttributes(app.hwndOverlay, RGB(0, 0, 0), 255, LWA_COLORKEY);

    app.hwndMain = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED,
        L"LCA_MainWnd", L"Lunar Chess Assist", WS_POPUP,
        lca::defaults::kDefaultWinX, lca::defaults::kDefaultWinY,
        lca::defaults::kDefaultWinW, lca::defaults::kDefaultWinH,
        nullptr, nullptr, hInstance, nullptr);

    D3D_FEATURE_LEVEL fl;
    UINT createFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createFlags, nullptr, 0,
                                 D3D11_SDK_VERSION, &app.device, &fl, &app.context))) {
        MessageBoxW(nullptr, L"Failed to initialize Direct3D 11.", L"Lunar Chess Assist", MB_ICONERROR);
        return 1;
    }

    Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDev;
    app.device.As(&dxgiDev);
    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    dxgiDev->GetAdapter(&adapter);
    Microsoft::WRL::ComPtr<IDXGIFactory> factory;
    adapter->GetParent(IID_PPV_ARGS(&factory));

    auto createSwap = [&](HWND hw, int w, int h, Microsoft::WRL::ComPtr<IDXGISwapChain>& swap, Microsoft::WRL::ComPtr<ID3D11RenderTargetView>& rtv) {
        DXGI_SWAP_CHAIN_DESC sd{};
        sd.BufferCount = 2;
        sd.BufferDesc.Width = static_cast<UINT>(w);
        sd.BufferDesc.Height = static_cast<UINT>(h);
        sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hw;
        sd.SampleDesc.Count = 1;
        sd.Windowed = TRUE;
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        factory->CreateSwapChain(app.device.Get(), &sd, &swap);
        createRtv(swap.Get(), app.device.Get(), rtv);
    };

    createSwap(app.hwndMain, lca::defaults::kDefaultWinW, lca::defaults::kDefaultWinH, app.mainSwap, app.mainRtv);
    createSwap(app.hwndOverlay, vW, vH, app.ovSwap, app.ovRtv);

    // 160x160 dynamic preview texture for Board tab
    {
        D3D11_TEXTURE2D_DESC ptd{};
        ptd.Width = 160;
        ptd.Height = 160;
        ptd.MipLevels = 1;
        ptd.ArraySize = 1;
        ptd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        ptd.SampleDesc.Count = 1;
        ptd.Usage = D3D11_USAGE_DYNAMIC;
        ptd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        ptd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (SUCCEEDED(app.device->CreateTexture2D(&ptd, nullptr, &app.previewTex))) {
            app.device->CreateShaderResourceView(app.previewTex.Get(), nullptr, &app.previewSrv);
            app.mainWindow.setBoardPreviewSrv(app.previewSrv.Get());
        }
    }

    IMGUI_CHECKVERSION();
    app.imguiMain = ImGui::CreateContext();
    ImGui::SetCurrentContext(app.imguiMain);
    ImGui::GetIO().IniFilename = nullptr;
    ImGui_ImplWin32_Init(app.hwndMain);
    ImGui_ImplDX11_Init(app.device.Get(), app.context.Get());

    app.imguiOv = ImGui::CreateContext();
    ImGui::SetCurrentContext(app.imguiOv);
    ImGui::GetIO().IniFilename = nullptr;
    ImGui_ImplWin32_Init(app.hwndOverlay);
    ImGui_ImplDX11_Init(app.device.Get(), app.context.Get());

    // Load embedded high-DPI oversampled fonts
    {
        ImGui::SetCurrentContext(app.imguiMain);
        ImGuiIO& io = ImGui::GetIO();
        app.startup.advanceLoadingStep(0.35f, "Loading embedded fonts...");

        app.bahnFont   = loadEmbeddedFont(io, hInstance, 104, 16.5f);
        app.segoeFont  = loadEmbeddedFont(io, hInstance, 101, 16.5f);
        app.monoFont   = loadEmbeddedFont(io, hInstance, 102, 13.5f);
        app.italicFont = loadEmbeddedFont(io, hInstance, 103, 15.5f);
        app.titleFont  = loadEmbeddedFont(io, hInstance, 104, 22.0f);

        if (!app.bahnFont) app.bahnFont = app.segoeFont ? app.segoeFont : io.Fonts->AddFontDefault();
        if (!app.segoeFont) app.segoeFont = app.bahnFont;
        if (!app.monoFont) app.monoFont = io.Fonts->AddFontDefault();
        if (!app.italicFont) app.italicFont = app.segoeFont;
        if (!app.titleFont) app.titleFont = app.bahnFont;

        app.startup.setFontPointers(app.bahnFont, app.monoFont, app.italicFont);
        app.mainWindow.setFonts(app.bahnFont, app.segoeFont, app.monoFont, app.italicFont, app.titleFont);

        ImGui::SetCurrentContext(app.imguiOv);
        ImGuiIO& ovIo = ImGui::GetIO();
        if (!loadEmbeddedFont(ovIo, hInstance, 104, 15.0f)) {
            if (!loadEmbeddedFont(ovIo, hInstance, 101, 15.0f)) {
                ovIo.Fonts->AddFontDefault();
            }
        }
        ImGui::SetCurrentContext(app.imguiMain);
    }

    std::thread initThread([&]() {
        app.startup.advanceLoadingStep(0.20f, "Loading configuration...");
        lca::ConfigManager::instance().load("lca_config.json");
        auto& cfg = lca::ConfigManager::instance().config();
        auto& prof = cfg.activeProfile();

        SetWindowPos(app.hwndMain, HWND_TOPMOST, prof.winX, prof.winY, prof.winW, prof.winH, SWP_NOACTIVATE);
        app.capture.setBackendType(prof.captureBackend);
        app.capture.setFps(prof.captureFps);
        if (!prof.boardProfiles.empty()) {
            const auto& bp = prof.boardProfiles[std::clamp(prof.activeBoardProfileIdx, 0, static_cast<int>(prof.boardProfiles.size()) - 1)];
            app.capture.setRegion(bp.region);
            app.recognizer.loadPieceSet("piece_sets", bp.pieceSetName);
        }

        app.startup.advanceLoadingStep(0.55f, "Locating /engines...");
        app.engines.scanEnginesFolder("engines");

        if (prof.primaryEngineId.empty() && !app.engines.discoveredEngines().empty()) {
            prof.primaryEngineId = app.engines.discoveredEngines().front().id;
        }

        if (!prof.primaryEngineId.empty()) {
            app.startup.advanceLoadingStep(0.75f, "Spawning engine process...");
            app.startup.advanceLoadingStep(0.90f, "Handshaking over UCI...");
            app.engines.startPrimary(prof.primaryEngineId, prof.engineConfigs[prof.primaryEngineId]);
        }

        app.styleDirty.store(true);
        app.startup.finishLoading(cfg.dontShowGreetingAgain);
    });

    app.mainWindow.setCallbacks(
        [&]() { updateWindowFlags(app, true); },
        [&]() { updateStreamerAffinity(app); },
        [&]() { app.styleDirty.store(true); updateWindowFlags(app, true); },
        [&]() { beginRegionSelection(app); },
        [&](const lca::CapturedFrame& f) { uploadPreviewFrame(app, f); },
        [&]() { ShowWindow(app.hwndMain, SW_MINIMIZE); },
        [&]() { app.state.wantsExit = true; }
    );

    auto& hk = lca::HotkeyManager::instance();
    hk.setBindings(lca::ConfigManager::instance().config().activeProfile().hotkeys);
    hk.setAnyKeyCallback([&](UINT) {
        // Stop autoplay immediately on ANY physical key press
        app.autoplay.emergencyStop();
    });
    hk.setActionCallback([&](lca::HotkeyAction act) {
        auto& prof = lca::ConfigManager::instance().config().activeProfile();
        switch (act) {
            case lca::HotkeyAction::ToggleLock:
                app.state.locked = !app.state.locked;
                updateWindowFlags(app, true);
                break;
            case lca::HotkeyAction::ToggleOverlay:
                app.state.overlayVisible = !app.state.overlayVisible;
                ShowWindow(app.hwndMain, app.state.overlayVisible ? SW_SHOW : SW_HIDE);
                ShowWindow(app.hwndOverlay, app.state.overlayVisible ? SW_SHOWNA : SW_HIDE);
                break;
            case lca::HotkeyAction::ToggleAnalysis:
                app.state.analysisActive = !app.state.analysisActive;
                if (!app.state.analysisActive) {
                    app.engines.stopSearch();
                } else if (!prof.primaryEngineId.empty()) {
                    if (!app.engines.primaryClient().isRunning()) {
                        app.engines.startPrimaryAsync(prof.primaryEngineId, prof.engineConfigs[prof.primaryEngineId]);
                    } else {
                        const auto* secCfg = (prof.comparisonMode && !prof.secondaryEngineId.empty())
                            ? &prof.engineConfigs[prof.secondaryEngineId] : nullptr;
                        app.engines.analyzePosition(app.state.currentBoard.toFen(), prof.primaryEngineId,
                                                    prof.engineConfigs[prof.primaryEngineId],
                                                    prof.comparisonMode, prof.secondaryEngineId, secCfg);
                    }
                }
                break;
            case lca::HotkeyAction::ToggleAutoplay: {
                bool nextAp = !app.autoplay.isEnabled();
                app.autoplay.setEnabled(nextAp);
                if (nextAp) ShowWindow(app.hwndMain, SW_MINIMIZE);
                break;
            }
            case lca::HotkeyAction::ToggleStreamer:
                app.state.streamerMode = !app.state.streamerMode;
                updateStreamerAffinity(app);
                break;
            case lca::HotkeyAction::RevealPuzzle:
                app.state.puzzleRevealed = !app.state.puzzleRevealed;
                break;
            case lca::HotkeyAction::ExitApp:
                app.state.wantsExit = true;
                break;
            default: break;
        }
    });
    hk.installHook();

    app.capture.setFrameCallback([&](const lca::CapturedFrame& frame) {
        auto& prof = lca::ConfigManager::instance().config().activeProfile();
        if (prof.inputMode != 0 || prof.boardProfiles.empty()) return;
        const auto& bp = prof.boardProfiles[std::clamp(prof.activeBoardProfileIdx, 0, static_cast<int>(prof.boardProfiles.size()) - 1)];

        lca::BoardState prevCopy;
        {
            std::lock_guard<std::mutex> lock(app.recMutex);
            prevCopy = app.state.currentBoard;
        }

        auto rec = app.recognizer.recognize(
            frame,
            bp.autoDetectOrientation,
            bp.manualFlipped,
            bp.autoInferSideToMove,
            bp.manualSideToMove == 0 ? lca::Side::White : lca::Side::Black,
            &prevCopy);

        std::lock_guard<std::mutex> lock(app.recMutex);
        app.state.lastRecognition = rec;
        if (!rec.valid || !rec.hasBothKings) return;
        std::string key = rec.fen;
        if (key != app.pendingBoardKey) {
            app.pendingBoardKey = key;
            app.pendingChangeTime = std::chrono::steady_clock::now();
            app.hasPendingAnalysis = true;
        }
    });
    app.capture.start();

    app.bridge.setUpdateCallback([&](const lca::BridgeUpdate& upd) {
        auto& prof = lca::ConfigManager::instance().config().activeProfile();
        if (prof.inputMode != 1) return;
        std::lock_guard<std::mutex> lock(app.recMutex);
        if (upd.hasRect) {
            app.pendingRect = upd.rect;
            app.hasPendingRect = true;
        }
        if (upd.hasFlipped) {
            app.bridgeHasFlipped = true;
            app.bridgeFlipped = upd.flipped;
            app.state.lastRecognition.flipped = upd.flipped;
        }
        if (upd.hasPlayingAs) {
            app.bridgeHasPlayingAs = true;
            app.bridgePlayingAs = upd.playingAs;
        }
        if (upd.fen != app.lastBridgeFen) {
            app.lastBridgeFen = upd.fen;
            lca::BoardState b;
            if (b.setFromFen(upd.fen)) {
                app.state.lastRecognition.board = b;
                app.state.lastRecognition.fen = upd.fen;
                app.state.lastRecognition.valid = true;
                app.state.lastRecognition.hasBothKings = true;
                app.state.lastRecognition.statusNote = "Synced from " + upd.site;
                app.pendingBoardKey = upd.fen;
                app.pendingChangeTime = std::chrono::steady_clock::now();
                app.hasPendingAnalysis = true;
            }
        }
    });
    app.bridge.start(27182);

    ShowWindow(app.hwndOverlay, SW_SHOWNA);
    ShowWindow(app.hwndMain, SW_SHOW);
    updateWindowFlags(app, true);
    updateStreamerAffinity(app);

    MSG msg{};
    auto prevTime = std::chrono::steady_clock::now();
    bool running = true;

    while (running && !app.state.wantsExit) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) running = false;
        }
        if (!running) break;

        auto now = std::chrono::steady_clock::now();
        float dt = std::clamp(std::chrono::duration<float>(now - prevTime).count(), 0.001f, 0.05f);
        prevTime = now;

        auto& cfg = lca::ConfigManager::instance().config();
        auto& prof = cfg.activeProfile();

        // Clipboard Live polling
        if (prof.inputMode == 2) {
            auto clipElapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - app.lastClipboardCheck).count();
            if (clipElapsed >= 200) {
                app.lastClipboardCheck = now;
                std::string clipFen;
                if (lca::FenBridgeServer::pollClipboardFen(clipFen) && clipFen != app.lastClipboardFen) {
                    app.lastClipboardFen = clipFen;
                    lca::BoardState b;
                    if (b.setFromFen(clipFen)) {
                        std::lock_guard<std::mutex> lock(app.recMutex);
                        app.state.lastRecognition.board = b;
                        app.state.lastRecognition.fen = clipFen;
                        app.state.lastRecognition.valid = true;
                        app.state.lastRecognition.hasBothKings = true;
                        app.pendingBoardKey = clipFen;
                        app.pendingChangeTime = now;
                        app.hasPendingAnalysis = true;
                    }
                }
            }
        }

        // Apply bridge rect + debounced board updates safely on UI thread
        bool recFlipped = false;
        {
            std::lock_guard<std::mutex> lock(app.recMutex);
            if (app.hasPendingRect && !prof.boardProfiles.empty()) {
                app.hasPendingRect = false;
                auto& bp = prof.boardProfiles[std::clamp(prof.activeBoardProfileIdx, 0, static_cast<int>(prof.boardProfiles.size()) - 1)];
                bp.region = app.pendingRect;
                bp.sizePreset = 3;
            }
            recFlipped = app.state.lastRecognition.flipped;

            if (app.hasPendingAnalysis) {
                int effDebounce = (prof.inputMode == 0) ? prof.debounceMs : 0;
                auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - app.pendingChangeTime).count();
                if (elapsedMs >= effDebounce) {
                    app.hasPendingAnalysis = false;
                    app.state.currentBoard = app.state.lastRecognition.board;
                    std::string fen = app.state.currentBoard.toFen();
                    if (fen != app.lastAnalyzedFen) {
                        app.lastAnalyzedFen = fen;
                        app.state.puzzleRevealed = false;
                        app.state.lastPosReport = lca::Analyzer::analyzePosition(app.state.currentBoard, prof.analysis);
                        if (app.state.analysisActive && !prof.primaryEngineId.empty()) {
                            if (!app.engines.primaryClient().isRunning()) {
                                app.engines.startPrimaryAsync(prof.primaryEngineId, prof.engineConfigs[prof.primaryEngineId]);
                            } else {
                                const auto* secCfg = (prof.comparisonMode && !prof.secondaryEngineId.empty())
                                    ? &prof.engineConfigs[prof.secondaryEngineId] : nullptr;
                                app.engines.analyzePosition(fen, prof.primaryEngineId,
                                                            prof.engineConfigs[prof.primaryEngineId],
                                                            prof.comparisonMode, prof.secondaryEngineId, secCfg);
                            }
                        }
                    }
                }
            }
        }

        if (prof.visual.autoFadeOnBoard) {
            updateWindowFlags(app, false);
        }

        // Cached SAN conversion (eliminates per-frame legal move generation stutter)
        std::string curFen = app.state.currentBoard.toFen();
        auto rawPri = app.engines.primarySnapshot();
        std::string priKey = buildSanCacheKey(rawPri, curFen);
        if (priKey != app.lastPriSanKey) {
            app.lastPriSanKey = priKey;
            app.cachedPriSnap = rawPri;
            lca::EngineManager::populateSan(app.cachedPriSnap, app.state.currentBoard);
            if (!app.cachedPriSnap.searching && !app.cachedPriSnap.lines.empty()) {
                const auto& top = app.cachedPriSnap.lines[0];
                lca::EvalGraphPoint pt;
                pt.ply = static_cast<int>(app.state.evalHistory.size()) + 1;
                pt.isMate = top.isMate;
                pt.mateIn = top.mateIn;
                pt.evalPawns = top.isMate ? (top.mateIn >= 0 ? 10.0f : -10.0f) : (top.scoreCp / 100.0f);
                if (app.state.evalHistory.size() > 160) app.state.evalHistory.erase(app.state.evalHistory.begin());
                app.state.evalHistory.push_back(pt);
            }
        } else {
            app.cachedPriSnap.searching = rawPri.searching;
            app.cachedPriSnap.running = rawPri.running;
            app.cachedPriSnap.nps = rawPri.nps;
            app.cachedPriSnap.timeMs = rawPri.timeMs;
            app.cachedPriSnap.hashfull = rawPri.hashfull;
        }

        if (prof.comparisonMode) {
            auto rawSec = app.engines.secondarySnapshot();
            std::string secKey = buildSanCacheKey(rawSec, curFen);
            if (secKey != app.lastSecSanKey) {
                app.lastSecSanKey = secKey;
                app.cachedSecSnap = rawSec;
                lca::EngineManager::populateSan(app.cachedSecSnap, app.state.currentBoard);
            }
        }

        bool boardFlipped = false;
        lca::RectI boardReg{};
        if (!prof.boardProfiles.empty()) {
            const auto& bp = prof.boardProfiles[std::clamp(prof.activeBoardProfileIdx, 0, static_cast<int>(prof.boardProfiles.size()) - 1)];
            boardFlipped = bp.autoDetectOrientation ? recFlipped : bp.manualFlipped;
            boardReg = bp.region;
        }

        if (app.autoplay.isEnabled() && app.state.analysisActive && !app.cachedPriSnap.bestMoveUci.empty() && boardReg.valid()) {
            lca::Side playerSide = app.bridgeHasPlayingAs
                ? app.bridgePlayingAs
                : (boardFlipped ? lca::Side::Black : lca::Side::White);
            app.autoplay.triggerMoveIfReady(
                app.state.currentBoard, curFen,
                app.cachedPriSnap, boardReg, boardFlipped, playerSide, prof.autoplay);
        }

        // Update live preview texture when continuous capture delivers a new frame
        if (app.previewTex && app.capture.isEnabled()) {
            auto lf = app.capture.latestFrame();
            if (lf.valid() && lf.timestampMs != app.lastPreviewTs) {
                app.lastPreviewTs = lf.timestampMs;
                uploadPreviewFrame(app, lf);
            }
        }

        // 1. Render Main Window (skip when minimized to save CPU/GPU)
        if (!IsIconic(app.hwndMain) && IsWindowVisible(app.hwndMain)) {
            ImGui::SetCurrentContext(app.imguiMain);
            if (app.styleDirty.exchange(false)) {
                lca::ui::applyImGuiStyle(prof.visual);
            }
            auto pal = lca::ui::getPalette(prof.visual);

            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();

            ImFont* activeUiFont = (prof.visual.fontStyle == lca::FontStyle::Bahnschrift) ? app.bahnFont : app.segoeFont;
            if (activeUiFont) ImGui::PushFont(activeUiFont);

            RECT rcMain{};
            GetClientRect(app.hwndMain, &rcMain);
            ImVec2 winSz(static_cast<float>(rcMain.right), static_cast<float>(rcMain.bottom));

            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(winSz);
            ImGui::Begin("##LCAMain", nullptr,
                         ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                         ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                         ImGuiWindowFlags_NoBringToFrontOnFocus);

            if (prof.visual.snowflakeEffect) {
                app.mainSnow.updateAndDraw(ImGui::GetBackgroundDrawList(), ImVec2(0, 0), winSz, dt,
                                           prof.visual.snowIntensity, pal.isChristmas, true);
            }

            if (app.startup.stage() != lca::ui::StartupStage::Done) {
                app.startup.render(winSz, pal, cfg, dt, [&]() {
                    lca::ConfigManager::instance().save(lca::ConfigManager::instance().configPath());
                });
            } else {
                app.mainWindow.render(cfg, app.state, app.capture, app.recognizer, app.engines, app.autoplay, app.bridge, pal);
            }

            if (prof.visual.snowflakeEffect) {
                app.mainSnowFg.updateAndDraw(ImGui::GetForegroundDrawList(), ImVec2(0, 0), winSz, dt,
                                             prof.visual.snowIntensity * 0.45f, pal.isChristmas, true);
            }

            ImGui::End();
            if (activeUiFont) ImGui::PopFont();

            ImGui::Render();
            const float clearMain[4] = {pal.bg.x, pal.bg.y, pal.bg.z, 1.0f};
            app.context->OMSetRenderTargets(1, app.mainRtv.GetAddressOf(), nullptr);
            app.context->ClearRenderTargetView(app.mainRtv.Get(), clearMain);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            app.mainSwap->Present(1, 0);
        }

        // 2. Render Transparent Overlay Window
        ImGui::SetCurrentContext(app.imguiOv);
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        ImDrawList* ovDl = ImGui::GetBackgroundDrawList();
        ovDl->Flags |= ImDrawListFlags_AntiAliasedLines | ImDrawListFlags_AntiAliasedLinesUseTex | ImDrawListFlags_AntiAliasedFill;

        if (prof.visual.snowflakeEffect && prof.visual.snowOnOverlay && app.state.overlayVisible) {
            app.ovSnow.updateAndDraw(ovDl, ImVec2(0, 0), ImVec2(static_cast<float>(vW), static_cast<float>(vH)),
                                     dt, prof.visual.snowIntensity * 0.7f,
                                     prof.visual.theme == lca::ThemeVariant::Christmas, false);
        }

        if (boardReg.valid()) {
            lca::RectI localReg = boardReg;
            localReg.x -= vLeft;
            localReg.y -= vTop;
            bool infMode = false;
            if (!prof.primaryEngineId.empty()) {
                auto it = prof.engineConfigs.find(prof.primaryEngineId);
                if (it != prof.engineConfigs.end()) infMode = it->second.infiniteMode;
            }
            app.overlayRenderer.render(
                ovDl, localReg, boardFlipped, app.cachedPriSnap, app.cachedSecSnap, prof.comparisonMode, infMode,
                app.state.lastPosReport, prof.visual, prof.analysis,
                app.state.analysisActive, app.state.overlayVisible, app.state.puzzleRevealed, dt);
        }

        ImGui::Render();
        const float clearOv[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        app.context->OMSetRenderTargets(1, app.ovRtv.GetAddressOf(), nullptr);
        app.context->ClearRenderTargetView(app.ovRtv.Get(), clearOv);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        app.ovSwap->Present(1, 0);

        if (IsIconic(app.hwndMain)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    }

    LCA_LOG_INFO("Main", "Exiting main loop, beginning shutdown");
    if (initThread.joinable()) initThread.join();
    lca::ConfigManager::instance().save(lca::ConfigManager::instance().configPath());

    g_app = nullptr;

    app.autoplay.emergencyStop();
    app.bridge.stop();
    app.capture.stop();
    app.engines.stopAll();
    hk.uninstallHook();

    if (app.hwndSelector) { DestroyWindow(app.hwndSelector); app.hwndSelector = nullptr; }
    if (app.hwndOverlay)  { DestroyWindow(app.hwndOverlay);  app.hwndOverlay  = nullptr; }
    if (app.hwndMain)     { DestroyWindow(app.hwndMain);     app.hwndMain     = nullptr; }

    if (app.imguiOv) {
        ImGui::SetCurrentContext(app.imguiOv);
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext(app.imguiOv);
        app.imguiOv = nullptr;
    }
    if (app.imguiMain) {
        ImGui::SetCurrentContext(app.imguiMain);
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext(app.imguiMain);
        app.imguiMain = nullptr;
    }

    app.previewSrv.Reset();
    app.previewTex.Reset();
    app.ovRtv.Reset();
    app.ovSwap.Reset();
    app.mainRtv.Reset();
    app.mainSwap.Reset();
    app.context.Reset();
    app.device.Reset();

    return 0;
}
