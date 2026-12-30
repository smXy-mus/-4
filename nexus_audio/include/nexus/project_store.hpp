#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <limits>
#include "nexus/mixer_model.hpp"
#include "nexus/mixer_graph.hpp"
#include "nexus/builtin_plugin_catalog.hpp"

namespace nexus {

struct ProjectData {
    struct ClipRecord {
        std::uint16_t start=0, length=0;
        std::uint8_t track=0, kind=0, active=0;
        std::uint32_t id=0;
        std::uint8_t muted=0;
        std::uint32_t source_offset_frames=0;
    };
    struct NoteRecord {
        std::uint16_t start=0, length=0;
        std::uint8_t pitch=0, velocity=0, active=0;
        std::uint32_t id=0;
    };
    std::array<ClipRecord,32> clips{};
    std::array<NoteRecord,256> notes{};
    std::array<std::array<std::uint8_t,16>,8> steps{};
    std::uint16_t bpm=128;
    std::uint8_t metronome=0;
    struct SendRecord { std::int16_t destination=-1; float level=0.0f; std::uint8_t active=0; };
    struct MixerChannelRecord {
        float gain=1.0f, pan=0.0f;
        std::uint8_t muted=0, solo=0;
        std::int16_t output=-1;
        std::array<SendRecord,4> sends{};
    };
    std::array<MixerChannelRecord,128> mixer{};
    float masterGain=1.0f;
    struct GraphNodeRecord {
        std::uint8_t outputType=3, outputIndex=0;
        struct SendRecord { std::uint8_t destinationType=3, destinationIndex=0; float level=0.0f; std::uint8_t active=0; };
        std::array<SendRecord,4> sends{};
    };
    struct GraphChannelRecord { float gain=1.0f, pan=0.0f; std::uint8_t muted=0, solo=0; };
    std::array<GraphNodeRecord,176> graph{};
    std::array<GraphChannelRecord,32> buses{};
    std::array<GraphChannelRecord,16> fxReturns{};
    std::array<std::uint8_t,6> instruments{};
    struct PluginRecord {
        std::uint16_t id=static_cast<std::uint16_t>(BuiltinPluginId::gain);
        std::uint8_t enabled=0;
        std::array<float,4> parameters{};
        float mix=1.0f;
    };
    std::array<std::array<PluginRecord,2>,6> plugins{};
    struct SynthRecord {float attack=0.01f,decay=0.20f,sustain=0.72f,release=0.08f,cutoff=0.72f,resonance=0.10f;float osc_a=1.0f,osc_b=2.0f,osc_mix=0.35f,detune=0.08f,unison=0.0f,pulse_width=0.50f,sub_level=0.0f,fm_index=0.0f,noise=0.0f,lfo_rate=2.0f,lfo_depth=0.0f,filter_env=0.0f;};
    std::array<SynthRecord,6> synths{};
};

class ProjectStore {
public:
    static constexpr std::uint16_t kVersion=9;
    static constexpr std::size_t kMaxBytes=16384;
    static constexpr std::size_t kV5PayloadBytes=
        32*12 + 256*11 + 128 + 3 + 4 + 128*40 + (32+16)*10 + 176*(2+4*7);
    static constexpr std::size_t kV6PayloadBytes=kV5PayloadBytes+6+6*2*(2+1+4*4+4);
    static constexpr std::size_t kV7PayloadBytes=kV6PayloadBytes+6*6*4;
    static constexpr std::size_t kV8PayloadBytes=kV7PayloadBytes+32*4;
    static constexpr std::size_t kV9PayloadBytes=kV8PayloadBytes+6*12*4;
    static_assert(16+kV9PayloadBytes<=kMaxBytes,"NXA v9 payload exceeds fixed project buffer");

    static bool save(const char* path,const ProjectData& data) noexcept {
        if(!path || !*path || data.bpm<20 || data.bpm>300 || data.metronome>1) return false;
        std::array<std::uint8_t,kMaxBytes> bytes{};
        std::size_t p=16;
        for(const auto& c:data.clips) {
            if(c.active>1 || c.muted>1 || (c.active && (c.track>=6 || c.kind>1 ||
                c.start>=16 || c.length==0 || c.length>16-c.start || c.id==0))) return false;
            put16(bytes,p,c.start); put16(bytes,p,c.length);
            put8(bytes,p,c.track); put8(bytes,p,c.kind); put8(bytes,p,c.active); put32(bytes,p,c.id); put8(bytes,p,c.muted);
        }
        for(const auto& n:data.notes) {
            if(n.active>1 || (n.active && (n.start>=256 || n.length==0 ||
                n.length>256-n.start || n.pitch>127 || n.velocity==0 ||
                n.velocity>127 || n.id==0))) return false;
            put16(bytes,p,n.start); put16(bytes,p,n.length);
            put8(bytes,p,n.pitch); put8(bytes,p,n.velocity); put8(bytes,p,n.active); put32(bytes,p,n.id);
        }
        for(const auto& row:data.steps) for(std::uint8_t v:row) {
            if(v>1) return false;
            put8(bytes,p,v);
        }
        put16(bytes,p,data.bpm); put8(bytes,p,data.metronome);
        if(!valid_gain(data.masterGain)) return false;
        put32(bytes,p,float_bits(data.masterGain));
        MixerModel routingValidator;
        for(std::size_t i=0;i<data.mixer.size();++i) {
            const auto& channel=data.mixer[i];
            if(!valid_gain(channel.gain) || !std::isfinite(channel.pan) || channel.pan < -1.0f || channel.pan > 1.0f ||
               channel.muted>1 || channel.solo>1) return false;
            if(!routingValidator.set_output(i,channel.output)) return false;
            for(std::size_t j=0;j<channel.sends.size();++j) {
                const auto& send=channel.sends[j];
                if(send.active>1 || !routingValidator.set_send(i,j,send.destination,send.active?send.level:0.0f)) return false;
                if((send.active && send.level<=0.0f) || (!send.active && send.level!=0.0f)) return false;
            }
        }
        for(const auto& channel:data.mixer) {
            put32(bytes,p,float_bits(channel.gain)); put32(bytes,p,float_bits(channel.pan));
            put8(bytes,p,channel.muted); put8(bytes,p,channel.solo);
            put16(bytes,p,static_cast<std::uint16_t>(channel.output));
            for(const auto& send:channel.sends) {
                put16(bytes,p,static_cast<std::uint16_t>(send.destination));
                put32(bytes,p,float_bits(send.level)); put8(bytes,p,send.active);
            }
        }
        MixerGraphModel graphValidator;
        for(std::size_t i=0;i<data.buses.size();++i) {
            const auto& c=data.buses[i];
            if(!valid_graph_channel(c) || !graphValidator.set_bus_controls(i,{c.gain,c.pan,c.muted!=0,c.solo!=0})) return false;
            put_graph_channel(bytes,p,c);
        }
        for(std::size_t i=0;i<data.fxReturns.size();++i) {
            const auto& c=data.fxReturns[i];
            if(!valid_graph_channel(c) || !graphValidator.set_fx_controls(i,{c.gain,c.pan,c.muted!=0,c.solo!=0})) return false;
            put_graph_channel(bytes,p,c);
        }
        for(std::size_t i=0;i<data.graph.size();++i) {
            const auto& node=data.graph[i];
            const auto source=graph_node(i);
            if(!graphValidator.set_output(source,graph_ref(node.outputType,node.outputIndex))) return false;
            for(std::size_t j=0;j<node.sends.size();++j) {
                const auto& send=node.sends[j];
                if(send.active>1 || !std::isfinite(send.level) ||
                   !graphValidator.set_send(source,j,graph_ref(send.destinationType,send.destinationIndex),send.active?send.level:0.0f) ||
                   (send.active && send.level<=0.0f) || (!send.active && send.level!=0.0f)) return false;
            }
        }
        for(const auto& node:data.graph) {
            put8(bytes,p,node.outputType); put8(bytes,p,node.outputIndex);
            for(const auto& send:node.sends) {
                put8(bytes,p,send.destinationType); put8(bytes,p,send.destinationIndex);
                put32(bytes,p,float_bits(send.level)); put8(bytes,p,send.active);
            }
        }
        for(const auto instrument:data.instruments)if(instrument>4)return false;
        for(const auto instrument:data.instruments)put8(bytes,p,instrument);
        for(const auto& track:data.plugins)for(const auto& plugin:track) {
            if(plugin.enabled>1)return false;
            if(plugin.enabled) {
                const auto* descriptor=find_builtin_plugin(static_cast<BuiltinPluginId>(plugin.id));
                if(!descriptor||!std::isfinite(plugin.mix)||plugin.mix<0.0f||plugin.mix>1.0f)return false;
                for(std::size_t parameter=0;parameter<plugin.parameters.size();++parameter) {
                    const float value=plugin.parameters[parameter];
                    if(!std::isfinite(value)||value<descriptor->parameters[parameter].minimum||
                       value>descriptor->parameters[parameter].maximum)return false;
                }
            }
            put16(bytes,p,plugin.id);put8(bytes,p,plugin.enabled);
            for(const float value:plugin.parameters)put32(bytes,p,float_bits(value));
            put32(bytes,p,float_bits(plugin.mix));
        }
        for(const auto& synth:data.synths) {
            const float values[]={synth.attack,synth.decay,synth.sustain,synth.release,synth.cutoff,synth.resonance};
            for(const float value:values)if(!std::isfinite(value))return false;
            if(synth.attack<0.001f||synth.attack>5.0f||synth.decay<0.001f||synth.decay>5.0f||
               synth.sustain<0.0f||synth.sustain>1.0f||synth.release<0.001f||synth.release>8.0f||
               synth.cutoff<0.01f||synth.cutoff>1.0f||synth.resonance<0.0f||synth.resonance>0.95f)return false;
            for(const float value:values)put32(bytes,p,float_bits(value));
        }
        for(const auto& clip:data.clips)put32(bytes,p,clip.source_offset_frames);
        for(const auto& synth:data.synths) {
            const float oscillatorValues[]={synth.osc_a,synth.osc_b,synth.osc_mix,synth.detune,synth.unison,synth.pulse_width,synth.sub_level,synth.fm_index,synth.noise,synth.lfo_rate,synth.lfo_depth,synth.filter_env};
            for(const float value:oscillatorValues)if(!std::isfinite(value))return false;
            if(synth.osc_a<0.0f||synth.osc_a>4.0f||synth.osc_b<0.0f||synth.osc_b>4.0f||synth.osc_mix<0.0f||synth.osc_mix>1.0f||synth.detune<0.0f||synth.detune>1.0f||synth.unison<0.0f||synth.unison>1.0f||synth.pulse_width<0.05f||synth.pulse_width>0.95f||synth.sub_level<0.0f||synth.sub_level>1.0f||synth.fm_index<0.0f||synth.fm_index>1.0f||synth.noise<0.0f||synth.noise>0.5f||synth.lfo_rate<0.05f||synth.lfo_rate>20.0f||synth.lfo_depth<0.0f||synth.lfo_depth>1.0f||synth.filter_env< -1.0f||synth.filter_env>1.0f)return false;
            for(const float value:oscillatorValues)put32(bytes,p,float_bits(value));
        }
        if(p>kMaxBytes) return false;
        const std::uint32_t payloadSize=static_cast<std::uint32_t>(p-16);
        bytes[0]='N';bytes[1]='X';bytes[2]='A';bytes[3]='P';
        bytes[4]=static_cast<std::uint8_t>(kVersion);bytes[5]=static_cast<std::uint8_t>(kVersion>>8);
        for(int i=0;i<4;++i)bytes[8+i]=static_cast<std::uint8_t>(payloadSize>>(i*8));
        const std::uint32_t crc=crc32(bytes.data()+16,payloadSize);
        for(int i=0;i<4;++i)bytes[12+i]=static_cast<std::uint8_t>(crc>>(i*8));

        char temp[1024]{};
        const std::size_t pathLength=std::strlen(path);
        if(pathLength+4>=sizeof(temp))return false;
        std::memcpy(temp,path,pathLength);
        std::memcpy(temp+pathLength,".tmp",5);
        std::FILE* f=std::fopen(temp,"wb");
        if(!f)return false;
        const bool wrote=std::fwrite(bytes.data(),1,p,f)==p;
        const bool flushed=std::fflush(f)==0;
        const bool closed=std::fclose(f)==0;
        if(!wrote||!flushed||!closed){std::remove(temp);return false;}
        if(std::rename(temp,path)!=0){std::remove(temp);return false;}
        return true;
    }

    static bool load(const char* path,ProjectData& out) noexcept {
        if(!path || !*path)return false;
        std::array<std::uint8_t,kMaxBytes> bytes{};
        std::FILE* f=std::fopen(path,"rb");
        if(!f)return false;
        const std::size_t size=std::fread(bytes.data(),1,bytes.size(),f);
        const int extra=std::fgetc(f);
        const bool ioError=std::ferror(f)!=0;
        std::fclose(f);
        if(ioError||extra!=EOF||size<16)return false;
        if(bytes[0]!='N'||bytes[1]!='X'||bytes[2]!='A'||bytes[3]!='P'||bytes[6]!=0||bytes[7]!=0)return false;
        const std::uint16_t version=get16(bytes,4);
        const std::uint32_t payload=get32(bytes,8);
        const std::uint32_t expected=get32(bytes,12);
        if((version!=1&&version!=2&&version!=3&&version!=4&&version!=5&&version!=6&&version!=7&&version!=8&&version!=kVersion)||payload!=size-16||crc32(bytes.data()+16,payload)!=expected)return false;

        ProjectData candidate{};
        std::size_t p=16;
        for(auto& c:candidate.clips) {
            c.start=take16(bytes,p);c.length=take16(bytes,p);
            c.track=get8(bytes,p);c.kind=get8(bytes,p);c.active=get8(bytes,p);c.id=take32(bytes,p);c.muted=version>=2?get8(bytes,p):0;
            if(c.active>1||c.muted>1||(c.active&&(c.track>=6||c.kind>1||c.start>=16||c.length==0||c.length>16-c.start||c.id==0)))return false;
        }
        for(auto& n:candidate.notes) {
            n.start=take16(bytes,p);n.length=take16(bytes,p);
            n.pitch=get8(bytes,p);n.velocity=get8(bytes,p);n.active=get8(bytes,p);n.id=take32(bytes,p);
            if(n.active>1||(n.active&&(n.start>=256||n.length==0||n.length>256-n.start||n.pitch>127||n.velocity==0||n.velocity>127||n.id==0)))return false;
        }
        for(auto& row:candidate.steps)for(auto& v:row){v=get8(bytes,p);if(v>1)return false;}
        candidate.bpm=take16(bytes,p);candidate.metronome=get8(bytes,p);
        if(candidate.bpm<20||candidate.bpm>300||candidate.metronome>1)return false;
        if(version>=3) {
            candidate.masterGain=bits_float(take32(bytes,p));
            if(!valid_gain(candidate.masterGain)) return false;
            for(auto& channel:candidate.mixer) {
                channel.gain=bits_float(take32(bytes,p)); channel.pan=bits_float(take32(bytes,p));
                channel.muted=get8(bytes,p); channel.solo=get8(bytes,p);
                if(!valid_gain(channel.gain)||!std::isfinite(channel.pan)||channel.pan < -1.0f||channel.pan > 1.0f||
                   channel.muted>1||channel.solo>1) return false;
                if(version>=4) {
                    channel.output=take_destination(bytes,p);
                    for(auto& send:channel.sends) {
                        send.destination=static_cast<std::int16_t>(take16(bytes,p));
                        send.level=bits_float(take32(bytes,p)); send.active=get8(bytes,p);
                    }
                }
            }
        }
        if(version>=5) {
            for(auto& c:candidate.buses) { c=take_graph_channel(bytes,p); if(!valid_graph_channel(c)) return false; }
            for(auto& c:candidate.fxReturns) { c=take_graph_channel(bytes,p); if(!valid_graph_channel(c)) return false; }
            for(auto& node:candidate.graph) {
                node.outputType=get8(bytes,p); node.outputIndex=get8(bytes,p);
                for(auto& send:node.sends) {
                    send.destinationType=get8(bytes,p); send.destinationIndex=get8(bytes,p);
                    send.level=bits_float(take32(bytes,p)); send.active=get8(bytes,p);
                }
            }
        }
        if(version>=6) {
            for(auto& instrument:candidate.instruments){instrument=get8(bytes,p);if(instrument>4)return false;}
            for(auto& track:candidate.plugins)for(auto& plugin:track) {
                plugin.id=take16(bytes,p);plugin.enabled=get8(bytes,p);
                for(auto& value:plugin.parameters)value=bits_float(take32(bytes,p));
                plugin.mix=bits_float(take32(bytes,p));
                if(plugin.enabled>1)return false;
                if(plugin.enabled) {
                    const auto* descriptor=find_builtin_plugin(static_cast<BuiltinPluginId>(plugin.id));
                    if(!descriptor||!std::isfinite(plugin.mix)||plugin.mix<0.0f||plugin.mix>1.0f)return false;
                    for(std::size_t parameter=0;parameter<plugin.parameters.size();++parameter) {
                        const float value=plugin.parameters[parameter];
                        if(!std::isfinite(value)||value<descriptor->parameters[parameter].minimum||
                           value>descriptor->parameters[parameter].maximum)return false;
                    }
                }
            }
        }
        if(version>=7)for(auto& synth:candidate.synths) {
            synth.attack=bits_float(take32(bytes,p));synth.decay=bits_float(take32(bytes,p));
            synth.sustain=bits_float(take32(bytes,p));synth.release=bits_float(take32(bytes,p));
            synth.cutoff=bits_float(take32(bytes,p));synth.resonance=bits_float(take32(bytes,p));
            const float values[]={synth.attack,synth.decay,synth.sustain,synth.release,synth.cutoff,synth.resonance};
            for(const float value:values)if(!std::isfinite(value))return false;
            if(synth.attack<0.001f||synth.attack>5.0f||synth.decay<0.001f||synth.decay>5.0f||
               synth.sustain<0.0f||synth.sustain>1.0f||synth.release<0.001f||synth.release>8.0f||
               synth.cutoff<0.01f||synth.cutoff>1.0f||synth.resonance<0.0f||synth.resonance>0.95f)return false;
        }
        if(version>=8)for(auto& clip:candidate.clips)clip.source_offset_frames=take32(bytes,p);
        if(version>=9)for(auto& synth:candidate.synths) {
            float* values[]={&synth.osc_a,&synth.osc_b,&synth.osc_mix,&synth.detune,&synth.unison,&synth.pulse_width,&synth.sub_level,&synth.fm_index,&synth.noise,&synth.lfo_rate,&synth.lfo_depth,&synth.filter_env};
            for(float* value:values){*value=bits_float(take32(bytes,p));if(!std::isfinite(*value))return false;}
            if(synth.osc_a<0.0f||synth.osc_a>4.0f||synth.osc_b<0.0f||synth.osc_b>4.0f||synth.osc_mix<0.0f||synth.osc_mix>1.0f||synth.detune<0.0f||synth.detune>1.0f||synth.unison<0.0f||synth.unison>1.0f||synth.pulse_width<0.05f||synth.pulse_width>0.95f||synth.sub_level<0.0f||synth.sub_level>1.0f||synth.fm_index<0.0f||synth.fm_index>1.0f||synth.noise<0.0f||synth.noise>0.5f||synth.lfo_rate<0.05f||synth.lfo_rate>20.0f||synth.lfo_depth<0.0f||synth.lfo_depth>1.0f||synth.filter_env< -1.0f||synth.filter_env>1.0f)return false;
        }
        if(p!=size)return false;
        MixerGraphModel graphValidator;
        if(version>=5) {
            for(std::size_t i=0;i<candidate.buses.size();++i) {
                const auto& c=candidate.buses[i];
                if(!graphValidator.set_bus_controls(i,{c.gain,c.pan,c.muted!=0,c.solo!=0})) return false;
            }
            for(std::size_t i=0;i<candidate.fxReturns.size();++i) {
                const auto& c=candidate.fxReturns[i];
                if(!graphValidator.set_fx_controls(i,{c.gain,c.pan,c.muted!=0,c.solo!=0})) return false;
            }
            for(std::size_t i=0;i<candidate.graph.size();++i)
                if(!graphValidator.set_output(graph_node(i),graph_ref(candidate.graph[i].outputType,candidate.graph[i].outputIndex))) return false;
            for(std::size_t i=0;i<candidate.graph.size();++i)
                for(std::size_t j=0;j<candidate.graph[i].sends.size();++j) {
                    const auto& send=candidate.graph[i].sends[j];
                    if(send.active>1 || !std::isfinite(send.level) ||
                       !graphValidator.set_send(graph_node(i),j,graph_ref(send.destinationType,send.destinationIndex),send.active?send.level:0.0f) ||
                       (send.active && send.level<=0.0f) || (!send.active && send.level!=0.0f)) return false;
                }
        }
        MixerModel routingValidator;
        for(std::size_t i=0;i<candidate.mixer.size();++i) {
            const auto& channel=candidate.mixer[i];
            if(!routingValidator.set_output(i,channel.output)) return false;
            for(std::size_t j=0;j<channel.sends.size();++j) {
                const auto& send=channel.sends[j];
                if(send.active>1 || !std::isfinite(send.level) ||
                   !routingValidator.set_send(i,j,send.destination,send.active?send.level:0.0f) ||
                   (send.active && send.level<=0.0f) || (!send.active && send.level!=0.0f)) return false;
            }
        }
        out=candidate;
        return true;
    }

private:
    static bool valid_graph_channel(const ProjectData::GraphChannelRecord& c) noexcept {
        return valid_gain(c.gain) && std::isfinite(c.pan) && c.pan>=-1.0f && c.pan<=1.0f && c.muted<=1 && c.solo<=1;
    }
    static void put_graph_channel(std::array<std::uint8_t,kMaxBytes>& b,std::size_t& p,const ProjectData::GraphChannelRecord& c) noexcept {
        put32(b,p,float_bits(c.gain)); put32(b,p,float_bits(c.pan)); put8(b,p,c.muted); put8(b,p,c.solo);
    }
    static ProjectData::GraphChannelRecord take_graph_channel(const std::array<std::uint8_t,kMaxBytes>& b,std::size_t& p) noexcept {
        ProjectData::GraphChannelRecord c{}; c.gain=bits_float(take32(b,p)); c.pan=bits_float(take32(b,p)); c.muted=get8(b,p); c.solo=get8(b,p); return c;
    }
    static MixerGraphModel::NodeRef graph_node(std::size_t index) noexcept {
        if(index<128)return MixerGraphModel::NodeRef::track(static_cast<std::uint8_t>(index));
        if(index<160)return MixerGraphModel::NodeRef::bus(static_cast<std::uint8_t>(index-128));
        return MixerGraphModel::NodeRef::fx(static_cast<std::uint8_t>(index-160));
    }
    static MixerGraphModel::NodeRef graph_ref(std::uint8_t type,std::uint8_t index) noexcept {
        switch(static_cast<MixerGraphModel::NodeType>(type)) {
            case MixerGraphModel::NodeType::track:return MixerGraphModel::NodeRef::track(index);
            case MixerGraphModel::NodeType::bus:return MixerGraphModel::NodeRef::bus(index);
            case MixerGraphModel::NodeType::fx_return:return MixerGraphModel::NodeRef::fx(index);
            case MixerGraphModel::NodeType::master:return index==0?MixerGraphModel::NodeRef::master():MixerGraphModel::NodeRef::track(255);
            default:return MixerGraphModel::NodeRef::track(255);
        }
    }
    static bool valid_gain(float value) noexcept { return std::isfinite(value) && value >= 0.0f && value <= 2.0f; }
    static std::uint32_t float_bits(float value) noexcept { std::uint32_t bits=0; std::memcpy(&bits,&value,sizeof(bits)); return bits; }
    static float bits_float(std::uint32_t bits) noexcept { float value=0.0f; std::memcpy(&value,&bits,sizeof(value)); return value; }
    static void put8(std::array<std::uint8_t,kMaxBytes>& b,std::size_t& p,std::uint8_t v) noexcept {b[p++]=v;}
    static void put16(std::array<std::uint8_t,kMaxBytes>& b,std::size_t& p,std::uint16_t v) noexcept {put8(b,p,static_cast<std::uint8_t>(v));put8(b,p,static_cast<std::uint8_t>(v>>8));}
    static void put32(std::array<std::uint8_t,kMaxBytes>& b,std::size_t& p,std::uint32_t v) noexcept {for(int i=0;i<4;++i)put8(b,p,static_cast<std::uint8_t>(v>>(i*8)));}
    static std::uint8_t get8(const std::array<std::uint8_t,kMaxBytes>& b,std::size_t& p) noexcept {return b[p++];}
    static std::uint16_t take16(const std::array<std::uint8_t,kMaxBytes>& b,std::size_t& p) noexcept {const auto a=get8(b,p);return static_cast<std::uint16_t>(a|(static_cast<std::uint16_t>(get8(b,p))<<8));}
    static std::int16_t take_destination(const std::array<std::uint8_t,kMaxBytes>& b,std::size_t& p) noexcept {const auto raw=take16(b,p);return raw==0xFFFFu?-1:(raw<128u?static_cast<std::int16_t>(raw):static_cast<std::int16_t>(-2));}
    static std::uint32_t take32(const std::array<std::uint8_t,kMaxBytes>& b,std::size_t& p) noexcept {std::uint32_t v=0;for(int i=0;i<4;++i)v|=static_cast<std::uint32_t>(get8(b,p))<<(i*8);return v;}
    static std::uint16_t get16(const std::array<std::uint8_t,kMaxBytes>& b,std::size_t p) noexcept {return static_cast<std::uint16_t>(b[p]|(static_cast<std::uint16_t>(b[p+1])<<8));}
    static std::uint32_t get32(const std::array<std::uint8_t,kMaxBytes>& b,std::size_t p) noexcept {return static_cast<std::uint32_t>(b[p])|(static_cast<std::uint32_t>(b[p+1])<<8)|(static_cast<std::uint32_t>(b[p+2])<<16)|(static_cast<std::uint32_t>(b[p+3])<<24);}
    static std::uint32_t crc32(const std::uint8_t* data,std::size_t size) noexcept {
        std::uint32_t crc=0xFFFFFFFFu;
        for(std::size_t i=0;i<size;++i){crc^=data[i];for(int bit=0;bit<8;++bit)crc=(crc>>1)^(0xEDB88320u&static_cast<std::uint32_t>(-static_cast<std::int32_t>(crc&1u)));}
        return ~crc;
    }
};

} // namespace nexus
