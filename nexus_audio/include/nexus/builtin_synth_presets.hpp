#pragma once
#include "nexus/poly_synth.hpp"
#include <array>
#include <cstddef>

namespace nexus {
struct SynthPreset {const char* name;PolySynth::Instrument instrument;PolySynth::Parameters parameters;};
inline constexpr std::array<SynthPreset,20> kSynthPresets{{
 {"Warm Analog Pad",PolySynth::Instrument::analog_subtractive,{0.45f,1.8f,0.78f,2.2f,0.34f,0.35f}},
 {"Bright Analog Lead",PolySynth::Instrument::analog_subtractive,{0.008f,0.22f,0.62f,0.18f,0.92f,0.18f}},
 {"Deep Analog Bass",PolySynth::Instrument::analog_subtractive,{0.004f,0.18f,0.70f,0.12f,0.22f,0.52f}},
 {"Acid Resonance",PolySynth::Instrument::analog_subtractive,{0.002f,0.12f,0.55f,0.08f,0.18f,0.88f}},
 {"Soft Analog Keys",PolySynth::Instrument::analog_subtractive,{0.025f,0.65f,0.52f,0.45f,0.62f,0.12f}},
 {"FM Glass Bell",PolySynth::Instrument::fm_bell,{0.002f,1.2f,0.0f,2.8f,0.85f,0.05f,0.0f,0.0f,0.15f,0.0f,0.0f,0.5f,0.0f,0.65f}},
 {"FM Digital Pluck",PolySynth::Instrument::fm_bell,{0.001f,0.38f,0.12f,0.55f,0.95f,0.08f,0.0f,0.0f,0.10f,0.0f,0.0f,0.5f,0.0f,0.82f}},
 {"FM Soft Mallet",PolySynth::Instrument::fm_bell,{0.004f,0.75f,0.22f,0.8f,0.58f,0.12f,0.0f,0.0f,0.10f,0.0f,0.0f,0.5f,0.0f,0.38f}},
 {"FM Air Pad",PolySynth::Instrument::fm_bell,{0.65f,2.4f,0.82f,3.5f,0.72f,0.04f,0.0f,0.0f,0.2f,0.0f,0.25f,0.5f,0.0f,0.22f,0.12f,0.4f,0.15f,0.0f}},
 {"Wavetable Motion",PolySynth::Instrument::wavetable,{0.08f,0.8f,0.76f,1.4f,0.78f,0.18f}},
 {"Wavetable Bright Lead",PolySynth::Instrument::wavetable,{0.006f,0.24f,0.68f,0.22f,1.0f,0.12f}},
 {"Wavetable Dark Pad",PolySynth::Instrument::wavetable,{0.8f,2.2f,0.86f,3.8f,0.26f,0.2f}},
 {"Pluck Nylon",PolySynth::Instrument::pluck,{0.001f,0.18f,0.0f,0.35f,0.8f,0.08f}},
 {"Pluck Muted",PolySynth::Instrument::pluck,{0.001f,0.08f,0.0f,0.16f,0.3f,0.25f}},
 {"Pluck Long",PolySynth::Instrument::pluck,{0.003f,0.55f,0.1f,1.0f,0.7f,0.12f}},
 {"Chip Pulse Lead",PolySynth::Instrument::chip,{0.001f,0.12f,0.72f,0.1f,0.95f,0.08f}},
 {"Chip Retro Bass",PolySynth::Instrument::chip,{0.001f,0.18f,0.66f,0.1f,0.38f,0.2f}},
 {"Chip Soft Keys",PolySynth::Instrument::chip,{0.012f,0.45f,0.4f,0.4f,0.62f,0.06f}},
 {"Ambient Chip",PolySynth::Instrument::chip,{0.55f,1.9f,0.82f,2.8f,0.42f,0.18f}},
 {"Pluck Bell Hybrid",PolySynth::Instrument::pluck,{0.001f,0.42f,0.0f,1.25f,0.92f,0.1f}}
}};
} // namespace nexus
