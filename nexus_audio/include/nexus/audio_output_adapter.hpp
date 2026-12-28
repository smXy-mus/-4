#pragma once

#include <cmath>
#include <cstddef>

namespace nexus {

// Converts the engine's planar stereo block into interleaved float stereo.
// The caller owns the destination buffer; no allocation or synchronization
// occurs. The 256-frame bound matches the initial AudioOut grain probe.
class AudioOutputAdapter final {
public:
    static constexpr std::size_t kMaxFrames = 256;

    static bool interleave_float_stereo(const float* left,
                                        const float* right,
                                        float* interleaved,
                                        std::size_t frames) noexcept {
        if (frames > kMaxFrames || (frames != 0 &&
            (left == nullptr || right == nullptr || interleaved == nullptr)))
            return false;
        for (std::size_t i = 0; i < frames; ++i) {
            const float l = std::isfinite(left[i]) ? left[i] : 0.0f;
            const float r = std::isfinite(right[i]) ? right[i] : 0.0f;
            interleaved[i * 2] = l;
            interleaved[i * 2 + 1] = r;
        }
        return true;
    }
};

} // namespace nexus
