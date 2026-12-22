#pragma once

#include "capture/CaptureBackend.hpp"
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <vector>

namespace lca {

class DxgiCapture : public ICaptureBackend {
public:
    DxgiCapture() = default;
    ~DxgiCapture() override { shutdown(); }

    bool init() override;
    bool captureRegion(const RectI& screenRect, CapturedFrame& out) override;
    void shutdown() override;
    const char* name() const override { return "DXGI Desktop Duplication"; }

private:
    struct OutputDup {
        Microsoft::WRL::ComPtr<IDXGIOutputDuplication> dup;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
        RECT desktopRect{};
        int width = 0;
        int height = 0;
    };

    bool initOutputs();
    bool reinitOutput(size_t idx);

    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
    std::vector<OutputDup> outputs_;
    bool initialized_ = false;
};

} // namespace lca
