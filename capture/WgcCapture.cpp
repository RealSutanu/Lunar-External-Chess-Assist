#include "capture/WgcCapture.hpp"
#include "core/Logger.hpp"

#include <windows.h>
#include <dxgi1_2.h>
#include <inspectable.h>
#include <roapi.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>

#include <chrono>
#include <cstring>
#include <algorithm>

namespace lca {

namespace wgc = winrt::Windows::Graphics::Capture;
namespace wgdx = winrt::Windows::Graphics::DirectX;
namespace wgd3d = winrt::Windows::Graphics::DirectX::Direct3D11;

struct WgcCapture::Impl {
    Microsoft::WRL::ComPtr<ID3D11Device> d3dDevice;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3dContext;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;

    wgd3d::IDirect3DDevice winrtDevice{nullptr};
    wgc::GraphicsCaptureItem item{nullptr};
    wgc::Direct3D11CaptureFramePool framePool{nullptr};
    wgc::GraphicsCaptureSession session{nullptr};

    HMONITOR activeMonitor = nullptr;
    RECT monitorRect{};
    int monW = 0;
    int monH = 0;
    std::mutex frameMutex;
    bool ready = false;

    bool startForMonitor(HMONITOR hMon) {
        stopSession();
        if (!hMon || !d3dDevice) return false;

        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoW(hMon, &mi)) return false;
        monitorRect = mi.rcMonitor;
        monW = monitorRect.right - monitorRect.left;
        monH = monitorRect.bottom - monitorRect.top;
        if (monW <= 0 || monH <= 0) return false;

        try {
            auto interop = winrt::get_activation_factory<wgc::GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
            wgc::GraphicsCaptureItem newItem{nullptr};
            HRESULT hr = interop->CreateForMonitor(
                hMon,
                winrt::guid_of<ABI::Windows::Graphics::Capture::IGraphicsCaptureItem>(),
                winrt::put_abi(newItem));
            if (FAILED(hr) || !newItem) return false;

            auto size = newItem.Size();
            auto pool = wgc::Direct3D11CaptureFramePool::CreateFreeThreaded(
                winrtDevice,
                wgdx::DirectXPixelFormat::B8G8R8A8UIntNormalized,
                2,
                size);

            auto sess = pool.CreateCaptureSession(newItem);
            try {
                // Disable yellow capture border on Windows 11 / 21H1+ if supported
                sess.IsBorderRequired(false);
            } catch (...) {}
            try {
                sess.IsCursorCaptureEnabled(false);
            } catch (...) {}

            D3D11_TEXTURE2D_DESC td{};
            td.Width = static_cast<UINT>(size.Width);
            td.Height = static_cast<UINT>(size.Height);
            td.MipLevels = 1;
            td.ArraySize = 1;
            td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            td.SampleDesc.Count = 1;
            td.Usage = D3D11_USAGE_STAGING;
            td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            if (FAILED(d3dDevice->CreateTexture2D(&td, nullptr, &staging))) return false;

            sess.StartCapture();

            item = newItem;
            framePool = pool;
            session = sess;
            activeMonitor = hMon;
            ready = true;
            return true;
        } catch (...) {
            stopSession();
            return false;
        }
    }

    void stopSession() {
        ready = false;
        if (session) {
            try { session.Close(); } catch (...) {}
            session = nullptr;
        }
        if (framePool) {
            try { framePool.Close(); } catch (...) {}
            framePool = nullptr;
        }
        item = nullptr;
        staging.Reset();
        activeMonitor = nullptr;
    }
};

WgcCapture::WgcCapture() : impl_(std::make_unique<Impl>()) {}
WgcCapture::~WgcCapture() { shutdown(); }

bool WgcCapture::init() {
    shutdown();
    useFallback_ = false;

    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
    } catch (...) {}

    try {
        if (!wgc::GraphicsCaptureSession::IsSupported()) {
            LCA_LOG_WARN("WgcCapture", "WGC not supported on this OS, falling back to DXGI");
            fallback_ = std::make_unique<DxgiCapture>();
            useFallback_ = fallback_->init();
            return useFallback_;
        }

        D3D_FEATURE_LEVEL fl;
        HRESULT hr = D3D11CreateDevice(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
            D3D11_SDK_VERSION, &impl_->d3dDevice, &fl, &impl_->d3dContext);
        if (FAILED(hr)) {
            fallback_ = std::make_unique<DxgiCapture>();
            useFallback_ = fallback_->init();
            return useFallback_;
        }

        Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDev;
        if (FAILED(impl_->d3dDevice.As(&dxgiDev))) {
            fallback_ = std::make_unique<DxgiCapture>();
            useFallback_ = fallback_->init();
            return useFallback_;
        }

        winrt::com_ptr<::IInspectable> insp;
        hr = CreateDirect3D11DeviceFromDXGIDevice(dxgiDev.Get(), insp.put());
        if (FAILED(hr)) {
            fallback_ = std::make_unique<DxgiCapture>();
            useFallback_ = fallback_->init();
            return useFallback_;
        }
        impl_->winrtDevice = insp.as<wgd3d::IDirect3DDevice>();

        POINT pt{0, 0};
        HMONITOR primary = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
        if (!impl_->startForMonitor(primary)) {
            LCA_LOG_WARN("WgcCapture", "WGC monitor session failed, falling back to DXGI");
            fallback_ = std::make_unique<DxgiCapture>();
            useFallback_ = fallback_->init();
            return useFallback_;
        }

        LCA_LOG_INFO("WgcCapture", "Initialized Windows Graphics Capture");
        return true;
    } catch (...) {
        LCA_LOG_WARN("WgcCapture", "WGC exception during init, falling back to DXGI");
        fallback_ = std::make_unique<DxgiCapture>();
        useFallback_ = fallback_->init();
        return useFallback_;
    }
}

bool WgcCapture::captureRegion(const RectI& screenRect, CapturedFrame& out) {
    if (useFallback_ && fallback_) {
        return fallback_->captureRegion(screenRect, out);
    }
    if (!impl_->d3dDevice || !screenRect.valid()) return false;

    POINT center{screenRect.x + screenRect.w / 2, screenRect.y + screenRect.h / 2};
    HMONITOR hMon = MonitorFromPoint(center, MONITOR_DEFAULTTONEAREST);
    if (hMon != impl_->activeMonitor || !impl_->ready) {
        if (!impl_->startForMonitor(hMon)) return false;
    }

    wgc::Direct3D11CaptureFrame frame{nullptr};
    try {
        // Drain to latest frame
        while (true) {
            auto next = impl_->framePool.TryGetNextFrame();
            if (!next) break;
            if (frame) frame.Close();
            frame = next;
        }
    } catch (...) {
        return false;
    }

    if (!frame) {
        // Reuse previous frame buffer if dimensions match
        if (out.width == screenRect.w && out.height == screenRect.h && out.valid()) {
            out.timestampMs = static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()).count());
            return true;
        }
        return false;
    }

    bool ok = false;
    try {
        auto surface = frame.Surface();
        if (!surface) { frame.Close(); return false; }
        auto access = surface.as<Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        Microsoft::WRL::ComPtr<ID3D11Texture2D> tex;
        if (access && SUCCEEDED(access->GetInterface(__uuidof(ID3D11Texture2D), &tex)) && tex && impl_->staging) {
            D3D11_TEXTURE2D_DESC srcDesc{};
            tex->GetDesc(&srcDesc);
            D3D11_TEXTURE2D_DESC stgDesc{};
            impl_->staging->GetDesc(&stgDesc);
            if (srcDesc.Width == stgDesc.Width && srcDesc.Height == stgDesc.Height) {
                impl_->d3dContext->CopyResource(impl_->staging.Get(), tex.Get());
                D3D11_MAPPED_SUBRESOURCE mapped{};
                if (SUCCEEDED(impl_->d3dContext->Map(impl_->staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)) && mapped.pData) {
                    out.width = screenRect.w;
                    out.height = screenRect.h;
                    out.bgra.assign(static_cast<size_t>(screenRect.w) * screenRect.h * 4, 0);
                    out.timestampMs = static_cast<uint64_t>(
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now().time_since_epoch()).count());

                    int srcOriginX = screenRect.x - impl_->monitorRect.left;
                    int srcOriginY = screenRect.y - impl_->monitorRect.top;

                    for (int y = 0; y < screenRect.h; ++y) {
                        int sy = srcOriginY + y;
                        if (sy < 0 || sy >= static_cast<int>(srcDesc.Height)) continue;
                        int xStart = std::max(0, -srcOriginX);
                        int xEnd = std::min(screenRect.w, static_cast<int>(srcDesc.Width) - srcOriginX);
                        if (xEnd <= xStart) continue;

                        const uint8_t* srcRow = static_cast<const uint8_t*>(mapped.pData) +
                                                static_cast<size_t>(sy) * mapped.RowPitch +
                                                static_cast<size_t>(srcOriginX + xStart) * 4;
                        uint8_t* dstRow = out.bgra.data() +
                                          (static_cast<size_t>(y) * screenRect.w + xStart) * 4;
                        std::memcpy(dstRow, srcRow, static_cast<size_t>(xEnd - xStart) * 4);
                    }
                    impl_->d3dContext->Unmap(impl_->staging.Get(), 0);
                    ok = true;
                }
            }
        }
        frame.Close();
    } catch (...) {
        ok = false;
    }
    return ok;
}

void WgcCapture::shutdown() {
    if (impl_) {
        impl_->stopSession();
        impl_->winrtDevice = nullptr;
        impl_->d3dContext.Reset();
        impl_->d3dDevice.Reset();
    }
    if (fallback_) {
        fallback_->shutdown();
        fallback_.reset();
    }
    useFallback_ = false;
}

} // namespace lca
