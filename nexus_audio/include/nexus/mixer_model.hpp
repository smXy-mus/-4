#pragma once

#include <array>
#include <cmath>
#include <cstddef>

namespace nexus {

// Fixed-capacity editor-side mixer state. This model is deliberately separate
// from the realtime engine until the PS4 audio backend is integrated.
class MixerModel final {
public:
    static constexpr std::size_t kMaxChannels = 128;
    static constexpr float kMinGain = 0.0f;
    static constexpr float kMaxGain = 2.0f;

    struct Channel {
        float gain = 1.0f;
        float pan = 0.0f; // -1 hard left, 0 centre, +1 hard right
        bool muted = false;
        bool solo = false;
    };

    static constexpr std::size_t kMaxSends = 4;
    static constexpr std::int16_t kMasterOutput = -1;
    struct Send {
        std::int16_t destination = kMasterOutput;
        float level = 0.0f;
        bool active = false;
    };
    struct Routing {
        std::int16_t output = kMasterOutput;
        std::array<Send, kMaxSends> sends{};
    };

    bool set_channel(std::size_t index, Channel value) noexcept {
        if (index >= kMaxChannels || !valid(value)) return false;
        channels_[index] = value;
        return true;
    }

    bool get_channel(std::size_t index, Channel& out) const noexcept {
        if (index >= kMaxChannels) return false;
        out = channels_[index];
        return true;
    }

    bool set_gain(std::size_t index, float value) noexcept {
        if (index >= kMaxChannels || !finite(value) || value < kMinGain || value > kMaxGain) return false;
        channels_[index].gain = value;
        return true;
    }

    bool set_pan(std::size_t index, float value) noexcept {
        if (index >= kMaxChannels || !finite(value) || value < -1.0f || value > 1.0f) return false;
        channels_[index].pan = value;
        return true;
    }

    bool set_mute(std::size_t index, bool value) noexcept {
        if (index >= kMaxChannels) return false;
        channels_[index].muted = value;
        return true;
    }

    bool toggle_mute(std::size_t index) noexcept {
        if (index >= kMaxChannels) return false;
        channels_[index].muted = !channels_[index].muted;
        return true;
    }

    bool set_solo(std::size_t index, bool value) noexcept {
        if (index >= kMaxChannels) return false;
        channels_[index].solo = value;
        return true;
    }

    bool toggle_solo(std::size_t index) noexcept {
        if (index >= kMaxChannels) return false;
        channels_[index].solo = !channels_[index].solo;
        return true;
    }

    bool set_output(std::size_t source, std::int16_t destination) noexcept {
        if (source >= kMaxChannels || !valid_destination(destination) ||
            (destination >= 0 && (static_cast<std::size_t>(destination) == source ||
                                  would_create_cycle(source, static_cast<std::size_t>(destination), -1)))) return false;
        routing_[source].output = destination;
        return true;
    }

    bool set_send(std::size_t source, std::size_t slot, std::int16_t destination, float level) noexcept {
        if (source >= kMaxChannels || slot >= kMaxSends || !valid_destination(destination) ||
            !finite(level) || level < 0.0f || level > 1.0f ||
            (destination >= 0 && (static_cast<std::size_t>(destination) == source ||
                                  would_create_cycle(source, static_cast<std::size_t>(destination), static_cast<int>(slot))))) return false;
        routing_[source].sends[slot] = {destination, level, level > 0.0f};
        return true;
    }

    bool clear_send(std::size_t source, std::size_t slot) noexcept {
        if (source >= kMaxChannels || slot >= kMaxSends) return false;
        routing_[source].sends[slot] = {};
        return true;
    }

    bool get_routing(std::size_t source, Routing& out) const noexcept {
        if (source >= kMaxChannels) return false;
        out = routing_[source];
        return true;
    }

    bool set_master_gain(float value) noexcept {
        if (!finite(value) || value < kMinGain || value > kMaxGain) return false;
        master_gain_ = value;
        return true;
    }

    float master_gain() const noexcept { return master_gain_; }
    const Channel& channel(std::size_t index) const noexcept { return channels_[index < kMaxChannels ? index : 0]; }

    bool any_solo() const noexcept {
        for (const auto& c : channels_) if (c.solo) return true;
        return false;
    }

    bool audible(std::size_t index) const noexcept {
        if (index >= kMaxChannels) return false;
        if (channels_[index].muted) return false;
        return !any_solo() || channels_[index].solo;
    }

    // Returns the editor's effective linear gain. Pan is exposed separately
    // so a future backend can apply its chosen pan law consistently.
    float effective_gain(std::size_t index) const noexcept {
        return audible(index) ? channels_[index].gain * master_gain_ : 0.0f;
    }

    void reset() noexcept {
        channels_ = {};
        master_gain_ = 1.0f;
    }

private:
    static bool valid_destination(std::int16_t destination) noexcept {
        return destination == kMasterOutput || (destination >= 0 && destination < static_cast<std::int16_t>(kMaxChannels));
    }
    bool would_create_cycle(std::size_t source, std::size_t destination, int replacedSend) const noexcept {
        std::array<std::uint8_t, kMaxChannels> visited{};
        std::array<std::size_t, kMaxChannels> stack{};
        std::size_t count = 0;
        stack[count++] = destination;
        while (count) {
            const std::size_t node = stack[--count];
            if (node == source) return true;
            if (visited[node]) continue;
            visited[node] = 1;
            const auto& route = routing_[node];
            if (route.output >= 0 && !visited[static_cast<std::size_t>(route.output)])
                stack[count++] = static_cast<std::size_t>(route.output);
            for (std::size_t i = 0; i < kMaxSends; ++i) {
                if (node == source && static_cast<int>(i) == replacedSend) continue;
                const auto& send = route.sends[i];
                if (send.active && send.destination >= 0 && !visited[static_cast<std::size_t>(send.destination)])
                    stack[count++] = static_cast<std::size_t>(send.destination);
            }
        }
        return false;
    }
    static bool finite(float value) noexcept { return std::isfinite(value); }
    static bool valid(const Channel& value) noexcept {
        return finite(value.gain) && value.gain >= kMinGain && value.gain <= kMaxGain &&
               finite(value.pan) && value.pan >= -1.0f && value.pan <= 1.0f;
    }

    std::array<Channel, kMaxChannels> channels_{};
    std::array<Routing, kMaxChannels> routing_{};
    float master_gain_ = 1.0f;
};

} // namespace nexus
