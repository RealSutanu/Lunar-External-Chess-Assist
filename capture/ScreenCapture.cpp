#include "capture/ScreenCapture.hpp"
#include "capture/DxgiCapture.hpp"
#include "capture/WgcCapture.hpp"
#include "core/Logger.hpp"

#include <windows.h>
#include <chrono>
#include <algorithm>

namespace lca {

ScreenCapture::~ScreenCapture() {
    stop();
}

void ScreenCapture::start() {
    if (running_.exchange(true)) return;
    thread_ = std::thread(&ScreenCapture::workerLoop, this);
}

void ScreenCapture::stop() {
    running_.store(false);
    if (thread_.joinable()) {
        thread_.join();
    }
}

void ScreenCapture::setEnabled(bool enabled) {
    enabled_.store(enabled);
}

void ScreenCapture::setBackendType(CaptureBackendType type) {
    if (backendType_.exchange(type) != type) {
        backendDirty_.store(true);
    }
}

void ScreenCapture::setRegion(const RectI& region) {
    std::lock_guard<std::mutex> lock(regionMutex_);
    region_ = region;
}

void ScreenCapture::setFps(int fps) {
    fps_.store(std::clamp(fps, 1, 30));
}

void ScreenCapture::setFrameCallback(std::function<void(const CapturedFrame&)> cb) {
    std::lock_guard<std::mutex> lock(cbMutex_);
    onFrame_ = std::move(cb);
}

CapturedFrame ScreenCapture::latestFrame() const {
    std::lock_guard<std::mutex> lock(frameMutex_);
    return latest_;
}

std::unique_ptr<ICaptureBackend> ScreenCapture::createBackend(CaptureBackendType type) {
    if (type == CaptureBackendType::WGC) {
        return std::make_unique<WgcCapture>();
    }
    return std::make_unique<DxgiCapture>();
}

static bool captureGdiRegion(const RectI& region, CapturedFrame& out) {
    if (!region.valid()) return false;
    HDC hScreen = GetDC(nullptr);
    if (!hScreen) return false;
    HDC hMem = CreateCompatibleDC(hScreen);
    HBITMAP hBmp = hMem ? CreateCompatibleBitmap(hScreen, region.w, region.h) : nullptr;
    bool ok = false;
    if (hMem && hBmp) {
        HGDIOBJ old = SelectObject(hMem, hBmp);
        if (BitBlt(hMem, 0, 0, region.w, region.h, hScreen, region.x, region.y, SRCCOPY | CAPTUREBLT)) {
            BITMAPINFO bmi{};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = region.w;
            bmi.bmiHeader.biHeight = -region.h;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;
            out.width = region.w;
            out.height = region.h;
            out.bgra.resize(static_cast<size_t>(region.w) * region.h * 4);
            if (GetDIBits(hMem, hBmp, 0, static_cast<UINT>(region.h), out.bgra.data(), &bmi, DIB_RGB_COLORS)) {
                out.timestampMs = static_cast<uint64_t>(
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now().time_since_epoch()).count());
                ok = true;
            }
        }
        SelectObject(hMem, old);
    }
    if (hBmp) DeleteObject(hBmp);
    if (hMem) DeleteDC(hMem);
    ReleaseDC(nullptr, hScreen);
    return ok;
}

bool ScreenCapture::captureOnce(const RectI& region, CapturedFrame& out) {
    if (!region.valid()) return false;

    // For large/full-screen grabs (e.g. auto-detect across monitors), GDI BitBlt is instant,
    // supports spanning multiple monitors, and never conflicts with an active WGC/DXGI session.
    int priW = GetSystemMetrics(SM_CXSCREEN);
    int priH = GetSystemMetrics(SM_CYSCREEN);
    if (region.w >= priW - 40 && region.h >= priH - 40) {
        return captureGdiRegion(region, out);
    }

    if (enabled_.load()) {
        CapturedFrame cur = latestFrame();
        if (cur.valid() && cur.width == region.w && cur.height == region.h) {
            out = std::move(cur);
            return true;
        }
    }

    // Fast reliable GDI fallback first when live stream isn't running so single-shot
    // calibration / Scan Now is instant (<15ms) and never stalls 500ms waiting on WGC.
    if (captureGdiRegion(region, out)) {
        return true;
    }

    auto backend = createBackend(backendType_.load());
    if (backend->init()) {
        for (int attempt = 0; attempt < 12; ++attempt) {
            if (backend->captureRegion(region, out) && out.valid()) {
                backend->shutdown();
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        backend->shutdown();
    }
    return false;
}

void ScreenCapture::workerLoop() {
    std::unique_ptr<ICaptureBackend> backend;
    CapturedFrame frame;
    int failCount = 0;

    while (running_.load()) {
        if (!enabled_.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        if (backendDirty_.exchange(false) || !backend) {
            if (backend) backend->shutdown();
            backend = createBackend(backendType_.load());
            if (!backend->init()) {
                ++failCount;
                if (failCount <= 3 || (failCount % 10) == 0) {
                    LCA_LOG_WARN("ScreenCapture", "Capture backend init failed, falling back to GDI...");
                }
                backend.reset();
            } else {
                failCount = 0;
            }
        }

        RectI reg;
        {
            std::lock_guard<std::mutex> lock(regionMutex_);
            reg = region_;
        }

        auto t0 = std::chrono::steady_clock::now();
        bool gotFrame = false;
        try {
            if (reg.valid()) {
                if (backend && backend->captureRegion(reg, frame) && frame.valid()) {
                    gotFrame = true;
                } else if (captureGdiRegion(reg, frame) && frame.valid()) {
                    gotFrame = true;
                }
            }
            if (gotFrame) {
                {
                    std::lock_guard<std::mutex> lock(frameMutex_);
                    latest_ = frame;
                }
                std::function<void(const CapturedFrame&)> cb;
                {
                    std::lock_guard<std::mutex> lock(cbMutex_);
                    cb = onFrame_;
                }
                if (cb) cb(frame);
            }
        } catch (...) {
            LCA_LOG_WARN("ScreenCapture", "Capture frame exception recovered, resetting backend");
            backendDirty_.store(true);
        }

        int intervalMs = 1000 / std::max(1, fps_.load());
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - t0).count();
        if (elapsed < intervalMs) {
            std::this_thread::sleep_for(std::chrono::milliseconds(intervalMs - elapsed));
        }
    }

    if (backend) backend->shutdown();
}

} // namespace lca
