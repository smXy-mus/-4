#pragma once

#include "nexus/builtin_plugin_catalog.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nexus {

// One fixed-state mono/stereo effect instance. Instantiate on the control
// thread and keep it alive for the lifetime of the mixer slot. process() is
// bounded, allocation-free and lock-free; it must be called by one audio
// thread only. This is the first built-in DSP host, not a third-party ABI.
class BuiltinPluginInstance final {
public:
    static constexpr std::size_t kDelaySamples=1024;
    static constexpr std::size_t kParameterCount=4;

    bool configure(BuiltinPluginId id,std::uint32_t sample_rate=48000) noexcept {
        const auto* descriptor=find_builtin_plugin(id);
        if(!descriptor)return false;
        descriptor_=descriptor;
        sample_rate_=std::clamp<std::uint32_t>(sample_rate,8000,192000);
        for(std::size_t i=0;i<kParameterCount;++i)
            parameters_[i]=descriptor_->parameters[i].default_value;
        update_derived();
        reset();
        return true;
    }
    bool set_parameter(std::size_t index,float value) noexcept {
        if(!descriptor_||index>=kParameterCount||!std::isfinite(value))return false;
        const auto& p=descriptor_->parameters[index];
        parameters_[index]=std::clamp(value,p.minimum,p.maximum);
        update_derived();
        return true;
    }
    float parameter(std::size_t index) const noexcept {
        return index<kParameterCount?parameters_[index]:0.0f;
    }
    bool set_mix(float value) noexcept {
        if(!std::isfinite(value))return false;
        mix_=std::clamp(value,0.0f,1.0f);return true;
    }
    float mix() const noexcept { return mix_; }
    BuiltinPluginId id() const noexcept {
        return descriptor_?descriptor_->id:BuiltinPluginId::gain;
    }
    bool configured() const noexcept { return descriptor_!=nullptr; }
    void reset() noexcept {
        delay_left_.fill(0.0f);delay_right_.fill(0.0f);
        low_left_=low_right_=band_left_=band_right_=high_low_left_=high_low_right_=0.0f;
        envelope_left_=envelope_right_=0.0f;
        phase_=0.0;write_=0;held_left_=held_right_=0.0f;hold_counter_=0;
    }

    bool process(float* left,float* right,std::size_t frames) noexcept {
        if(!descriptor_||!left||!right||frames==0)return false;
        const auto& p=parameters_;
        const float mix=mix_;
        for(std::size_t i=0;i<frames;++i) {
            const float in_l=finite_or_zero(left[i]),in_r=finite_or_zero(right[i]);
            float l=in_l,r=in_r;
            const float mono=0.5f*(in_l+in_r);
            switch(descriptor_->algorithm) {
                case PluginAlgorithm::gain: {
                    const float g=std::clamp(p[0],0.0f,2.0f);
                    l*=g;r*=g;break;
                }
                case PluginAlgorithm::balance: {
                    l*=p[0]>0.0f?1.0f-p[0]:1.0f;
                    r*=p[0]<0.0f?1.0f+p[0]:1.0f;break;
                }
                case PluginAlgorithm::width: {
                    const float mid=0.5f*(l+r),side=0.5f*(l-r)*p[0];
                    l=mid+side;r=mid-side;break;
                }
                case PluginAlgorithm::dc_block:
                    low_left_=0.995f*low_left_+0.005f*l;
                    low_right_=0.995f*low_right_+0.005f*r;
                    l-=low_left_;r-=low_right_;break;
                case PluginAlgorithm::gate: {
                    const float threshold=gate_threshold_;
                    const float level=std::max(std::fabs(l),std::fabs(r));
                    const float target=level>=threshold?1.0f:std::pow(std::max(level/threshold,0.0001f),std::max(1.0f,p[1]));
                    const float coeff=target>envelope_left_?0.02f:0.002f;
                    envelope_left_+=coeff*(target-envelope_left_);
                    l*=envelope_left_;r*=envelope_left_;break;
                }
                case PluginAlgorithm::compressor: {
                    const float level=std::max(std::fabs(l),std::fabs(r));
                    envelope_left_=std::max(level,envelope_left_*0.995f);
                    if(envelope_left_>p[0]) {
                        const float target=p[0]+(envelope_left_-p[0])/std::max(1.0f,p[1]);
                        const float g=target/std::max(envelope_left_,0.000001f);
                        l*=g;r*=g;
                    }break;
                }
                case PluginAlgorithm::limiter: {
                    const float ceiling=std::clamp(p[0],0.01f,1.0f);
                    l=std::clamp(l,-ceiling,ceiling);r=std::clamp(r,-ceiling,ceiling);break;
                }
                case PluginAlgorithm::transient: {
                    const float level=std::fabs(mono);
                    const float transient=std::max(0.0f,level-envelope_left_);
                    envelope_left_+=0.01f*(level-envelope_left_);
                    const float g=std::clamp(1.0f+p[0]*transient-p[1]*envelope_left_,0.0f,3.0f);
                    l*=g;r*=g;break;
                }
                case PluginAlgorithm::one_pole_lowpass:
                    low_left_+=std::clamp(p[0]/static_cast<float>(sample_rate_),0.001f,1.0f)*(l-low_left_);
                    low_right_+=std::clamp(p[0]/static_cast<float>(sample_rate_),0.001f,1.0f)*(r-low_right_);
                    l=low_left_;r=low_right_;break;
                case PluginAlgorithm::one_pole_highpass: {
                    const float a=std::clamp(p[0]/static_cast<float>(sample_rate_),0.001f,0.99f);
                    low_left_+=a*(l-low_left_);low_right_+=a*(r-low_right_);
                    l-=low_left_;r-=low_right_;break;
                }
                case PluginAlgorithm::bandpass:
                case PluginAlgorithm::notch: {
                    const float a=std::clamp(p[0]/static_cast<float>(sample_rate_),0.001f,0.99f);
                    low_left_+=a*(l-low_left_);low_right_+=a*(r-low_right_);
                    const float hp_l=l-low_left_,hp_r=r-low_right_;
                    band_left_+=0.15f*(hp_l-band_left_);band_right_+=0.15f*(hp_r-band_right_);
                    if(descriptor_->algorithm==PluginAlgorithm::bandpass){l=band_left_;r=band_right_;}
                    else {l-=band_left_*p[2];r-=band_right_*p[2];}
                    break;
                }
                case PluginAlgorithm::phaser: {
                    const float a=0.35f+0.3f*static_cast<float>(std::sin(phase_));
                    const float yl=-a*l+low_left_;const float yr=-a*r+low_right_;
                    low_left_=l+a*yl;low_right_=r+a*yr;l=yl;r=yr;break;
                }
                case PluginAlgorithm::chorus:
                case PluginAlgorithm::delay:
                case PluginAlgorithm::reverb: {
                    std::size_t delay_samples=descriptor_->algorithm==PluginAlgorithm::chorus?
                        12u+static_cast<std::size_t>((0.5+0.5*std::sin(phase_))*std::clamp(p[1],0.0f,1.0f)*180.0):
                        std::clamp<std::size_t>(static_cast<std::size_t>(p[0]*sample_rate_/1000.0f),1,kDelaySamples-1);
                    const std::size_t read=(write_+kDelaySamples-delay_samples)%kDelaySamples;
                    const float dl=delay_left_[read],dr=delay_right_[read];
                    const float feedback=descriptor_->algorithm==PluginAlgorithm::reverb?0.72f:std::clamp(p[1],0.0f,0.9f);
                    delay_left_[write_]=in_l+dl*feedback;
                    delay_right_[write_]=in_r+dr*feedback;
                    l=descriptor_->algorithm==PluginAlgorithm::reverb?dl*0.65f:dl;
                    r=descriptor_->algorithm==PluginAlgorithm::reverb?dr*0.65f:dr;
                    write_=(write_+1)%kDelaySamples;break;
                }
                case PluginAlgorithm::tremolo:
                    l*=1.0f-p[1]*0.5f+0.5f*p[1]*static_cast<float>(std::sin(phase_));
                    r*=1.0f-p[1]*0.5f+0.5f*p[1]*static_cast<float>(std::sin(phase_));break;
                case PluginAlgorithm::ring_mod:
                case PluginAlgorithm::frequency_shift: {
                    const float carrier=static_cast<float>(std::sin(phase_));
                    l*=1.0f-p[1]+p[1]*carrier;r*=1.0f-p[1]+p[1]*carrier;break;
                }
                case PluginAlgorithm::saturation: {
                    const float drive=std::max(1.0f,p[0]);
                    l=std::tanh(l*drive)/drive_normalizer_;
                    r=std::tanh(r*drive)/drive_normalizer_;break;
                }
                case PluginAlgorithm::bit_crush: {
                    const float levels=bit_levels_;
                    l=std::round(l*levels)/levels;r=std::round(r*levels)/levels;break;
                }
                case PluginAlgorithm::sample_hold: {
                    const std::uint32_t period=std::max<std::uint32_t>(1,sample_rate_/
                        std::max<std::uint32_t>(1,static_cast<std::uint32_t>(p[0])));
                    if(hold_counter_++%period==0){held_left_=l;held_right_=r;}
                    l=held_left_;r=held_right_;break;
                }
                case PluginAlgorithm::wavefold: {
                    const float drive=std::max(1.0f,p[0]);
                    l=fold(l*drive);r=fold(r*drive);break;
                }
                case PluginAlgorithm::auto_filter:
                case PluginAlgorithm::wah: {
                    const float mod=descriptor_->algorithm==PluginAlgorithm::wah?
                        std::min(1.0f,static_cast<float>(std::fabs(mono))*4.0f):static_cast<float>(0.5+0.5*std::sin(phase_));
                    const float cutoff=std::clamp((p[0]+mod*p[1]*8000.0f)/static_cast<float>(sample_rate_),0.001f,0.99f);
                    low_left_+=cutoff*(l-low_left_);low_right_+=cutoff*(r-low_right_);
                    l=low_left_;r=low_right_;break;
                }
                case PluginAlgorithm::spectral_hold:
                    if(p[0]>0.5f){held_left_=0.999f*held_left_+0.001f*l;held_right_=0.999f*held_right_+0.001f*r;}
                    else {held_left_=l;held_right_=r;}
                    l=held_left_;r=held_right_;break;
                case PluginAlgorithm::eq3: {
                    const float lowA=std::clamp(180.0f/static_cast<float>(sample_rate_),0.001f,0.5f);
                    const float edge=std::clamp(p[3],500.0f,8000.0f);
                    const float edgeA=std::clamp(edge/static_cast<float>(sample_rate_),0.002f,0.75f);
                    low_left_+=lowA*(in_l-low_left_);low_right_+=lowA*(in_r-low_right_);
                    band_left_+=edgeA*(in_l-band_left_);band_right_+=edgeA*(in_r-band_right_);
                    high_low_left_+=std::clamp((edge*0.45f)/static_cast<float>(sample_rate_),0.001f,0.45f)*(in_l-high_low_left_);
                    high_low_right_+=std::clamp((edge*0.45f)/static_cast<float>(sample_rate_),0.001f,0.45f)*(in_r-high_low_right_);
                    const float lowL=low_left_,lowR=low_right_;
                    const float midL=high_low_left_-lowL,midR=high_low_right_-lowR;
                    const float highL=in_l-high_low_left_,highR=in_r-high_low_right_;
                    l=lowL*eq_low_gain_+midL*eq_mid_gain_+highL*eq_high_gain_;
                    r=lowR*eq_low_gain_+midR*eq_mid_gain_+highR*eq_high_gain_;
                    break;
                }
            }
            left[i]=in_l+(l-in_l)*mix;
            right[i]=in_r+(r-in_r)*mix;
            phase_+=phase_step_;
            if(phase_>=6.2831853071795864769)phase_-=6.2831853071795864769;
        }
        return true;
    }

private:
    void update_derived() noexcept {
        gate_threshold_=std::pow(10.0f,parameters_[0]/20.0f);
        bit_levels_=std::pow(2.0f,std::clamp(parameters_[0],2.0f,16.0f));
        drive_normalizer_=std::tanh(std::max(1.0f,parameters_[0]));
        eq_low_gain_=std::pow(10.0f,parameters_[0]/20.0f);eq_mid_gain_=std::pow(10.0f,parameters_[1]/20.0f);eq_high_gain_=std::pow(10.0f,parameters_[2]/20.0f);
        phase_step_=6.2831853071795864769*std::max(0.01f,parameters_[0])/
                    static_cast<double>(sample_rate_);
    }
    static float finite_or_zero(float x) noexcept { return std::isfinite(x)?x:0.0f; }
    static float fold(float x) noexcept {
        x=std::fmod(x+1.0f,4.0f);
        if(x<0.0f)x+=4.0f;
        return x<=2.0f?x-1.0f:3.0f-x;
    }
    const BuiltinPluginDescriptor* descriptor_=nullptr;
    std::uint32_t sample_rate_=48000;
    std::array<float,kParameterCount> parameters_{};
    float mix_=1.0f;
    std::array<float,kDelaySamples> delay_left_{},delay_right_{};
    float low_left_=0,low_right_=0,band_left_=0,band_right_=0,high_low_left_=0,high_low_right_=0;
    float envelope_left_=0,envelope_right_=0,held_left_=0,held_right_=0;
    std::uint64_t hold_counter_=0;
    std::size_t write_=0;
    double phase_=0.0;
    double phase_step_=0.0;
    float gate_threshold_=0.01f,bit_levels_=256.0f,drive_normalizer_=1.0f;
    float eq_low_gain_=1.0f,eq_mid_gain_=1.0f,eq_high_gain_=1.0f;
};

} // namespace nexus
