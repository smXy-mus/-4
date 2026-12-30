#include "nexus/poly_synth.hpp"
#include "nexus/builtin_synth_presets.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

using Event = nexus::PatternScheduler::Event;
using EventType = nexus::PatternScheduler::EventType;

int main() {
    nexus::PolySynth synth(48000);
    nexus::PatternScheduler::EventBuffer events;
    events.count = 1;
    events.events[0] = Event{0, EventType::note_on, 2, 69, 127, 10, 20};

    assert(synth.render(events, 256));
    assert(synth.active_voice_count() == 1);
    const float* track2 = synth.track_buffer(2);
    assert(track2 != nullptr);
    bool audible = false;
    for (std::size_t i = 0; i < 256; ++i)
        if (std::fabs(track2[i]) > 0.0001f) audible = true;
    assert(audible);
    for (std::size_t track = 0; track < 128; ++track) {
        if (track == 2) continue;
        const float* data = synth.track_buffer(track);
        for (std::size_t i = 0; i < 256; ++i) assert(data[i] == 0.0f);
    }

    // Note-off is matched by track + clip + note identity and releases smoothly.
    events.count = 1;
    events.events[0] = Event{0, EventType::note_off, 2, 69, 0, 10, 20};
    assert(synth.render(events, 256));
    assert(synth.active_voice_count() == 1);
    events.count = 0;
    for (int block = 0; block < 16; ++block)
        assert(synth.render(events, 256));
    assert(synth.active_voice_count() == 0);

    // Independent note IDs can overlap on the same pitch.
    events.count = 2;
    events.events[0] = Event{0, EventType::note_on, 0, 60, 100, 1, 1};
    events.events[1] = Event{0, EventType::note_on, 0, 60, 90, 1, 2};
    assert(synth.render(events, 64));
    assert(synth.active_voice_count() == 2);

    // Fixed polyphony: the 65th simultaneous note steals the oldest voice.
    synth.reset();
    events.count = 65;
    for (std::size_t i = 0; i < events.count; ++i)
        events.events[i] = Event{0, EventType::note_on, 0,
            static_cast<std::uint8_t>(48 + (i % 48)), 100, 3,
            static_cast<std::uint32_t>(i + 1)};
    assert(synth.render(events, 64));
    assert(synth.active_voice_count() == nexus::PolySynth::kMaxVoices);

    // Invalid block size, overflow and out-of-block events fail closed.
    assert(!synth.render(events, 0));
    events.overflow = true;
    assert(!synth.render(events, 64));
    events.overflow = false;
    events.count = 1;
    events.events[0] = Event{64, EventType::note_on, 0, 60, 100, 1, 1};
    assert(!synth.render(events, 64));

    synth.reset();
    assert(synth.active_voice_count() == 0);

    // Five selectable instruments use distinct oscillator architectures.
    // Compare complete rendered blocks, not merely catalogue labels.
    std::array<std::array<float,128>,5> renders{};
    const std::array<nexus::PolySynth::Instrument,5> instruments{{
        nexus::PolySynth::Instrument::analog_subtractive,
        nexus::PolySynth::Instrument::fm_bell,
        nexus::PolySynth::Instrument::wavetable,
        nexus::PolySynth::Instrument::pluck,
        nexus::PolySynth::Instrument::chip
    }};
    for(std::size_t kind=0;kind<instruments.size();++kind) {
        synth.reset();
        assert(synth.set_instrument(0,instruments[kind]));
        assert(synth.instrument(0)==instruments[kind]);
        events.count=1;
        events.events[0]=Event{0,EventType::note_on,0,60,110,7,static_cast<std::uint32_t>(kind+1)};
        assert(synth.render(events,128));
        const float* rendered=synth.track_buffer(0);
        for(std::size_t frame=0;frame<128;++frame)renders[kind][frame]=rendered[frame];
    }
    for(std::size_t a=0;a<renders.size();++a) {
        bool differs=false;
        for(std::size_t b=a+1;b<renders.size();++b) {
            double error=0.0;
            for(std::size_t frame=0;frame<128;++frame)
                error+=std::fabs(renders[a][frame]-renders[b][frame]);
            if(error>0.001)differs=true;
        }
        if(a+1<renders.size())assert(differs);
    }
    assert(nexus::kSynthPresets.size()==32);
    for(const auto& preset:nexus::kSynthPresets){
        nexus::PolySynth validation;
        assert(validation.set_instrument(0,preset.instrument));
        assert(validation.set_parameters(0,preset.parameters));
        assert(validation.parameters(0).attack==preset.parameters.attack);
    }
    // Longer attack produces a quieter onset than a short attack.
    nexus::PolySynth fast(48000),slow(48000);
    auto fastParams=nexus::PolySynth::Parameters{};fastParams.attack=0.001f;
    auto slowParams=nexus::PolySynth::Parameters{};slowParams.attack=0.5f;
    assert(fast.set_parameters(0,fastParams)&&slow.set_parameters(0,slowParams));
    events.count=1;events.events[0]=Event{0,EventType::note_on,0,60,127,1,1};
    assert(fast.render(events,64)&&slow.render(events,64));
    assert(std::fabs(fast.track_buffer(0)[63])>std::fabs(slow.track_buffer(0)[63]));
    // Oscillator controls alter the generated signal and remain bounded.
    nexus::PolySynth basicOsc(48000),wideOsc(48000);
    auto basic=nexus::PolySynth::Parameters{};basic.cutoff=1.0f;basic.osc_a=0.0f;basic.osc_b=0.0f;basic.osc_mix=0.0f;
    auto wide=basic;wide.osc_a=1.0f;wide.osc_b=2.0f;wide.osc_mix=0.75f;wide.detune=0.8f;wide.unison=0.9f;wide.pulse_width=0.25f;wide.sub_level=0.35f;wide.noise=0.05f;wide.fm_index=0.4f;wide.lfo_rate=5.0f;wide.lfo_depth=0.3f;wide.filter_env=0.5f;
    assert(basicOsc.set_parameters(0,basic)&&wideOsc.set_parameters(0,wide));
    events.count=1;events.events[0]=Event{0,EventType::note_on,0,60,127,1,99};
    assert(basicOsc.render(events,128)&&wideOsc.render(events,128));
    double oscillatorDifference=0.0;
    for(std::size_t frame=0;frame<128;++frame)oscillatorDifference+=std::fabs(basicOsc.track_buffer(0)[frame]-wideOsc.track_buffer(0)[frame]);
    assert(oscillatorDifference>0.01);
    auto bounded=wide;bounded.osc_a=9.0f;bounded.detune=-1.0f;bounded.noise=9.0f;
    assert(wideOsc.set_parameters(0,bounded));
    const auto clamped=wideOsc.parameters(0);
    assert(clamped.osc_a==4.0f&&clamped.detune==0.0f&&clamped.noise==0.5f);
    auto invalidOsc=wide;
    invalidOsc.fm_index=std::numeric_limits<float>::quiet_NaN();
    assert(!wideOsc.set_parameters(0,invalidOsc));

    assert(!synth.set_instrument(nexus::PolySynth::kMaxTracks,
                                 nexus::PolySynth::Instrument::chip));
    return 0;
}
