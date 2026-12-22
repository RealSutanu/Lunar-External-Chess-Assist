#pragma once

#include "capture/CaptureBackend.hpp"
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

namespace lca {

class ScreenCapture {
public:
    ScreenCapture() = default;
    ~ScreenCapture();

    void start();
    void stop();

    void setEnabled(bool enabled);
    bool isEnabled() const { return enabled_.load(); }

    void setBackendType(CaptureBackendType type);
    CaptureBackendType backendType() const { return backendType_.load(); }

    void setRegion(const RectI& region);
    void setFps(int fps);

    void setFrameCallback(std::function<void(const CapturedFrame&)> cb);
    bool captureOnce(const RectI& region, CapturedFrame& out);
    CapturedFrame latestFrame() const;

private:
    void workerLoop();
    std::unique_ptr<ICaptureBackend> createBackend(CaptureBackendType type);

    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<bool> enabled_{false}; // Off at launch
    std::atomic<CaptureBackendType> backendType_{CaptureBackendType::WGC};
    std::atomic<bool> backendDirty_{true};
    std::atomic<int> fps_{10};

    mutable std::mutex regionMutex_;
    RectI region_{200, 150, 640, 640};

    mutable std::mutex frameMutex_;
    CapturedFrame latest_;

    std::mutex cbMutex_;
    std::function<void(const CapturedFrame&)> onFrame_;
};

} // namespace lca
