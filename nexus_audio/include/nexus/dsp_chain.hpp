#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nexus {

// Small fixed-capacity mono insert chain. All state is caller-owned and all
// processing is bounded; this type performs no allocation or synchronization.
class DspChain final {
public:
    static constexpr std::size_t kSlots = 2;
    static constexpr std::size_t kDelayCapacity = 2048;

    enum class Type : std::uint8_t { bypass=0, lowpass=1, compressor=2, saturation=3, delay=4 };

    struct Slot {
        Type type = Type::bypass;
        // lowpass: a=cutoff (0.001..1)
        // compressor: a=threshold (0.01..1), b=ratio (1..20)
        // saturation: a=drive (1..10)
        // delay: a=mix (0..1), b=feedback (0..0.85), delay_samples (1..2047)
        float a = 0.5f;
        float b = 4.0f;
        std::uint16_t delay_samples = 256;
    };

    using Configuration = std::array<Slot, kSlots>;

    static bool valid(const Configuration& config) noexcept {
        unsigned delays = 0;
        for (const auto& slot : config) {
            switch (slot.type) {
                case Type::bypass: break;
                case Type::lowpass:
                    if (!finite(slot.a) || slot.a < 0.001f || slot.a > 1.0f) return false;
                    break;
                case Type::compressor:
                    if (!finite(slot.a) || slot.a < 0.01f || slot.a > 1.0f ||
                        !finite(slot.b) || slot.b < 1.0f || slot.b > 20.0f) return false;
                    break;
                case Type::saturation:
                    if (!finite(slot.a) || slot.a < 1.0f || slot.a > 10.0f) return false;
                    break;
                case Type::delay:
                    ++delays;
                    if (!finite(slot.a) || slot.a < 0.0f || slot.a > 1.0f ||
                        !finite(slot.b) || slot.b < 0.0f || slot.b > 0.85f ||
                        slot.delay_samples == 0 || slot.delay_samples >= kDelayCapacity) return false;
                    break;
                default: return false;
            }
        }
        return delays <= 1;
    }

    static bool same(const Configuration& left, const Configuration& right) noexcept {
        for (std::size_t i=0;i<kSlots;++i) {
            if (left[i].type!=right[i].type || left[i].a!=right[i].a ||
                left[i].b!=right[i].b || left[i].delay_samples!=right[i].delay_samples) return false;
        }
        return true;
    }

    void reset() noexcept {
        lowpass_state_.fill(0.0f);
        envelope_.fill(0.0f);
        delay_.fill(0.0f);
        delay_write_ = 0;
    }

    void process(float* samples, std::size_t count, const Configuration& config) noexcept {
        if (samples == nullptr || count == 0) return;
        for (std::size_t slot_index=0;slot_index<kSlots;++slot_index) {
            const auto& slot=config[slot_index];
            switch (slot.type) {
                case Type::bypass: break;
                case Type::lowpass:
                    for (std::size_t i=0;i<count;++i) {
                        lowpass_state_[slot_index] += slot.a * (samples[i]-lowpass_state_[slot_index]);
                        samples[i]=lowpass_state_[slot_index];
                    }
                    break;
                case Type::compressor:
                    for (std::size_t i=0;i<count;++i) {
                        const float magnitude=std::fabs(samples[i]);
                        envelope_[slot_index]=magnitude>envelope_[slot_index]?magnitude:(envelope_[slot_index]*0.995f);
                        if (envelope_[slot_index]>slot.a) {
                            const float compressed=slot.a+(envelope_[slot_index]-slot.a)/slot.b;
                            samples[i]*=compressed/envelope_[slot_index];
                        }
                    }
                    break;
                case Type::saturation: {
                    const float normalizer=std::tanh(slot.a);
                    for (std::size_t i=0;i<count;++i)
                        samples[i]=std::tanh(samples[i]*slot.a)/normalizer;
                    break;
                }
                case Type::delay:
                    for (std::size_t i=0;i<count;++i) {
                        const std::size_t read=(delay_write_+kDelayCapacity-slot.delay_samples)%kDelayCapacity;
                        const float delayed=delay_[read];
                        const float input=samples[i];
                        delay_[delay_write_]=input+delayed*slot.b;
                        samples[i]=input*(1.0f-slot.a)+delayed*slot.a;
                        delay_write_=(delay_write_+1u)%kDelayCapacity;
                    }
                    break;
            }
        }
    }

private:
    static bool finite(float value) noexcept { return std::isfinite(value); }

    std::array<float,kSlots> lowpass_state_{};
    std::array<float,kSlots> envelope_{};
    std::array<float,kDelayCapacity> delay_{};
    std::size_t delay_write_=0;
};

} // namespace nexus
