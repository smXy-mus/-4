#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace nexus {

// Stable IDs are serialized by value in future project versions. Never
// reorder or reuse an ID; append new modules instead.
enum class BuiltinPluginId : std::uint16_t {
    gain=1, balance, stereo_width, dc_filter, gate, expander, compressor,
    limiter, transient_shaper, de_esser, lowpass, highpass, bandpass,
    notch, ladder_filter, formant_filter, phaser, flanger, chorus, tremolo,
    vibrato, autopan, ring_mod, rotary, tape_delay, ping_pong_delay,
    slapback, multitap_delay, granular_echo, spring_reverb, plate_reverb,
    room_reverb, hall_reverb, shimmer_reverb, convolution_reverb,
    overdrive, soft_clip, hard_clip, tube_saturation, tape_saturation,
    bit_crusher, sample_reducer, wavefolder, waveshaper, stereo_exciter,
    transient_gate, auto_filter, wah, frequency_shifter, spectral_freeze, parametric_eq, vocal_eq
};

enum class PluginCategory : std::uint8_t {
    utility, dynamics, equalizer, modulation, delay, reverb, distortion, creative
};

enum class PluginAlgorithm : std::uint8_t {
    gain, balance, width, dc_block, gate, compressor, limiter, transient,
    one_pole_lowpass, one_pole_highpass, bandpass, notch, phaser, chorus,
    tremolo, ring_mod, delay, reverb, saturation, bit_crush, sample_hold,
    wavefold, auto_filter, wah, frequency_shift, spectral_hold, eq3
};

struct PluginParameter {
    const char* name;
    float minimum;
    float maximum;
    float default_value;
};

struct BuiltinPluginDescriptor {
    BuiltinPluginId id;
    const char* name;
    PluginCategory category;
    PluginAlgorithm algorithm;
    std::array<PluginParameter,4> parameters;
    const char* description;
};

#define NEXUS_PARAM(n,lo,hi,d) PluginParameter{n,lo,hi,d}
#define NEXUS_PLUGIN(id,n,cat,alg,p1,p2,p3,p4,desc) BuiltinPluginDescriptor{BuiltinPluginId::id,n,PluginCategory::cat,PluginAlgorithm::alg,std::array<PluginParameter,4>{{p1,p2,p3,p4}},desc}

inline constexpr std::array<BuiltinPluginDescriptor,52> kBuiltinPlugins{{
    NEXUS_PLUGIN(gain,"Utility Gain",utility,gain,NEXUS_PARAM("Gain",0,2,1),NEXUS_PARAM("Trim",-24,24,0),NEXUS_PARAM("Mix",0,1,1),NEXUS_PARAM("Bypass",0,1,0),"Clean level control."),
    NEXUS_PLUGIN(balance,"Stereo Balance",utility,balance,NEXUS_PARAM("Balance",-1,1,0),NEXUS_PARAM("Width",0,2,1),NEXUS_PARAM("Mix",0,1,1),NEXUS_PARAM("Bypass",0,1,0),"Stereo balance and image control."),
    NEXUS_PLUGIN(stereo_width,"Stereo Width",utility,width,NEXUS_PARAM("Width",0,2,1),NEXUS_PARAM("Center",0,2,1),NEXUS_PARAM("Mix",0,1,1),NEXUS_PARAM("Bypass",0,1,0),"Mid/side width processor."),
    NEXUS_PLUGIN(dc_filter,"DC Filter",utility,dc_block,NEXUS_PARAM("Cutoff",1,40,8),NEXUS_PARAM("Slope",6,24,12),NEXUS_PARAM("Mix",0,1,1),NEXUS_PARAM("Bypass",0,1,0),"Removes DC and subsonic offset."),
    NEXUS_PLUGIN(gate,"Noise Gate",dynamics,gate,NEXUS_PARAM("Threshold",-80,0,-42),NEXUS_PARAM("Attack",0.1,100,2),NEXUS_PARAM("Release",5,1000,120),NEXUS_PARAM("Floor",-80,0,-80),"Expands downward below threshold."),
    NEXUS_PLUGIN(expander,"Downward Expander",dynamics,gate,NEXUS_PARAM("Threshold",-60,0,-32),NEXUS_PARAM("Ratio",1,8,2),NEXUS_PARAM("Attack",0.1,100,5),NEXUS_PARAM("Release",5,1000,150),"Gentle dynamic range expansion."),
    NEXUS_PLUGIN(compressor,"Studio Compressor",dynamics,compressor,NEXUS_PARAM("Threshold",0.01,1,0.5),NEXUS_PARAM("Ratio",1,20,4),NEXUS_PARAM("Attack",0.1,100,10),NEXUS_PARAM("Release",5,1000,100),"Peak-envelope compressor."),
    NEXUS_PLUGIN(limiter,"Brickwall Limiter",dynamics,limiter,NEXUS_PARAM("Ceiling",0.1,1,0.95),NEXUS_PARAM("Release",5,500,80),NEXUS_PARAM("Lookahead",0,10,0),NEXUS_PARAM("Mix",0,1,1),"Bounded peak limiter."),
    NEXUS_PLUGIN(transient_shaper,"Transient Shaper",dynamics,transient,NEXUS_PARAM("Attack",-1,2,0.5),NEXUS_PARAM("Sustain",-1,2,0),NEXUS_PARAM("Sensitivity",0.01,1,0.2),NEXUS_PARAM("Mix",0,1,1),"Shapes attack and sustain envelope."),
    NEXUS_PLUGIN(de_esser,"De-Esser",dynamics,compressor,NEXUS_PARAM("Frequency",2000,12000,6500),NEXUS_PARAM("Threshold",0.01,1,0.3),NEXUS_PARAM("Reduction",0,1,0.5),NEXUS_PARAM("Mix",0,1,1),"Frequency-conscious sibilance control."),
    NEXUS_PLUGIN(lowpass,"Clean Low Pass",equalizer,one_pole_lowpass,NEXUS_PARAM("Cutoff",20,20000,12000),NEXUS_PARAM("Resonance",0,1,0),NEXUS_PARAM("Drive",0,4,0),NEXUS_PARAM("Mix",0,1,1),"Low-pass tone shaping."),
    NEXUS_PLUGIN(highpass,"Clean High Pass",equalizer,one_pole_highpass,NEXUS_PARAM("Cutoff",20,20000,80),NEXUS_PARAM("Resonance",0,1,0),NEXUS_PARAM("Slope",6,24,12),NEXUS_PARAM("Mix",0,1,1),"High-pass rumble removal."),
    NEXUS_PLUGIN(bandpass,"Band Pass",equalizer,bandpass,NEXUS_PARAM("Center",20,20000,1000),NEXUS_PARAM("Bandwidth",0.01,2,0.5),NEXUS_PARAM("Resonance",0,1,0.4),NEXUS_PARAM("Mix",0,1,1),"Band-focused filter."),
    NEXUS_PLUGIN(notch,"Notch Filter",equalizer,notch,NEXUS_PARAM("Frequency",20,20000,1000),NEXUS_PARAM("Width",0.01,2,0.2),NEXUS_PARAM("Depth",0,1,1),NEXUS_PARAM("Mix",0,1,1),"Narrow frequency attenuation."),
    NEXUS_PLUGIN(ladder_filter,"Ladder Filter",equalizer,one_pole_lowpass,NEXUS_PARAM("Cutoff",20,20000,2000),NEXUS_PARAM("Resonance",0,1,0.65),NEXUS_PARAM("Drive",0,8,1),NEXUS_PARAM("Mix",0,1,1),"Resonant ladder-style low-pass."),
    NEXUS_PLUGIN(formant_filter,"Formant Filter",equalizer,bandpass,NEXUS_PARAM("Vowel",0,4,1),NEXUS_PARAM("Shift",-12,12,0),NEXUS_PARAM("Resonance",0,1,0.7),NEXUS_PARAM("Mix",0,1,1),"Vowel-like spectral emphasis."),
    NEXUS_PLUGIN(phaser,"Analog Phaser",modulation,phaser,NEXUS_PARAM("Rate",0.05,10,0.3),NEXUS_PARAM("Depth",0,1,0.6),NEXUS_PARAM("Feedback",-0.9,0.9,0.2),NEXUS_PARAM("Mix",0,1,0.5),"Moving all-pass style sweep."),
    NEXUS_PLUGIN(flanger,"Jet Flanger",modulation,chorus,NEXUS_PARAM("Rate",0.02,8,0.25),NEXUS_PARAM("Depth",0,1,0.7),NEXUS_PARAM("Feedback",-0.9,0.9,0.35),NEXUS_PARAM("Mix",0,1,0.5),"Short modulated delay."),
    NEXUS_PLUGIN(chorus,"Ensemble Chorus",modulation,chorus,NEXUS_PARAM("Rate",0.02,5,0.8),NEXUS_PARAM("Depth",0,1,0.45),NEXUS_PARAM("Voices",1,8,3),NEXUS_PARAM("Mix",0,1,0.35),"Multi-voice modulation character."),
    NEXUS_PLUGIN(tremolo,"Optical Tremolo",modulation,tremolo,NEXUS_PARAM("Rate",0.1,20,4),NEXUS_PARAM("Depth",0,1,0.5),NEXUS_PARAM("Shape",0,1,0),NEXUS_PARAM("Mix",0,1,1),"Amplitude modulation."),
    NEXUS_PLUGIN(vibrato,"Pitch Vibrato",modulation,chorus,NEXUS_PARAM("Rate",0.1,12,5),NEXUS_PARAM("Depth",0,1,0.15),NEXUS_PARAM("Delay",0,100,0),NEXUS_PARAM("Mix",0,1,1),"Pitch modulation effect."),
    NEXUS_PLUGIN(autopan,"Auto Pan",modulation,tremolo,NEXUS_PARAM("Rate",0.05,12,0.5),NEXUS_PARAM("Depth",0,1,1),NEXUS_PARAM("Phase",0,1,0.5),NEXUS_PARAM("Mix",0,1,1),"Tempo-free stereo movement."),
    NEXUS_PLUGIN(ring_mod,"Ring Modulator",modulation,ring_mod,NEXUS_PARAM("Frequency",1,2000,120),NEXUS_PARAM("Depth",0,1,1),NEXUS_PARAM("Carrier",0,1,0),NEXUS_PARAM("Mix",0,1,1),"Metallic amplitude modulation."),
    NEXUS_PLUGIN(rotary,"Rotary Speaker",modulation,chorus,NEXUS_PARAM("Rate",0.1,15,5),NEXUS_PARAM("Depth",0,1,0.5),NEXUS_PARAM("Drive",0,4,0.5),NEXUS_PARAM("Mix",0,1,0.6),"Rotating speaker-inspired movement."),
    NEXUS_PLUGIN(tape_delay,"Tape Echo",delay,delay,NEXUS_PARAM("Time",1,2000,375),NEXUS_PARAM("Feedback",0,0.9,0.35),NEXUS_PARAM("Wow",0,1,0.1),NEXUS_PARAM("Mix",0,1,0.3),"Warm feedback echo."),
    NEXUS_PLUGIN(ping_pong_delay,"Ping Pong Delay",delay,delay,NEXUS_PARAM("Time",1,2000,500),NEXUS_PARAM("Feedback",0,0.9,0.45),NEXUS_PARAM("Width",0,1,1),NEXUS_PARAM("Mix",0,1,0.35),"Alternating stereo repeats."),
    NEXUS_PLUGIN(slapback,"Slapback Echo",delay,delay,NEXUS_PARAM("Time",1,250,110),NEXUS_PARAM("Feedback",0,0.5,0.12),NEXUS_PARAM("Tone",0,1,0.6),NEXUS_PARAM("Mix",0,1,0.25),"Single short echo character."),
    NEXUS_PLUGIN(multitap_delay,"Multi Tap Delay",delay,delay,NEXUS_PARAM("Time",1,2000,420),NEXUS_PARAM("Feedback",0,0.9,0.4),NEXUS_PARAM("Taps",2,8,4),NEXUS_PARAM("Mix",0,1,0.35),"Rhythmic multi-repeat pattern."),
    NEXUS_PLUGIN(granular_echo,"Granular Echo",delay,delay,NEXUS_PARAM("Grain",5,250,60),NEXUS_PARAM("Density",1,32,8),NEXUS_PARAM("Pitch",-12,12,0),NEXUS_PARAM("Mix",0,1,0.4),"Grain-inspired delay texture."),
    NEXUS_PLUGIN(spring_reverb,"Spring Reverb",reverb,reverb,NEXUS_PARAM("Decay",0.1,8,2),NEXUS_PARAM("Damping",0,1,0.4),NEXUS_PARAM("Spring",0,1,0.7),NEXUS_PARAM("Mix",0,1,0.25),"Spring tank-inspired ambience."),
    NEXUS_PLUGIN(plate_reverb,"Plate Reverb",reverb,reverb,NEXUS_PARAM("Decay",0.1,12,2.5),NEXUS_PARAM("Pre Delay",0,200,20),NEXUS_PARAM("Damping",0,1,0.35),NEXUS_PARAM("Mix",0,1,0.25),"Dense plate-style ambience."),
    NEXUS_PLUGIN(room_reverb,"Room Reverb",reverb,reverb,NEXUS_PARAM("Size",0,1,0.35),NEXUS_PARAM("Decay",0.1,5,0.8),NEXUS_PARAM("Damping",0,1,0.5),NEXUS_PARAM("Mix",0,1,0.2),"Small-room reflections."),
    NEXUS_PLUGIN(hall_reverb,"Concert Hall",reverb,reverb,NEXUS_PARAM("Size",0,1,0.85),NEXUS_PARAM("Decay",0.1,15,5),NEXUS_PARAM("Damping",0,1,0.45),NEXUS_PARAM("Mix",0,1,0.3),"Large diffuse ambience."),
    NEXUS_PLUGIN(shimmer_reverb,"Shimmer Reverb",reverb,reverb,NEXUS_PARAM("Decay",0.1,15,6),NEXUS_PARAM("Shift",-12,12,12),NEXUS_PARAM("Feedback",0,0.9,0.5),NEXUS_PARAM("Mix",0,1,0.25),"Pitch-shifted reverb texture."),
    NEXUS_PLUGIN(convolution_reverb,"Convolution Space",reverb,reverb,NEXUS_PARAM("Impulse",0,31,0),NEXUS_PARAM("Length",0.1,10,2),NEXUS_PARAM("Damping",0,1,0.3),NEXUS_PARAM("Mix",0,1,0.25),"Prepared impulse-response slot; IR loader is a separate feature."),
    NEXUS_PLUGIN(overdrive,"Overdrive",distortion,saturation,NEXUS_PARAM("Drive",1,20,3),NEXUS_PARAM("Tone",0,1,0.6),NEXUS_PARAM("Level",0,2,0.8),NEXUS_PARAM("Mix",0,1,1),"Soft nonlinear drive."),
    NEXUS_PLUGIN(soft_clip,"Soft Clipper",distortion,saturation,NEXUS_PARAM("Drive",1,20,2),NEXUS_PARAM("Ceiling",0.1,1,0.9),NEXUS_PARAM("Level",0,2,1),NEXUS_PARAM("Mix",0,1,1),"Rounded peak clipping."),
    NEXUS_PLUGIN(hard_clip,"Hard Clipper",distortion,saturation,NEXUS_PARAM("Threshold",0.1,1,0.8),NEXUS_PARAM("Asymmetry",-1,1,0),NEXUS_PARAM("Level",0,2,1),NEXUS_PARAM("Mix",0,1,1),"Hard nonlinear clipping."),
    NEXUS_PLUGIN(tube_saturation,"Tube Saturation",distortion,saturation,NEXUS_PARAM("Drive",1,12,2.5),NEXUS_PARAM("Bias",-1,1,0.1),NEXUS_PARAM("Tone",0,1,0.5),NEXUS_PARAM("Mix",0,1,0.8),"Biased tube-like saturation."),
    NEXUS_PLUGIN(tape_saturation,"Tape Saturation",distortion,saturation,NEXUS_PARAM("Drive",1,10,1.8),NEXUS_PARAM("Bias",-1,1,0),NEXUS_PARAM("Hiss",0,0.1,0.005),NEXUS_PARAM("Mix",0,1,0.5),"Tape-inspired soft saturation."),
    NEXUS_PLUGIN(bit_crusher,"Bit Crusher",creative,bit_crush,NEXUS_PARAM("Bits",2,16,8),NEXUS_PARAM("Dither",0,1,0),NEXUS_PARAM("Mix",0,1,1),NEXUS_PARAM("Level",0,2,1),"Reduces amplitude resolution."),
    NEXUS_PLUGIN(sample_reducer,"Sample Reducer",creative,sample_hold,NEXUS_PARAM("Rate",100,48000,8000),NEXUS_PARAM("Smoothing",0,1,0),NEXUS_PARAM("Mix",0,1,1),NEXUS_PARAM("Level",0,2,1),"Reduces effective sample rate."),
    NEXUS_PLUGIN(wavefolder,"Wavefolder",distortion,wavefold,NEXUS_PARAM("Fold",1,12,3),NEXUS_PARAM("Symmetry",-1,1,0),NEXUS_PARAM("Tone",0,1,0.5),NEXUS_PARAM("Mix",0,1,1),"Folds waveform into harmonic layers."),
    NEXUS_PLUGIN(waveshaper,"Custom Waveshaper",distortion,wavefold,NEXUS_PARAM("Curve",0,1,0.5),NEXUS_PARAM("Drive",1,12,2),NEXUS_PARAM("Bias",-1,1,0),NEXUS_PARAM("Mix",0,1,1),"Parameterized nonlinear curve."),
    NEXUS_PLUGIN(stereo_exciter,"Stereo Exciter",creative,saturation,NEXUS_PARAM("Amount",0,1,0.25),NEXUS_PARAM("Frequency",100,12000,3000),NEXUS_PARAM("Width",0,2,1.2),NEXUS_PARAM("Mix",0,1,0.5),"Harmonic enhancement stage."),
    NEXUS_PLUGIN(transient_gate,"Transient Gate",dynamics,transient,NEXUS_PARAM("Threshold",0.001,1,0.08),NEXUS_PARAM("Hold",0,500,30),NEXUS_PARAM("Release",1,1000,100),NEXUS_PARAM("Mix",0,1,1),"Envelope-controlled transient gate."),
    NEXUS_PLUGIN(auto_filter,"Auto Filter",modulation,auto_filter,NEXUS_PARAM("Base",20,18000,500),NEXUS_PARAM("Depth",0,1,0.7),NEXUS_PARAM("Rate",0.05,12,1),NEXUS_PARAM("Resonance",0,1,0.3),"LFO-driven filter sweep."),
    NEXUS_PLUGIN(wah,"Auto Wah",modulation,wah,NEXUS_PARAM("Sensitivity",0,1,0.5),NEXUS_PARAM("Frequency",200,2000,500),NEXUS_PARAM("Resonance",0,1,0.7),NEXUS_PARAM("Mix",0,1,0.7),"Envelope-driven wah response."),
    NEXUS_PLUGIN(frequency_shifter,"Frequency Shifter",creative,frequency_shift,NEXUS_PARAM("Frequency",-2000,2000,120),NEXUS_PARAM("Stereo",0,1,0.5),NEXUS_PARAM("Mix",0,1,1),NEXUS_PARAM("Level",0,2,1),"Frequency translation; analytic stage planned."),
    NEXUS_PLUGIN(spectral_freeze,"Spectral Freeze",creative,spectral_hold,NEXUS_PARAM("Capture",0,1,0),NEXUS_PARAM("Decay",0,1,0.1),NEXUS_PARAM("Mix",0,1,1),NEXUS_PARAM("Level",0,2,1),"Spectral hold slot; FFT engine is a separate stage."),
    NEXUS_PLUGIN(parametric_eq,"Parametric 3-Band EQ",equalizer,eq3,NEXUS_PARAM("Low dB",-12,12,0),NEXUS_PARAM("Mid dB",-12,12,0),NEXUS_PARAM("High dB",-12,12,0),NEXUS_PARAM("Mid Edge Hz",500,6000,2500),"Three-band low/mid/high tone shaping."),
    NEXUS_PLUGIN(vocal_eq,"Vocal Presence EQ",equalizer,eq3,NEXUS_PARAM("Low dB",-12,12,-2),NEXUS_PARAM("Body dB",-12,12,1),NEXUS_PARAM("Air dB",-12,12,2),NEXUS_PARAM("Presence Hz",1200,8000,3800),"Vocal-oriented low/body/presence/air shaping.")
}};

#undef NEXUS_PLUGIN
#undef NEXUS_PARAM

constexpr const BuiltinPluginDescriptor* find_builtin_plugin(BuiltinPluginId id) noexcept {
    for (const auto& plugin : kBuiltinPlugins) if (plugin.id == id) return &plugin;
    return nullptr;
}
constexpr bool builtin_plugin_ids_are_unique() noexcept {
    for (std::size_t i=0;i<kBuiltinPlugins.size();++i)
        for (std::size_t j=i+1;j<kBuiltinPlugins.size();++j)
            if (kBuiltinPlugins[i].id==kBuiltinPlugins[j].id) return false;
    return true;
}
static_assert(kBuiltinPlugins.size()==52,"NEXUS built-in effect catalogue must contain 52 entries");
static_assert(builtin_plugin_ids_are_unique(),"NEXUS built-in plugin IDs must be unique");

} // namespace nexus
