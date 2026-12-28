#pragma once

#include "nexus/audio_engine.hpp"
#include "nexus/audio_output_adapter.hpp"

#include <array>
#include <cstddef>

namespace nexus {

// One preallocated render-to-device stage. Construct it before playback and
// keep it owned by the output worker. It performs no allocation, locking,
// waiting, logging or device I/O. The backend submits data() after render().
class AudioOutputPipeline final {
public:
    static constexpr std::size_t kMaxFrames = AudioOutputAdapter::kMaxFrames;

    AudioOutputPipeline(AudioEngine& engine,
                        AudioEngine::RoutedWorkspace& workspace) noexcept
        : engine_(engine), workspace_(workspace) {}

    bool render(const float* const* inputs, std::size_t frames) noexcept {
        if (frames == 0 || frames > kMaxFrames) {
            frames_ = 0;
            return false;
        }
        engine_.process_routed(inputs, left_.data(), right_.data(),
                               frames, workspace_);
        if (!AudioOutputAdapter::interleave_float_stereo(
                left_.data(), right_.data(), interleaved_.data(), frames)) {
            frames_ = 0;
            return false;
        }
        frames_ = frames;
        return true;
    }

    const float* data() const noexcept { return interleaved_.data(); }
    std::size_t frames() const noexcept { return frames_; }
    static constexpr std::size_t channels() noexcept { return 2; }

private:
    AudioEngine& engine_;
    AudioEngine::RoutedWorkspace& workspace_;
    alignas(64) std::array<float, kMaxFrames> left_{};
    alignas(64) std::array<float, kMaxFrames> right_{};
    alignas(64) std::array<float, kMaxFrames * 2> interleaved_{};
    std::size_t frames_ = 0;
};

} // namespace nexus
