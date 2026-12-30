#pragma once

#include "nexus/pattern_scheduler.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nexus {

// Fixed-capacity multi-instrument voice engine. Instrument selection is per
// Playlist track; render() performs no allocation or synchronization.
class PolySynth final {
public:
    static constexpr std::size_t kMaxVoices = 64;
    static constexpr std::size_t kMaxTracks = 128;
    static constexpr std::size_t kMaxFrames = PatternScheduler::kMaxFrames;

    enum class Instrument : std::uint8_t { analog_subtractive=0, fm_bell=1, wavetable=2, pluck=3, chip=4 };

    struct Parameters { float attack=0.01f,decay=0.20f,sustain=0.72f,release=0.08f,cutoff=0.72f,resonance=0.10f; float osc_a=1.0f,osc_b=2.0f,osc_mix=0.35f,detune=0.08f,unison=0.0f,pulse_width=0.50f,sub_level=0.0f,fm_index=0.0f,noise=0.0f,lfo_rate=2.0f,lfo_depth=0.0f,filter_env=0.0f; };

    explicit PolySynth(std::uint32_t sample_rate = 48000) noexcept {
        if (sample_rate < 8000 || sample_rate > 192000) sample_rate = 48000;
        sample_rate_ = sample_rate;
        attack_step_ = kSustain / std::max(1.0, sample_rate_ * 0.005);
        for (std::size_t i = 0; i < kWaveSize; ++i) {
            const double phase=static_cast<double>(i)/kWaveSize;
            sine_[i]=std::sin(kTwoPi*phase);
            saw_[i]=static_cast<float>(2.0*phase-1.0);
            square_[i]=phase<0.5?1.0f:-1.0f;
            triangle_[i]=static_cast<float>(1.0-4.0*std::fabs(phase-0.5));
            const double additive=std::sin(kTwoPi*phase)+0.5*std::sin(2.0*kTwoPi*phase)+
                                  0.25*std::sin(3.0*kTwoPi*phase)+0.125*std::sin(5.0*kTwoPi*phase);
            wavetable_[i]=static_cast<float>(additive/1.875);
        }
        for (std::size_t pitch = 0; pitch < phase_steps_.size(); ++pitch) {
            const double frequency = 440.0 *
                std::pow(2.0, (static_cast<int>(pitch) - 69) / 12.0);
            phase_steps_[pitch] = frequency * kWaveSize / sample_rate_;
        }
        for (std::size_t track = 0; track < kMaxTracks; ++track)
            input_ptrs_[track] = track_buffers_[track].data();
    }

    bool render(const PatternScheduler::EventBuffer& events,
                std::size_t frame_count) noexcept {
        if (frame_count == 0 || frame_count > kMaxFrames ||
            events.count > events.events.size() || events.overflow) return false;

        std::uint16_t previous_offset = 0;
        for (std::size_t i = 0; i < events.count; ++i) {
            const auto& event = events.events[i];
            if (event.frame_offset >= frame_count || event.track >= kMaxTracks ||
                event.pitch > 127 ||
                (event.type == PatternScheduler::EventType::note_on &&
                 (event.velocity == 0 || event.velocity > 127)) ||
                (i != 0 && event.frame_offset < previous_offset)) return false;
            previous_offset = event.frame_offset;
        }

        for (auto& track : track_buffers_) track.fill(0.0f);
        std::size_t next_event = 0;
        for (std::size_t frame = 0; frame < frame_count; ++frame) {
            while (next_event < events.count &&
                   events.events[next_event].frame_offset == frame) {
                apply_event(events.events[next_event]);
                ++next_event;
            }

            for (Voice& voice : voices_) {
                if (!voice.active) continue;
                const auto& params=track_parameters_[voice.track];
                if(voice.envelope_stage==0) {
                    voice.level=std::min(1.0,voice.level+voice.attack_step);
                    if(voice.level>=1.0){voice.level=1.0;voice.envelope_stage=1;}
                } else if(voice.envelope_stage==1) {
                    voice.level=std::max(static_cast<double>(params.sustain),voice.level-voice.decay_step);
                    if(voice.level<=params.sustain)voice.envelope_stage=2;
                } else if(voice.envelope_stage==3) {
                    voice.level-=voice.release_step;
                    if(voice.level<=0.00001){voice=Voice{};continue;}
                }

                const double wave=render_voice_wave(voice);
                const double sample=wave*voice.level*voice.velocity_gain*kOutputGain;
                track_buffers_[voice.track][frame]+=static_cast<float>(sample);
                voice.phase+=voice.phase_step; if(voice.phase>=kWaveSize)voice.phase-=kWaveSize;
                voice.phase_b+=voice.phase_step_b; if(voice.phase_b>=kWaveSize)voice.phase_b-=kWaveSize;
                voice.phase_left+=voice.phase_step_left; if(voice.phase_left>=kWaveSize)voice.phase_left-=kWaveSize;
                voice.phase_right+=voice.phase_step_right; if(voice.phase_right>=kWaveSize)voice.phase_right-=kWaveSize;
                voice.mod_phase+=voice.mod_phase_step; if(voice.mod_phase>=kWaveSize)voice.mod_phase-=kWaveSize;
                voice.lfo_phase+=voice.lfo_phase_step; if(voice.lfo_phase>=kWaveSize)voice.lfo_phase-=kWaveSize;
                if(voice.instrument==Instrument::pluck)voice.pluck_decay*=0.99965;
            }
        }
        return true;
    }

    bool add_track_audio(std::size_t track,const float* mono,std::size_t frames) noexcept {
        if(track>=kMaxTracks||!mono||frames==0||frames>kMaxFrames)return false;
        for(std::size_t frame=0;frame<frames;++frame)if(std::isfinite(mono[frame]))
            track_buffers_[track][frame]+=mono[frame];
        return true;
    }
    const float* const* inputs() const noexcept { return input_ptrs_.data(); }
    const float* track_buffer(std::size_t track) const noexcept {
        return track < kMaxTracks ? track_buffers_[track].data() : nullptr;
    }
    std::size_t active_voice_count() const noexcept {
        std::size_t count = 0;
        for (const Voice& voice : voices_) if (voice.active) ++count;
        return count;
    }

    bool set_instrument(std::size_t track, Instrument instrument) noexcept {
        if(track>=kMaxTracks || static_cast<unsigned>(instrument)>static_cast<unsigned>(Instrument::chip))return false;
        track_instruments_[track]=instrument;
        return true;
    }
    Instrument instrument(std::size_t track) const noexcept {
        return track<kMaxTracks?track_instruments_[track]:Instrument::analog_subtractive;
    }
    bool set_parameters(std::size_t track,Parameters parameters) noexcept {
        if(track>=kMaxTracks||!std::isfinite(parameters.attack)||!std::isfinite(parameters.decay)||!std::isfinite(parameters.sustain)||!std::isfinite(parameters.release)||!std::isfinite(parameters.cutoff)||!std::isfinite(parameters.resonance)||!std::isfinite(parameters.osc_a)||!std::isfinite(parameters.osc_b)||!std::isfinite(parameters.osc_mix)||!std::isfinite(parameters.detune)||!std::isfinite(parameters.unison)||!std::isfinite(parameters.pulse_width)||!std::isfinite(parameters.sub_level)||!std::isfinite(parameters.fm_index)||!std::isfinite(parameters.noise)||!std::isfinite(parameters.lfo_rate)||!std::isfinite(parameters.lfo_depth)||!std::isfinite(parameters.filter_env))return false;
        parameters.attack=std::clamp(parameters.attack,0.001f,5.0f);parameters.decay=std::clamp(parameters.decay,0.001f,5.0f);parameters.sustain=std::clamp(parameters.sustain,0.0f,1.0f);parameters.release=std::clamp(parameters.release,0.001f,8.0f);parameters.cutoff=std::clamp(parameters.cutoff,0.01f,1.0f);parameters.resonance=std::clamp(parameters.resonance,0.0f,0.95f);parameters.osc_a=std::clamp(parameters.osc_a,0.0f,4.0f);parameters.osc_b=std::clamp(parameters.osc_b,0.0f,4.0f);parameters.osc_mix=std::clamp(parameters.osc_mix,0.0f,1.0f);parameters.detune=std::clamp(parameters.detune,0.0f,1.0f);parameters.unison=std::clamp(parameters.unison,0.0f,1.0f);parameters.pulse_width=std::clamp(parameters.pulse_width,0.05f,0.95f);parameters.sub_level=std::clamp(parameters.sub_level,0.0f,1.0f);parameters.fm_index=std::clamp(parameters.fm_index,0.0f,1.0f);parameters.noise=std::clamp(parameters.noise,0.0f,0.5f);parameters.lfo_rate=std::clamp(parameters.lfo_rate,0.05f,20.0f);parameters.lfo_depth=std::clamp(parameters.lfo_depth,0.0f,1.0f);parameters.filter_env=std::clamp(parameters.filter_env,-1.0f,1.0f);track_parameters_[track]=parameters;return true;
    }
    Parameters parameters(std::size_t track) const noexcept {return track<kMaxTracks?track_parameters_[track]:Parameters{};}

    void reset() noexcept {
        for (Voice& voice : voices_) voice = Voice{};
        for (auto& track : track_buffers_) track.fill(0.0f);
        age_counter_ = 0;
    }

private:
    static constexpr double kPi = 3.14159265358979323846;
    static constexpr double kTwoPi = 2.0 * kPi;
    static constexpr std::size_t kWaveSize = 2048;
    static constexpr double kSustain = 0.72;
    static constexpr double kOutputGain = 0.18;
    static constexpr double kReleaseSeconds = 0.08;

    struct Voice {
        bool active = false;
        bool releasing = false;
        std::uint8_t envelope_stage = 0;
        std::uint8_t track = 0;
        std::uint8_t pitch = 0;
        std::uint32_t clip_id = 0;
        std::uint32_t note_id = 0;
        std::uint64_t age = 0;
        double phase = 0.0, phase_b = 0.0, phase_left = 0.0, phase_right = 0.0;
        double phase_step = 0.0, phase_step_b = 0.0, phase_step_left = 0.0, phase_step_right = 0.0;
        double level = 0.0;
        double velocity_gain = 0.0;
        double release_step = 0.0;
        double attack_step = 0.0;
        double decay_step = 0.0;
        double mod_phase = 0.0, lfo_phase = 0.0;
        double mod_phase_step = 0.0, lfo_phase_step = 0.0;
        std::uint32_t noise_state = 1;
        double filter_state = 0.0;
        double pluck_decay = 1.0;
        Instrument instrument = Instrument::analog_subtractive;
    };

    static double table_read(const std::array<float,kWaveSize>& table,double phase) noexcept {
        while(phase>=static_cast<double>(kWaveSize))phase-=kWaveSize;
        while(phase<0.0)phase+=kWaveSize;
        const std::size_t index=static_cast<std::size_t>(phase);
        const std::size_t next=(index+1)&(kWaveSize-1);
        const double fraction=phase-static_cast<double>(index);
        return table[index]+(table[next]-table[index])*fraction;
    }
    static double poly_blep(double phase,double step) noexcept {
        double t=phase/kWaveSize;
        if(t<0.0)t+=1.0;else if(t>=1.0)t-=1.0;
        const double dt=std::clamp(step/kWaveSize,0.000001,0.49);
        if(t<dt){t/=dt;return t+t-t*t-1.0;}
        if(t>1.0-dt){t=(t-1.0)/dt;return t*t+t+t+1.0;}
        return 0.0;
    }
    double oscillator_sample(int shape,double phase,double pulse,double step) const noexcept {
        double t=phase/kWaveSize;
        if(t<0.0)t+=1.0;else if(t>=1.0)t-=1.0;
        switch(shape) {
            case 0:return table_read(sine_,phase);
            case 1:return 2.0*t-1.0-poly_blep(phase,step);
            case 2:{
                double value=t<pulse?1.0:-1.0;
                value+=poly_blep(phase,step);
                double edge=t-pulse;if(edge<0.0)edge+=1.0;
                value-=poly_blep(edge*kWaveSize,step);
                return value;
            }
            case 3:return table_read(triangle_,phase);
            default:return table_read(wavetable_,phase);
        }
    }
    double render_voice_wave(Voice& voice) const noexcept {
        const auto& p=track_parameters_[voice.track];
        const int shapeA=static_cast<int>(std::lround(p.osc_a));
        const int shapeB=static_cast<int>(std::lround(p.osc_b));
        const double lfo=table_read(sine_,voice.lfo_phase);
        const double mod=oscillator_sample(shapeB,voice.mod_phase,p.pulse_width,voice.mod_phase_step);
        const double fmPhase=voice.phase+lfo*p.lfo_depth*35.0+mod*p.fm_index*420.0;
        const double a=oscillator_sample(shapeA,fmPhase,p.pulse_width,voice.phase_step);
        const double b=oscillator_sample(shapeB,voice.phase_b,p.pulse_width,voice.phase_step_b);
        const double uni=std::clamp(static_cast<double>(p.unison),0.0,1.0);
        const double det=uni*0.025*kWaveSize;
        const double spread=(oscillator_sample(shapeA,voice.phase_left-det,p.pulse_width,voice.phase_step_left)+
                             oscillator_sample(shapeA,voice.phase_right+det,p.pulse_width,voice.phase_step_right))*0.5;
        double raw=(a*(1.0-p.osc_mix)+b*p.osc_mix)*(1.0-uni*0.28)+spread*(uni*0.28);
        raw+=oscillator_sample(0,voice.phase*0.5,p.pulse_width,voice.phase_step*0.5)*p.sub_level*0.5;
        voice.noise_state^=voice.noise_state<<13;voice.noise_state^=voice.noise_state>>17;voice.noise_state^=voice.noise_state<<5;
        const double noise=(static_cast<double>(voice.noise_state&0xffffu)/32767.5)-1.0;
        raw+=noise*p.noise;
        if(voice.instrument==Instrument::fm_bell){const double core=oscillator_sample(shapeA,fmPhase,p.pulse_width,voice.phase_step);raw=core*(1.0-p.osc_mix)+raw*p.osc_mix;}
        else if(voice.instrument==Instrument::wavetable){const double core=table_read(wavetable_,fmPhase);raw=core*(1.0-p.osc_mix)+raw*p.osc_mix;}
        else if(voice.instrument==Instrument::pluck){const double core=(0.72*table_read(sine_,voice.phase)+0.18*table_read(sine_,voice.phase*2.0)+0.10*table_read(sine_,voice.phase*3.0))*voice.pluck_decay;raw=core*(1.0-p.osc_mix)+raw*p.osc_mix;}
        else if(voice.instrument==Instrument::chip){const double core=0.65*table_read(square_,voice.phase)+0.35*table_read(triangle_,voice.phase);raw=core*(1.0-p.osc_mix)+raw*p.osc_mix;}
        if(voice.instrument==Instrument::analog_subtractive||p.cutoff<0.999f) {
            const double modCutoff=std::clamp(static_cast<double>(p.cutoff)+voice.level*p.filter_env*0.35+lfo*p.lfo_depth*0.20,0.01,1.0);
            const double cutoff=std::clamp(modCutoff*modCutoff*0.45,0.0005,0.45);
            voice.filter_state+=cutoff*(raw-voice.filter_state);
            voice.filter_state=std::clamp(voice.filter_state*(1.0+p.resonance*0.45),-1.5,1.5);
            raw=voice.filter_state;
        }
        return raw;
    }

    void apply_event(const PatternScheduler::Event& event) noexcept {
        if (event.type == PatternScheduler::EventType::note_off) {
            for (Voice& voice : voices_) {
                if (voice.active && voice.track == event.track &&
                    voice.clip_id == event.clip_id && voice.note_id == event.note_id) {
                    voice.releasing = true;voice.envelope_stage=3;
                    const auto& params=track_parameters_[voice.track];
                    voice.release_step=std::max(0.000001,voice.level/std::max(1.0,static_cast<double>(sample_rate_)*params.release));
                }
            }
            return;
        }

        Voice* target = nullptr;
        for (Voice& voice : voices_) if (!voice.active) {
            target = &voice;
            break;
        }
        if (target == nullptr) {
            target = &voices_[0];
            for (Voice& voice : voices_)
                if (voice.age < target->age) target = &voice;
        }

        *target = Voice{};
        target->active = true;
        target->track = event.track;
        target->pitch = event.pitch;
        target->clip_id = event.clip_id;
        target->note_id = event.note_id;
        target->age = ++age_counter_;
        target->phase_step = phase_steps_[event.pitch];
        const auto& params=track_parameters_[event.track];
        const double cents=static_cast<double>(params.detune)*50.0;
        target->phase_step_b=target->phase_step*std::pow(2.0,cents/1200.0);
        target->phase_step_left=target->phase_step*std::pow(2.0,-cents/1200.0);
        target->phase_step_right=target->phase_step*std::pow(2.0,cents/1200.0);
        target->phase_b=0.0;target->phase_left=kWaveSize*0.33;target->phase_right=kWaveSize*0.66;
        target->noise_state=event.note_id*747796405u+event.pitch*2891336453u+1u;
        target->lfo_phase_step=std::max(0.001,static_cast<double>(params.lfo_rate)*kWaveSize/sample_rate_);
        target->attack_step=1.0/std::max(1.0,static_cast<double>(sample_rate_)*params.attack);
        target->decay_step=(1.0-params.sustain)/std::max(1.0,static_cast<double>(sample_rate_)*params.decay);
        target->instrument=track_instruments_[event.track];
        target->mod_phase_step=target->phase_step*2.0;
        target->pluck_decay=1.0;
        target->velocity_gain = static_cast<double>(event.velocity) / 127.0;
    }

    std::uint32_t sample_rate_ = 48000;
    double attack_step_ = 0.0006;
    std::uint64_t age_counter_ = 0;
    std::array<Voice, kMaxVoices> voices_{};
    std::array<float,kWaveSize> sine_{};
    std::array<float,kWaveSize> saw_{};
    std::array<float,kWaveSize> square_{};
    std::array<float,kWaveSize> triangle_{};
    std::array<float,kWaveSize> wavetable_{};
    std::array<Instrument,kMaxTracks> track_instruments_{};
    std::array<Parameters,kMaxTracks> track_parameters_{};
    std::array<double, 128> phase_steps_{};
    std::array<std::array<float, kMaxFrames>, kMaxTracks> track_buffers_{};
    std::array<const float*, kMaxTracks> input_ptrs_{};
};

} // namespace nexus
