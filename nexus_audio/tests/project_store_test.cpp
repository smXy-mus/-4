#include "nexus/project_store.hpp"
#include "nexus/playlist_model.hpp"
#include "nexus/piano_roll_model.hpp"
#include <array>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <limits>

int main() {
    const char* path="nexus_project_store_test.nxa";
    std::remove(path);
    nexus::ProjectData source{};
    source.bpm=137;
    source.metronome=1;
    source.clips[0]={2,4,3,1,1,17};
    source.clips[0].muted=1;
    source.clips[0].source_offset_frames=123456;
    source.notes[0]={12,3,64,111,1,42};
    source.notes[9]={220,12,127,1,1,77};
    source.steps[0][0]=1;
    source.masterGain=0.75f;
    source.mixer[4].gain=1.25f;
    source.mixer[4].pan=-0.5f;
    source.mixer[4].muted=1;
    source.mixer[4].solo=1;
    source.mixer[4].output=5;
    source.mixer[4].sends[0]={6,0.35f,1};
    source.buses[1]={0.8f,-0.2f,1,0};
    source.fxReturns[2]={0.65f,0.3f,0,1};
    source.graph[0].outputType=1; source.graph[0].outputIndex=1;
    source.graph[129].outputType=2; source.graph[129].outputIndex=2;
    source.graph[162].outputType=3; source.graph[162].outputIndex=0;
    source.graph[3].outputType=1; source.graph[3].outputIndex=1;
    source.graph[3].sends[0]={2,2,0.4f,1};
    source.steps[7][15]=1;
    source.instruments[0]=2;
    source.synths[0]={0.35f,0.8f,0.61f,1.4f,0.42f,0.73f};
    source.synths[0].osc_a=4.0f;source.synths[0].osc_b=2.0f;source.synths[0].osc_mix=0.67f;source.synths[0].detune=0.42f;source.synths[0].unison=0.81f;source.synths[0].pulse_width=0.31f;source.synths[0].sub_level=0.22f;source.synths[0].fm_index=0.55f;source.synths[0].noise=0.07f;source.synths[0].lfo_rate=4.5f;source.synths[0].lfo_depth=0.63f;source.synths[0].filter_env=-0.4f;
    source.plugins[0][0].id=static_cast<std::uint16_t>(nexus::BuiltinPluginId::overdrive);
    source.plugins[0][0].enabled=1;
    source.plugins[0][0].mix=0.75f;
    const auto* overdrive=nexus::find_builtin_plugin(nexus::BuiltinPluginId::overdrive);
    assert(overdrive);
    for(std::size_t p=0;p<4;++p)source.plugins[0][0].parameters[p]=overdrive->parameters[p].default_value;
    assert(nexus::ProjectStore::save(path,source));

    nexus::ProjectData loaded{};
    assert(nexus::ProjectStore::load(path,loaded));
    assert(loaded.bpm==137 && loaded.metronome==1);
    assert(loaded.clips[0].start==2 && loaded.clips[0].length==4);
    assert(loaded.clips[0].track==3 && loaded.clips[0].kind==1);
    assert(loaded.clips[0].id==17 && loaded.clips[0].active==1 && loaded.clips[0].muted==1);
    assert(loaded.clips[0].source_offset_frames==123456);
    assert(loaded.notes[0].pitch==64 && loaded.notes[0].velocity==111);
    assert(loaded.notes[9].start==220 && loaded.notes[9].length==12);
    assert(loaded.steps[0][0]==1 && loaded.steps[7][15]==1);
    assert(loaded.masterGain==0.75f);
    assert(loaded.mixer[4].gain==1.25f && loaded.mixer[4].pan==-0.5f);
    assert(loaded.mixer[4].muted==1 && loaded.mixer[4].solo==1);
    assert(loaded.mixer[4].output==5);
    assert(loaded.mixer[4].sends[0].destination==6 && loaded.mixer[4].sends[0].active==1);
    assert(std::fabs(loaded.mixer[4].sends[0].level-0.35f)<0.0001f);
    assert(loaded.buses[1].gain==0.8f && loaded.buses[1].muted==1);
    assert(loaded.fxReturns[2].gain==0.65f && loaded.fxReturns[2].solo==1);
    assert(loaded.graph[0].outputType==1 && loaded.graph[0].outputIndex==1);
    assert(loaded.graph[129].outputType==2 && loaded.graph[129].outputIndex==2);
    assert(loaded.graph[162].outputType==3);
    assert(loaded.graph[3].sends[0].active==1 && std::fabs(loaded.graph[3].sends[0].level-0.4f)<0.0001f);
    assert(loaded.instruments[0]==2);
    assert(std::fabs(loaded.synths[0].attack-0.35f)<0.0001f);
    assert(std::fabs(loaded.synths[0].decay-0.8f)<0.0001f);
    assert(std::fabs(loaded.synths[0].sustain-0.61f)<0.0001f);
    assert(std::fabs(loaded.synths[0].release-1.4f)<0.0001f);
    assert(std::fabs(loaded.synths[0].cutoff-0.42f)<0.0001f);
    assert(std::fabs(loaded.synths[0].resonance-0.73f)<0.0001f);
    assert(loaded.synths[0].osc_a==4.0f&&loaded.synths[0].osc_b==2.0f);
    assert(std::fabs(loaded.synths[0].osc_mix-0.67f)<0.0001f&&std::fabs(loaded.synths[0].detune-0.42f)<0.0001f);
    assert(std::fabs(loaded.synths[0].unison-0.81f)<0.0001f&&std::fabs(loaded.synths[0].pulse_width-0.31f)<0.0001f);
    assert(std::fabs(loaded.synths[0].sub_level-0.22f)<0.0001f&&std::fabs(loaded.synths[0].fm_index-0.55f)<0.0001f);
    assert(std::fabs(loaded.synths[0].noise-0.07f)<0.0001f&&std::fabs(loaded.synths[0].lfo_rate-4.5f)<0.0001f);
    assert(std::fabs(loaded.synths[0].lfo_depth-0.63f)<0.0001f&&std::fabs(loaded.synths[0].filter_env+0.4f)<0.0001f);

    // Version 8 keeps source-trim offsets but has no oscillator extension.
    std::array<std::uint8_t,16+nexus::ProjectStore::kV9PayloadBytes> version9{};
    std::FILE* v9file=std::fopen(path,"rb");
    assert(v9file&&std::fread(version9.data(),1,version9.size(),v9file)==version9.size());
    assert(std::fclose(v9file)==0);
    // Reject NaN in the v9 oscillator extension even when the checksum is valid.
    auto invalidV9=version9;
    const std::size_t invalidOscillatorOffset=16+nexus::ProjectStore::kV8PayloadBytes;
    invalidV9[invalidOscillatorOffset+0]=0x00;invalidV9[invalidOscillatorOffset+1]=0x00;
    invalidV9[invalidOscillatorOffset+2]=0xc0;invalidV9[invalidOscillatorOffset+3]=0x7f;
    auto v9crc=[](const std::uint8_t* data,std::size_t size){
        std::uint32_t value=0xFFFFFFFFu;
        for(std::size_t i=0;i<size;++i){value^=data[i];for(int bit=0;bit<8;++bit)value=(value>>1)^(0xEDB88320u&static_cast<std::uint32_t>(-static_cast<std::int32_t>(value&1u)));}
        return ~value;
    };
    const auto invalidV9sum=v9crc(invalidV9.data()+16,nexus::ProjectStore::kV9PayloadBytes);
    for(int i=0;i<4;++i)invalidV9[12+i]=static_cast<std::uint8_t>(invalidV9sum>>(i*8));
    v9file=std::fopen(path,"wb");
    assert(v9file&&std::fwrite(invalidV9.data(),1,invalidV9.size(),v9file)==invalidV9.size());
    assert(std::fclose(v9file)==0);
    nexus::ProjectData invalidV9Output{};invalidV9Output.bpm=222;
    assert(!nexus::ProjectStore::load(path,invalidV9Output));
    assert(invalidV9Output.bpm==222);
    std::array<std::uint8_t,16+nexus::ProjectStore::kV8PayloadBytes> version8{};
    std::copy_n(version9.begin(),version8.size(),version8.begin());
    version8[4]=8;version8[5]=0;
    for(int i=0;i<4;++i)version8[8+i]=static_cast<std::uint8_t>(nexus::ProjectStore::kV8PayloadBytes>>(i*8));
    auto v8crc=[](const std::uint8_t* data,std::size_t size){
        std::uint32_t value=0xFFFFFFFFu;
        for(std::size_t i=0;i<size;++i){value^=data[i];for(int bit=0;bit<8;++bit)value=(value>>1)^(0xEDB88320u&static_cast<std::uint32_t>(-static_cast<std::int32_t>(value&1u)));}
        return ~value;
    };
    const auto v8sum=v8crc(version8.data()+16,nexus::ProjectStore::kV8PayloadBytes);
    for(int i=0;i<4;++i)version8[12+i]=static_cast<std::uint8_t>(v8sum>>(i*8));
    v9file=std::fopen(path,"wb");
    assert(v9file&&std::fwrite(version8.data(),1,version8.size(),v9file)==version8.size());
    assert(std::fclose(v9file)==0);
    nexus::ProjectData migratedV8{};
    assert(nexus::ProjectStore::load(path,migratedV8));
    assert(migratedV8.clips[0].source_offset_frames==123456);
    assert(migratedV8.synths[0].osc_a==1.0f&&migratedV8.synths[0].osc_b==2.0f);

    assert(loaded.plugins[0][0].enabled==1);
    assert(loaded.plugins[0][0].id==static_cast<std::uint16_t>(nexus::BuiltinPluginId::overdrive));
    assert(std::fabs(loaded.plugins[0][0].mix-0.75f)<0.0001f);

    // Version 5 projects migrate with default instruments and empty effect slots.
    std::array<std::uint8_t,16+nexus::ProjectStore::kV5PayloadBytes> version5{};
    std::FILE* v5file=std::fopen(path,"rb");
    assert(v5file&&std::fread(version5.data(),1,version5.size(),v5file)==version5.size());
    assert(std::fclose(v5file)==0);
    version5[4]=5;version5[5]=0;
    for(int i=0;i<4;++i)version5[8+i]=static_cast<std::uint8_t>(nexus::ProjectStore::kV5PayloadBytes>>(i*8));
    auto v5crc=[](const std::uint8_t* data,std::size_t size){
        std::uint32_t value=0xFFFFFFFFu;
        for(std::size_t i=0;i<size;++i){value^=data[i];for(int bit=0;bit<8;++bit)value=(value>>1)^(0xEDB88320u&static_cast<std::uint32_t>(-static_cast<std::int32_t>(value&1u)));}
        return ~value;
    };
    const auto v5sum=v5crc(version5.data()+16,nexus::ProjectStore::kV5PayloadBytes);
    for(int i=0;i<4;++i)version5[12+i]=static_cast<std::uint8_t>(v5sum>>(i*8));
    v5file=std::fopen(path,"wb");
    assert(v5file&&std::fwrite(version5.data(),1,version5.size(),v5file)==version5.size());
    assert(std::fclose(v5file)==0);
    nexus::ProjectData migratedV5{};
    assert(nexus::ProjectStore::load(path,migratedV5));
    assert(migratedV5.instruments[0]==0);
    assert(migratedV5.plugins[0][0].enabled==0);
    assert(std::fabs(migratedV5.synths[0].attack-0.01f)<0.0001f);

    // Version 4 files retain their legacy mixer state and receive default typed graph state.
    constexpr std::size_t v4PayloadSize=32*12+256*11+128+3+4+128*40;
    std::array<std::uint8_t,16+v4PayloadSize> version4{};
    std::FILE* v4file=std::fopen(path,"rb");
    assert(v4file && std::fread(version4.data(),1,version4.size(),v4file)==version4.size());
    assert(std::fclose(v4file)==0);
    version4[4]=4; version4[5]=0;
    for(int i=0;i<4;++i)version4[8+i]=static_cast<std::uint8_t>(v4PayloadSize>>(i*8));
    auto v4crc=[](const std::uint8_t* data,std::size_t size){
        std::uint32_t value=0xFFFFFFFFu;
        for(std::size_t i=0;i<size;++i){value^=data[i];for(int bit=0;bit<8;++bit)value=(value>>1)^(0xEDB88320u&static_cast<std::uint32_t>(-static_cast<std::int32_t>(value&1u)));}
        return ~value;
    };
    const auto v4sum=v4crc(version4.data()+16,v4PayloadSize);
    for(int i=0;i<4;++i)version4[12+i]=static_cast<std::uint8_t>(v4sum>>(i*8));
    v4file=std::fopen(path,"wb");
    assert(v4file && std::fwrite(version4.data(),1,version4.size(),v4file)==version4.size());
    assert(std::fclose(v4file)==0);
    nexus::ProjectData migratedV4{};
    assert(nexus::ProjectStore::load(path,migratedV4));
    assert(migratedV4.mixer[4].output==5);
    assert(migratedV4.graph[0].outputType==3 && migratedV4.graph[0].outputIndex==0);
    assert(migratedV4.buses[1].gain==1.0f && migratedV4.fxReturns[2].gain==1.0f);

    // A version-1 fixture remains readable; mute defaults to false after migration.
    std::array<std::uint8_t,16+32*11+256*11+128+3> legacy{};
    std::size_t legacyPos=16;
    auto put8=[&](std::uint8_t v){legacy[legacyPos++]=v;};
    auto put16=[&](std::uint16_t v){put8(static_cast<std::uint8_t>(v));put8(static_cast<std::uint8_t>(v>>8));};
    auto put32=[&](std::uint32_t v){for(int i=0;i<4;++i)put8(static_cast<std::uint8_t>(v>>(i*8)));};
    for(const auto& clip:source.clips){put16(clip.start);put16(clip.length);put8(clip.track);put8(clip.kind);put8(clip.active);put32(clip.id);}
    for(const auto& note:source.notes){put16(note.start);put16(note.length);put8(note.pitch);put8(note.velocity);put8(note.active);put32(note.id);}
    for(const auto& row:source.steps)for(auto value:row)put8(value);
    put16(source.bpm);put8(source.metronome);
    legacy[0]='N';legacy[1]='X';legacy[2]='A';legacy[3]='P';legacy[4]=1;
    const auto legacyPayload=static_cast<std::uint32_t>(legacyPos-16);
    for(int i=0;i<4;++i)legacy[8+i]=static_cast<std::uint8_t>(legacyPayload>>(i*8));
    auto crc=[](const std::uint8_t* data,std::size_t size){
        std::uint32_t value=0xFFFFFFFFu;
        for(std::size_t i=0;i<size;++i){value^=data[i];for(int bit=0;bit<8;++bit)value=(value>>1)^(0xEDB88320u&static_cast<std::uint32_t>(-static_cast<std::int32_t>(value&1u)));}
        return ~value;
    };
    const auto legacyCrc=crc(legacy.data()+16,legacyPayload);
    for(int i=0;i<4;++i)legacy[12+i]=static_cast<std::uint8_t>(legacyCrc>>(i*8));
    std::FILE* legacyFile=std::fopen(path,"wb");
    assert(legacyFile && std::fwrite(legacy.data(),1,legacy.size(),legacyFile)==legacy.size());
    assert(std::fclose(legacyFile)==0);
    nexus::ProjectData migrated{};
    assert(nexus::ProjectStore::load(path,migrated));
    assert(migrated.clips[0].start==2 && migrated.clips[0].muted==0);

    // Version 2 migration retains clip mute and supplies default mixer state.
    std::array<std::uint8_t,16+32*12+256*11+128+3> version2{};
    std::size_t v2pos=16;
    auto v2put8=[&](std::uint8_t v){version2[v2pos++]=v;};
    auto v2put16=[&](std::uint16_t v){v2put8(static_cast<std::uint8_t>(v));v2put8(static_cast<std::uint8_t>(v>>8));};
    auto v2put32=[&](std::uint32_t v){for(int i=0;i<4;++i)v2put8(static_cast<std::uint8_t>(v>>(i*8)));};
    for(const auto& clip:source.clips){v2put16(clip.start);v2put16(clip.length);v2put8(clip.track);v2put8(clip.kind);v2put8(clip.active);v2put32(clip.id);v2put8(clip.muted);}
    for(const auto& note:source.notes){v2put16(note.start);v2put16(note.length);v2put8(note.pitch);v2put8(note.velocity);v2put8(note.active);v2put32(note.id);}
    for(const auto& row:source.steps)for(auto value:row)v2put8(value);
    v2put16(source.bpm);v2put8(source.metronome);
    version2[0]='N';version2[1]='X';version2[2]='A';version2[3]='P';version2[4]=2;
    const auto v2payload=static_cast<std::uint32_t>(v2pos-16);
    for(int i=0;i<4;++i)version2[8+i]=static_cast<std::uint8_t>(v2payload>>(i*8));
    const auto v2crc=crc(version2.data()+16,v2payload);
    for(int i=0;i<4;++i)version2[12+i]=static_cast<std::uint8_t>(v2crc>>(i*8));
    std::FILE* v2file=std::fopen(path,"wb");
    assert(v2file && std::fwrite(version2.data(),1,version2.size(),v2file)==version2.size());
    assert(std::fclose(v2file)==0);
    nexus::ProjectData migratedV2{};
    assert(nexus::ProjectStore::load(path,migratedV2));
    assert(migratedV2.clips[0].muted==1);
    assert(migratedV2.masterGain==1.0f && migratedV2.mixer[4].gain==1.0f);
    
    // Version 3 mixer settings migrate while routing defaults to Master.
    std::array<std::uint8_t,16+32*12+256*11+128+3+4+128*10> version3{};
    std::size_t v3pos=16;
    auto v3put8=[&](std::uint8_t v){version3[v3pos++]=v;};
    auto v3put16=[&](std::uint16_t v){v3put8(static_cast<std::uint8_t>(v));v3put8(static_cast<std::uint8_t>(v>>8));};
    auto v3put32=[&](std::uint32_t v){for(int i=0;i<4;++i)v3put8(static_cast<std::uint8_t>(v>>(i*8)));};
    auto v3putFloat=[&](float v){std::uint32_t bits=0;std::memcpy(&bits,&v,sizeof(bits));v3put32(bits);};
    for(const auto& clip:source.clips){v3put16(clip.start);v3put16(clip.length);v3put8(clip.track);v3put8(clip.kind);v3put8(clip.active);v3put32(clip.id);v3put8(clip.muted);}
    for(const auto& note:source.notes){v3put16(note.start);v3put16(note.length);v3put8(note.pitch);v3put8(note.velocity);v3put8(note.active);v3put32(note.id);}
    for(const auto& row:source.steps)for(auto value:row)v3put8(value);
    v3put16(source.bpm);v3put8(source.metronome);v3putFloat(0.75f);
    for(std::size_t i=0;i<128;++i){v3putFloat(i==4?1.25f:1.0f);v3putFloat(i==4?-0.5f:0.0f);v3put8(i==4?1:0);v3put8(i==4?1:0);}
    version3[0]='N';version3[1]='X';version3[2]='A';version3[3]='P';version3[4]=3;
    const auto v3payload=static_cast<std::uint32_t>(v3pos-16);
    for(int i=0;i<4;++i)version3[8+i]=static_cast<std::uint8_t>(v3payload>>(i*8));
    const auto v3crc=crc(version3.data()+16,v3payload);
    for(int i=0;i<4;++i)version3[12+i]=static_cast<std::uint8_t>(v3crc>>(i*8));
    std::FILE* v3file=std::fopen(path,"wb");
    assert(v3file && std::fwrite(version3.data(),1,version3.size(),v3file)==version3.size());
    assert(std::fclose(v3file)==0);
    nexus::ProjectData migratedV3{};
    assert(nexus::ProjectStore::load(path,migratedV3));
    assert(migratedV3.masterGain==0.75f && migratedV3.mixer[4].gain==1.25f);
    assert(migratedV3.mixer[4].output==-1 && !migratedV3.mixer[4].sends[0].active);

    // Model snapshots restore authored data but intentionally clear editor selection.
    nexus::PlaylistModel playlist;
    std::array<nexus::PlaylistModel::Clip,nexus::PlaylistModel::kCapacity> clipState{};
    playlist.export_state(clipState);
    nexus::PlaylistModel restoredPlaylist;
    assert(restoredPlaylist.import_state(clipState));
    assert(restoredPlaylist.active_count()==playlist.active_count());
    nexus::PianoRollModel piano;
    assert(piano.create(31,72,5,96));
    std::array<nexus::PianoRollModel::Note,nexus::PianoRollModel::kCapacity> noteState{};
    piano.export_state(noteState);
    nexus::PianoRollModel restoredPiano;
    assert(restoredPiano.import_state(noteState));
    assert(restoredPiano.active_count()==1 && restoredPiano.at(0)->pitch==72);

    nexus::ProjectData sentinel{};
    sentinel.bpm=222;

    // Reject a checksum mismatch without changing the caller's output.
    std::FILE* f=std::fopen(path,"r+b");
    assert(f);
    assert(std::fseek(f,20,SEEK_SET)==0);
    const int original=std::fgetc(f);
    assert(original!=EOF);
    assert(std::fseek(f,20,SEEK_SET)==0);
    assert(std::fputc(original^0x40,f)!=EOF);
    assert(std::fclose(f)==0);
    assert(!nexus::ProjectStore::load(path,sentinel));
    assert(sentinel.bpm==222);

    // Reject truncated and trailing-byte files.
    assert(nexus::ProjectStore::save(path,source));
    std::array<std::uint8_t,15> prefix{};
    f=std::fopen(path,"rb");
    assert(f && std::fread(prefix.data(),1,prefix.size(),f)==prefix.size());
    assert(std::fclose(f)==0);
    f=std::fopen(path,"wb");
    assert(f && std::fwrite(prefix.data(),1,prefix.size(),f)==prefix.size());
    assert(std::fclose(f)==0);
    assert(!nexus::ProjectStore::load(path,sentinel));
    assert(sentinel.bpm==222);

    assert(nexus::ProjectStore::save(path,source));
    f=std::fopen(path,"ab");
    assert(f && std::fputc(0x5a,f)!=EOF);
    assert(std::fclose(f)==0);
    assert(!nexus::ProjectStore::load(path,sentinel));
    assert(sentinel.bpm==222);

    // Reject malformed active records and invalid step flags before writing.
    auto invalid=source;
    invalid.clips[0].track=6;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.notes[0].velocity=0;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.steps[3][7]=2;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.bpm=0;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.mixer[2].gain=2.5f;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.mixer[2].pan=1.5f;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.mixer[2].solo=2;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.mixer[5].output=4; // 4 already routes to 5.
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.mixer[4].sends[1]={4,0.25f,1}; // 4 -> 4 self-send.
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.mixer[0].output=-2;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.mixer[0].sends[0]={127,1.5f,1};
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.mixer[0].sends[0]={127,0.0f,1};
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.synths[0].attack=0.0f;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.synths[0].resonance=1.0f;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.instruments[0]=5;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.plugins[0][0].id=65000;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.plugins[0][0].parameters[0]=100.0f;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.plugins[0][0].mix=1.5f;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.graph[162].outputType=0; invalid.graph[162].outputIndex=0; // FX return -> track 0 closes a cycle.
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.graph[0].outputType=9;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.buses[0].pan=1.5f;
    assert(!nexus::ProjectStore::save(path,invalid));
    invalid=source;
    invalid.graph[3].sends[0].level=std::numeric_limits<float>::quiet_NaN();
    assert(!nexus::ProjectStore::save(path,invalid));

    std::remove(path);
    std::remove("nexus_project_store_test.nxa.tmp");
    return 0;
}
