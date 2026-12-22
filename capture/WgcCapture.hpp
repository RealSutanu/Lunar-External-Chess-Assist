#pragma once

#include "capture/CaptureBackend.hpp"
#include "capture/DxgiCapture.hpp"

#include <d3d11.h>
#include <wrl/client.h>
#include <memory>
#include <mutex>

namespace lca {

class WgcCapture : public ICaptureBackend {
public:
    WgcCapture();
    ~WgcCapture() override;

    bool init() override;
    bool captureRegion(const RectI& screenRect, CapturedFrame& out) override;
    void shutdown() override;
    const char* name() const override { return "Windows Graphics Capture"; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::unique_ptr<DxgiCapture> fallback_;
    bool useFallback_ = false;
};

} // namespace lca
