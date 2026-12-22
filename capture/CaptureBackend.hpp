#pragma once

#include "core/Types.hpp"
#include <cstdint>
#include <vector>

namespace lca {

struct CapturedFrame {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> bgra; // width * height * 4
    uint64_t timestampMs = 0;

    bool valid() const {
        return width > 0 && height > 0 && bgra.size() == static_cast<size_t>(width) * height * 4;
    }
};

class ICaptureBackend {
public:
    virtual ~ICaptureBackend() = default;
    virtual bool init() = 0;
    virtual bool captureRegion(const RectI& screenRect, CapturedFrame& out) = 0;
    virtual void shutdown() = 0;
    virtual const char* name() const = 0;
};

} // namespace lca
