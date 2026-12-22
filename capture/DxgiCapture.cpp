#include "capture/DxgiCapture.hpp"
#include "core/Logger.hpp"

#include <chrono>
#include <cstring>
#include <algorithm>

namespace lca {

static uint64_t nowMs() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}

bool DxgiCapture::init() {
    shutdown();

    D3D_FEATURE_LEVEL fl;
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    HRESULT hr = D3D11CreateDevice(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
        nullptr, 0, D3D11_SDK_VERSION,
        &device_, &fl, &context_);
    if (FAILED(hr)) {
        LCA_LOG_ERROR("DxgiCapture", "D3D11CreateDevice failed");
        return false;
    }

    if (!initOutputs()) {
        LCA_LOG_WARN("DxgiCapture", "No DXGI outputs duplicated");
        return false;
    }

    initialized_ = true;
    LCA_LOG_INFO("DxgiCapture", "Initialized DXGI Desktop Duplication with " + std::to_string(outputs_.size()) + " output(s)");
    return true;
}

bool DxgiCapture::initOutputs() {
    outputs_.clear();
    Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDev;
    if (FAILED(device_.As(&dxgiDev))) return false;
    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    if (FAILED(dxgiDev->GetAdapter(&adapter))) return false;

    for (UINT i = 0; ; ++i) {
        Microsoft::WRL::ComPtr<IDXGIOutput> output;
        if (adapter->EnumOutputs(i, &output) == DXGI_ERROR_NOT_FOUND) break;

        DXGI_OUTPUT_DESC desc{};
        output->GetDesc(&desc);
        if (!desc.AttachedToDesktop) continue;

        Microsoft::WRL::ComPtr<IDXGIOutput1> out1;
        if (FAILED(output.As(&out1))) continue;

        Microsoft::WRL::ComPtr<IDXGIOutputDuplication> dup;
        HRESULT hr = out1->DuplicateOutput(device_.Get(), &dup);
        if (FAILED(hr)) continue;

        OutputDup od;
        od.dup = dup;
        od.desktopRect = desc.DesktopCoordinates;
        od.width = od.desktopRect.right - od.desktopRect.left;
        od.height = od.desktopRect.bottom - od.desktopRect.top;

        D3D11_TEXTURE2D_DESC td{};
        td.Width = static_cast<UINT>(od.width);
        td.Height = static_cast<UINT>(od.height);
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_STAGING;
        td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (SUCCEEDED(device_->CreateTexture2D(&td, nullptr, &od.staging))) {
            outputs_.push_back(std::move(od));
        }
    }
    return !outputs_.empty();
}

bool DxgiCapture::reinitOutput(size_t idx) {
    if (idx >= outputs_.size()) return false;
    outputs_[idx].dup.Reset();
    return initOutputs();
}

bool DxgiCapture::captureRegion(const RectI& screenRect, CapturedFrame& out) {
    if (!initialized_ || !screenRect.valid()) return false;

    int cx = screenRect.x + screenRect.w / 2;
    int cy = screenRect.y + screenRect.h / 2;

    size_t targetIdx = 0;
    bool found = false;
    for (size_t i = 0; i < outputs_.size(); ++i) {
        const RECT& r = outputs_[i].desktopRect;
        if (cx >= r.left && cx < r.right && cy >= r.top && cy < r.bottom) {
            targetIdx = i;
            found = true;
            break;
        }
    }
    if (!found && outputs_.empty()) return false;

    auto& od = outputs_[targetIdx];
    Microsoft::WRL::ComPtr<IDXGIResource> res;
    DXGI_OUTDUPL_FRAME_INFO info{};
    HRESULT hr = od.dup->AcquireNextFrame(16, &info, &res);
    if (hr == DXGI_ERROR_WAIT_TIMEOUT) {
        // No new desktop frame; reuse staging if valid
        if (out.width == screenRect.w && out.height == screenRect.h && out.valid()) {
            out.timestampMs = nowMs();
            return true;
        }
        return false;
    }
    if (hr == DXGI_ERROR_ACCESS_LOST) {
        reinitOutput(targetIdx);
        return false;
    }
    if (FAILED(hr)) return false;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> tex;
    bool ok = false;
    if (SUCCEEDED(res.As(&tex))) {
        context_->CopyResource(od.staging.Get(), tex.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(context_->Map(od.staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) {
            out.width = screenRect.w;
            out.height = screenRect.h;
            out.bgra.assign(static_cast<size_t>(screenRect.w) * screenRect.h * 4, 0);
            out.timestampMs = nowMs();

            int srcOriginX = screenRect.x - od.desktopRect.left;
            int srcOriginY = screenRect.y - od.desktopRect.top;

            for (int y = 0; y < screenRect.h; ++y) {
                int sy = srcOriginY + y;
                if (sy < 0 || sy >= od.height) continue;
                int xStart = std::max(0, -srcOriginX);
                int xEnd = std::min(screenRect.w, od.width - srcOriginX);
                if (xEnd <= xStart) continue;

                const uint8_t* srcRow = static_cast<const uint8_t*>(mapped.pData) +
                                        static_cast<size_t>(sy) * mapped.RowPitch +
                                        static_cast<size_t>(srcOriginX + xStart) * 4;
                uint8_t* dstRow = out.bgra.data() +
                                  (static_cast<size_t>(y) * screenRect.w + xStart) * 4;
                std::memcpy(dstRow, srcRow, static_cast<size_t>(xEnd - xStart) * 4);
            }
            context_->Unmap(od.staging.Get(), 0);
            ok = true;
        }
    }
    od.dup->ReleaseFrame();
    return ok;
}

void DxgiCapture::shutdown() {
    outputs_.clear();
    context_.Reset();
    device_.Reset();
    initialized_ = false;
}

} // namespace lca
