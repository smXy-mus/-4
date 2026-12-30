#include <SDL.h>
#include <orbis/AudioOut.h>
#include <cmath>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <new>
#include <sys/stat.h>
#include <dirent.h>
#include <cctype>
#include <cstdint>
#include "nexus/playlist_model.hpp"
#include "nexus/piano_roll_model.hpp"
#include "nexus/fixed_history.hpp"
#include "nexus/project_store.hpp"
#include "nexus/mixer_model.hpp"
#include "nexus/mixer_graph.hpp"
#include "nexus/pattern_playback_pipeline.hpp"
#include "nexus/transport_clock.hpp"
#include "nexus/spsc_queue.hpp"
#include "nexus/wav_reader.hpp"
#include "nexus/ui_window_layout.hpp"
#include "nexus/builtin_synth_presets.hpp"
#include "nexus/builtin_plugin_presets.hpp"

namespace {
constexpr int W=1920,H=1080;
struct Color{Uint8 r,g,b,a;};
constexpr Color BG{18,20,25,255},PANEL{29,32,39,255},CELL{38,42,51,255},GRID{58,65,77,255},FG{225,230,237,255},DIM{135,145,160,255},BLUE{77,153,224,255},GREEN{73,184,135,255};
SDL_Window* window=nullptr; SDL_Surface* windowSurface=nullptr; SDL_Renderer* renderer=nullptr; SDL_Joystick* pad=nullptr;
int mouseX=0,mouseY=0; bool mousePositionKnown=false;
nexus::UiWindowLayout uiWindows;
float workspaceScaleX=1.0f,workspaceScaleY=1.0f; int workspaceOffsetX=0,workspaceOffsetY=0;
bool workspaceWindowGesture=false,workspaceContentGesture=false;
constexpr const char* uiLayoutPath="/data/nexus_audio/ui-layout.bin";
enum Page{PLAYLIST,RACK,PIANO,MIXER,BROWSER};
enum PlaylistTool{TOOL_SELECT,TOOL_DRAW,TOOL_SLICE,TOOL_MUTE};
PlaylistTool playlistTool=TOOL_SELECT;
using SynthInstrument=nexus::PolySynth::Instrument;
using SynthParameters=nexus::PolySynth::Parameters;
using PluginSlot=nexus::AudioEngine::TrackControls::PluginSlot;
struct WaveformCache {std::uint32_t clipId=0;std::uint64_t frameCount=0;std::array<float,48> peaks{};bool valid=false;};

// SDL joystick button indices follow OpenOrbis samples/SDL2/SDL2/Game.h.
// Confirm the physical controller mapping on the target console.
enum PadButton{PAD_CROSS=0,PAD_CIRCLE=1,PAD_SQUARE=2,PAD_TRIANGLE=3,PAD_L1=4,PAD_R1=5,PAD_OPTIONS=9,PAD_UP=13,PAD_DOWN=14,PAD_LEFT=15,PAD_RIGHT=16,PAD_L2=18,PAD_R2=19};
struct State{Page page=PLAYLIST;int bpm=128,focus=0,step=0;bool playing=false,metro=false,draggingClip=false,resizingClip=false,trimmingClipLeft=false,paintingSteps=false,paintValue=false,draggingNote=false,resizingNote=false,draggingVelocity=false,marqueeSelecting=false,marqueeAdditive=false,playlistMarqueeSelecting=false,playlistMarqueeAdditive=false;int playlistMarqueeStartBar=0,playlistMarqueeEndBar=0,playlistMarqueeStartTrack=0,playlistMarqueeEndTrack=0;int dragBar=0,dragTrack=0,paintRow=0,noteDragStep=0,noteDragPitch=0,pianoTopPitch=83,pianoCellWidth=100,pianoScrollStep=0,marqueeStartStep=0,marqueeEndStep=0,marqueeStartPitch=83,marqueeEndPitch=83;nexus::PlaylistModel playlist;nexus::PianoRollModel piano;nexus::MixerModel mixer;nexus::MixerGraphModel graph;std::array<SynthInstrument,6> trackInstruments{};std::array<SynthParameters,6> synthParameters{};std::array<std::array<PluginSlot,2>,128> trackPlugins{};std::array<WaveformCache,32> waveforms{};bool synthEditorOpen=false,pluginPickerOpen=false,pluginEditorOpen=false,draggingPluginMix=false;int synthEditorTrack=0,synthPresetSelection=0,draggingSynthParameter=-1;int pluginPickerSlot=0,pluginPickerTrack=0,pluginPickerSelection=0,pluginPresetSelection=0,draggingPluginParameter=-1;int mixerBank=0,mixerBankPage=0,mixerSendSlot=0;bool draggingMixerGain=false,draggingMixerPan=false,draggingMixerSendLevel=false;int mixerDragStrip=0;std::array<std::array<bool,16>,8> channelSteps{{{{1,0,0,0,1,0,0,0,1,0,0,0,1,0,0,0}},{{0,0,0,0,1,0,0,0,0,0,0,0,1,0,0,0}},{{1,0,1,0,1,0,1,0,1,0,1,0,1,0,1,0}},{{0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,1}},{{0,0,0,0,1,0,0,0,0,0,0,0,1,0,0,0}},{{1,0,0,1,0,0,1,0,1,0,0,1,0,0,1,0}},{{0,0,1,0,0,1,0,0,0,1,0,0,0,1,0,0}},{{0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0}}}};}s;
std::array<nexus::PlaylistModel::Clip,nexus::PlaylistModel::kCapacity> playlistClipboard{};
std::array<nexus::PianoRollModel::Note,nexus::PianoRollModel::kCapacity> pianoClipboard{};
std::size_t playlistClipboardCount=0,pianoClipboardCount=0;
void commitHistory();
void copySelection();
void pasteSelection();
void fill(int x,int y,int w,int h,Color c);
void border(int x,int y,int w,int h,Color c);
void text(int x,int y,const char* str,Color c,int z);
const char* statusMessage="READY";
bool buildWaveformForClip(std::uint32_t clipId,const char* path){
    if(!path||!clipId)return false;
    SDL_AudioSpec sourceSpec{};Uint8* sourceBytes=nullptr;Uint32 sourceLength=0;
    if(!SDL_LoadWAV(path,&sourceSpec,&sourceBytes,&sourceLength))return false;
    if(!sourceBytes||sourceLength==0||sourceLength>64u*1024u*1024u){if(sourceBytes)SDL_FreeWAV(sourceBytes);return false;}
    SDL_AudioCVT cvt{};const int conversion=SDL_BuildAudioCVT(&cvt,sourceSpec.format,sourceSpec.channels,sourceSpec.freq,AUDIO_F32SYS,2,48000);
    if(conversion<0){SDL_FreeWAV(sourceBytes);return false;}
    Uint8* converted=sourceBytes;Uint32 convertedLength=sourceLength;bool allocated=false;
    if(cvt.needed){
        const std::uint64_t capacity=static_cast<std::uint64_t>(sourceLength)*static_cast<std::uint64_t>(std::max(1,cvt.len_mult));
        if(capacity==0||capacity>64u*1024u*1024u){SDL_FreeWAV(sourceBytes);return false;}
        converted=static_cast<Uint8*>(SDL_malloc(static_cast<std::size_t>(capacity)));
        if(!converted){SDL_FreeWAV(sourceBytes);return false;}
        std::memcpy(converted,sourceBytes,sourceLength);cvt.buf=converted;cvt.len=static_cast<int>(sourceLength);
        if(SDL_ConvertAudio(&cvt)!=0){SDL_free(converted);SDL_FreeWAV(sourceBytes);return false;}
        convertedLength=static_cast<Uint32>(cvt.len_cvt);allocated=true;
    }
    const auto* samples=reinterpret_cast<const float*>(converted);
    const std::size_t frames=convertedLength/(sizeof(float)*2u);
    WaveformCache cache{};cache.clipId=clipId;cache.frameCount=frames;cache.valid=true;
    if(frames==0){if(allocated)SDL_free(converted);SDL_FreeWAV(sourceBytes);return false;}
    for(std::size_t bucket=0;bucket<cache.peaks.size();++bucket){
        const std::size_t begin=frames*bucket/cache.peaks.size(),end=std::max(begin+1,frames*(bucket+1)/cache.peaks.size());
        float peak=0.0f;
        for(std::size_t frame=begin;frame<std::min(end,frames);++frame){
            const float l=std::isfinite(samples[frame*2])?samples[frame*2]:0.0f;
            const float rr=std::isfinite(samples[frame*2+1])?samples[frame*2+1]:0.0f;
            peak=std::max(peak,static_cast<float>(std::max(std::fabs(l),std::fabs(rr))));
        }
        cache.peaks[bucket]=std::clamp(peak,0.0f,1.0f);
    }
    if(allocated)SDL_free(converted);SDL_FreeWAV(sourceBytes);
    for(auto& slot:s.waveforms)if(!slot.valid||slot.clipId==clipId){slot=cache;return true;}
    s.waveforms[clipId%s.waveforms.size()]=cache;return true;
}
const WaveformCache* waveformForClip(std::uint32_t id){for(const auto& cache:s.waveforms)if(cache.valid&&cache.clipId==id)return &cache;return nullptr;}


// F10 starts the native pattern-to-AudioOut path. UI state crosses to the
// audio thread only through a bounded SPSC snapshot queue.
struct PlaybackSnapshot {
    nexus::PlaylistModel playlist{};
    nexus::PianoRollModel piano{};
    nexus::MixerGraphModel graph{};
    std::uint16_t bpm = 128;
    bool playing = false;
    std::array<SynthInstrument,6> instruments{};
    std::array<SynthParameters,6> synthParameters{};
    std::array<std::array<PluginSlot,2>,128> trackPlugins{};
};
static_assert(std::is_trivially_copyable<PlaybackSnapshot>::value,
              "Audio snapshots must be trivially copyable");
struct AudioFileCommand { Uint8* bytes=nullptr; Uint32 length=0; bool sdlOwned=false; bool stop=false; };
struct SampleClipCommand {std::uint32_t clipId=0;Uint8* bytes=nullptr;Uint32 length=0;bool sdlOwned=false;};
struct AudioOutProbeState {
    nexus::SpscQueue<PlaybackSnapshot, 3> snapshots{};
    nexus::SpscQueue<AudioFileCommand, 4> previewCommands{};
    nexus::SpscQueue<SampleClipCommand, 32> sampleCommands{};
    SDL_Thread* thread = nullptr;
    SDL_atomic_t stop{};
    int handle = -1;
    int lastOutputResult = 0;
};
AudioOutProbeState audioOutProbe;

bool enqueueSampleClip(std::uint32_t clipId,const char* path){
    if(!audioOutProbe.thread||!clipId||!path)return false;
    SDL_AudioSpec sourceSpec{};Uint8* sourceBytes=nullptr;Uint32 sourceLength=0;
    if(!SDL_LoadWAV(path,&sourceSpec,&sourceBytes,&sourceLength))return false;
    if(!sourceBytes||sourceLength==0||sourceLength>64u*1024u*1024u){if(sourceBytes)SDL_FreeWAV(sourceBytes);return false;}
    SDL_AudioCVT cvt{};if(SDL_BuildAudioCVT(&cvt,sourceSpec.format,sourceSpec.channels,sourceSpec.freq,AUDIO_F32SYS,2,48000)<0){SDL_FreeWAV(sourceBytes);return false;}
    Uint8* decoded=sourceBytes;Uint32 decodedLength=sourceLength;bool sdlOwned=true;
    if(cvt.needed){
        const std::uint64_t capacity=static_cast<std::uint64_t>(sourceLength)*static_cast<std::uint64_t>(std::max(1,cvt.len_mult));
        if(capacity==0||capacity>16u*1024u*1024u){SDL_FreeWAV(sourceBytes);return false;}
        decoded=static_cast<Uint8*>(SDL_malloc(static_cast<std::size_t>(capacity)));
        if(!decoded){SDL_FreeWAV(sourceBytes);return false;}
        std::memcpy(decoded,sourceBytes,sourceLength);cvt.buf=decoded;cvt.len=static_cast<int>(sourceLength);
        if(SDL_ConvertAudio(&cvt)!=0){SDL_free(decoded);SDL_FreeWAV(sourceBytes);return false;}
        decodedLength=static_cast<Uint32>(cvt.len_cvt);SDL_FreeWAV(sourceBytes);sdlOwned=false;
    }
    if(decodedLength==0||decodedLength>16u*1024u*1024u){if(sdlOwned)SDL_FreeWAV(decoded);else SDL_free(decoded);return false;}
    SampleClipCommand command{clipId,decoded,decodedLength,sdlOwned};
    if(!audioOutProbe.sampleCommands.try_push(command)){if(sdlOwned)SDL_FreeWAV(decoded);else SDL_free(decoded);return false;}
    return true;
}
void enqueueAllPlaylistSamples(){
    std::array<std::uint32_t,nexus::PlaylistModel::kCapacity> queued{};std::size_t count=0;
    for(std::size_t i=0;i<nexus::PlaylistModel::kCapacity;++i){
        const auto* clip=s.playlist.at(i);if(!clip||clip->kind!=0)continue;
        bool seen=false;for(std::size_t n=0;n<count;++n)if(queued[n]==clip->id){seen=true;break;}
        if(seen)continue;queued[count++]=clip->id;
        char path[512];std::snprintf(path,sizeof(path),"/data/nexus_audio/clips/%u.wav",clip->id);
        enqueueSampleClip(clip->id,path);
    }
}
struct AudioPlaybackRuntime {
    nexus::AudioEngine engine{};
    nexus::AudioEngine::RoutedWorkspace workspace{};
    nexus::PatternPlaybackPipeline pipeline;
    AudioPlaybackRuntime() noexcept : pipeline(engine, workspace, 48000) {}
};

struct SampleBuffer {std::uint32_t clipId=0;Uint8* bytes=nullptr;Uint32 length=0;bool sdlOwned=false;std::size_t frames=0;};
void releaseSampleBuffer(SampleBuffer& buffer){if(buffer.bytes){if(buffer.sdlOwned)SDL_FreeWAV(buffer.bytes);else SDL_free(buffer.bytes);}buffer=SampleBuffer{};}
int audioOutProbeThread(void* opaque) {
    auto* state = static_cast<AudioOutProbeState*>(opaque);
    alignas(64) std::array<float, 256 * 2> silence{};
    // The routed workspace and synth buffers are large; allocate them once
    // before entering the real-time loop, not on SDL's comparatively small
    // thread stack. No allocation occurs while rendering.
    auto* runtime = new (std::nothrow) AudioPlaybackRuntime;
    if (!runtime) {
        state->lastOutputResult = -1;
        return 0;
    }
    nexus::TransportClock clock(48000, 128);
    PlaybackSnapshot current{};
    bool haveSnapshot = false;
    bool wasPlaying = false;
    std::array<std::array<PluginSlot,2>,128> appliedPluginState{};
    std::array<SynthInstrument,6> appliedInstruments{};
    Uint8* previewBytes = nullptr;
    Uint32 previewLength = 0;
    Uint32 previewOffset = 0;
    bool previewOwnedBySDL = false;
    alignas(64) std::array<float, 256 * 2> previewBlock{};
    alignas(64) std::array<std::array<float,256>,6> sampleTrackBlocks{};
    std::array<const float*,6> sampleTrackPointers{};
    std::array<SampleBuffer,32> sampleBuffers{};
    std::size_t sampleMemoryBytes=0;
    while (SDL_AtomicGet(&state->stop) == 0) {
        PlaybackSnapshot next{};
        while (state->snapshots.try_pop(next)) {
            for(std::size_t track=0;track<next.trackPlugins.size();++track) {
                bool changed=false;
                for(std::size_t slot=0;slot<2;++slot) {
                    const auto& a=appliedPluginState[track][slot];
                    const auto& b=next.trackPlugins[track][slot];
                    if(a.enabled!=b.enabled||a.id!=b.id||a.mix!=b.mix||a.parameters!=b.parameters)changed=true;
                }
                if(changed) {
                    nexus::AudioEngine::TrackControls controls{};
                    controls.plugins=next.trackPlugins[track];
                    if(runtime->engine.post_track_controls(track,controls))
                        appliedPluginState[track]=next.trackPlugins[track];
                }
            }
            for(std::size_t track=0;track<next.instruments.size();++track) {
                if(appliedInstruments[track]!=next.instruments[track]) {
                    runtime->pipeline.set_instrument(track,next.instruments[track]);
                    appliedInstruments[track]=next.instruments[track];
                }
                runtime->pipeline.set_synth_parameters(track,next.synthParameters[track]);
            }
            current = next;
            for(auto& buffer:sampleBuffers)if(buffer.bytes){
                bool referenced=false;
                for(std::size_t clipIndex=0;clipIndex<nexus::PlaylistModel::kCapacity;++clipIndex){
                    const auto* clip=current.playlist.at(clipIndex);
                    if(clip&&clip->kind==0&&clip->id==buffer.clipId){referenced=true;break;}
                }
                if(!referenced){sampleMemoryBytes-=buffer.length;releaseSampleBuffer(buffer);}
            }
            haveSnapshot = true;
        }
        SampleClipCommand sampleCommand{};
        while(state->sampleCommands.try_pop(sampleCommand)){
            if(!sampleCommand.bytes)continue;
            if(sampleCommand.length<sizeof(float)*2u){if(sampleCommand.sdlOwned)SDL_FreeWAV(sampleCommand.bytes);else SDL_free(sampleCommand.bytes);continue;}
            std::size_t slot=sampleBuffers.size();
            for(std::size_t i=0;i<sampleBuffers.size();++i)if(sampleBuffers[i].clipId==sampleCommand.clipId&&sampleBuffers[i].bytes){slot=i;break;}
            if(slot==sampleBuffers.size())for(std::size_t i=0;i<sampleBuffers.size();++i)if(!sampleBuffers[i].bytes){slot=i;break;}
            if(slot==sampleBuffers.size())slot=sampleCommand.clipId%sampleBuffers.size();
            if(sampleBuffers[slot].bytes){sampleMemoryBytes-=sampleBuffers[slot].length;releaseSampleBuffer(sampleBuffers[slot]);}
            if(sampleMemoryBytes+sampleCommand.length>48u*1024u*1024u){
                if(sampleCommand.sdlOwned)SDL_FreeWAV(sampleCommand.bytes);else SDL_free(sampleCommand.bytes);
                state->lastOutputResult=-3;continue;
            }
            auto& target=sampleBuffers[slot];target.clipId=sampleCommand.clipId;target.bytes=sampleCommand.bytes;target.length=sampleCommand.length;target.sdlOwned=sampleCommand.sdlOwned;target.frames=sampleCommand.length/(sizeof(float)*2u);sampleMemoryBytes+=sampleCommand.length;
        }
        AudioFileCommand previewCommand{};
        while (state->previewCommands.try_pop(previewCommand)) {
            if (previewBytes) { if (previewOwnedBySDL) SDL_FreeWAV(previewBytes); else SDL_free(previewBytes); }
            previewBytes = nullptr; previewLength = 0; previewOffset = 0; previewOwnedBySDL = false;
            if(previewCommand.stop)continue;
            previewBytes = previewCommand.bytes;
            previewLength = previewCommand.length;
            previewOwnedBySDL = previewCommand.sdlOwned;
            if (!previewBytes || previewLength == 0) state->lastOutputResult = -2;
        }
        const float* output = silence.data();
        if (previewBytes && previewOffset < previewLength) {
            const std::size_t totalFrames = previewLength / (sizeof(float) * 2u);
            const std::size_t currentFrame = previewOffset / (sizeof(float) * 2u);
            const std::size_t count = std::min<std::size_t>(256, totalFrames - currentFrame);
            const float* decoded = reinterpret_cast<const float*>(previewBytes + previewOffset);
            for(std::size_t sample=0;sample<count*2;++sample) {
                const float value=decoded[sample];
                previewBlock[sample]=std::isfinite(value)?std::clamp(value*0.8f,-1.0f,1.0f):0.0f;
            }
            if (count < 256) std::fill(previewBlock.begin() + static_cast<std::ptrdiff_t>(count * 2), previewBlock.end(), 0.0f);
            previewOffset += static_cast<Uint32>(count * sizeof(float) * 2u);
            output = previewBlock.data();
            if (previewOffset >= previewLength) { if (previewOwnedBySDL) SDL_FreeWAV(previewBytes); else SDL_free(previewBytes); previewBytes = nullptr; previewLength = previewOffset = 0; previewOwnedBySDL = false; }
        } else if (haveSnapshot) {
            if (current.bpm != clock.tempo()) clock.set_tempo(current.bpm);
            if (current.playing) {
                if (!wasPlaying) clock.start();
                runtime->engine.post_graph_snapshot(current.graph);
                for(auto& track:sampleTrackBlocks)track.fill(0.0f);
                sampleTrackPointers.fill(nullptr);
                const std::uint64_t currentSample=(clock.position_ticks()*48000ull*60ull+clock.phase_numerator())/
                    (static_cast<std::uint64_t>(std::max<std::uint16_t>(20,current.bpm))*nexus::TransportClock::kPpq);
                for(std::size_t clipIndex=0;clipIndex<nexus::PlaylistModel::kCapacity;++clipIndex){
                    const auto* clip=current.playlist.at(clipIndex);
                    if(!clip||clip->kind!=0||clip->muted||clip->track>=sampleTrackBlocks.size())continue;
                    SampleBuffer* buffer=nullptr;
                    for(auto& candidate:sampleBuffers)if(candidate.bytes&&candidate.clipId==clip->id){buffer=&candidate;break;}
                    if(!buffer)continue;
                    const std::uint64_t startSample=static_cast<std::uint64_t>(clip->start)*240ull*48000ull/std::max<std::uint16_t>(20,current.bpm);
                    const std::uint64_t endSample=startSample+static_cast<std::uint64_t>(clip->length)*240ull*48000ull/std::max<std::uint16_t>(20,current.bpm);
                    const auto* samples=reinterpret_cast<const float*>(buffer->bytes);
                    for(std::size_t frame=0;frame<256;++frame){
                        const std::uint64_t absolute=currentSample+frame;
                        if(absolute<startSample||absolute>=endSample)continue;
                        const std::uint64_t sourceFrame=static_cast<std::uint64_t>(clip->source_offset_frames)+absolute-startSample;
                        if(sourceFrame>=buffer->frames)continue;
                        const float left=std::isfinite(samples[sourceFrame*2])?samples[sourceFrame*2]:0.0f;
                        const float right=std::isfinite(samples[sourceFrame*2+1])?samples[sourceFrame*2+1]:0.0f;
                        sampleTrackBlocks[clip->track][frame]+=0.5f*(left+right);
                    }
                    sampleTrackPointers[clip->track]=sampleTrackBlocks[clip->track].data();
                }
                if (runtime->pipeline.render(current.playlist, current.piano, clock, 256,sampleTrackPointers.data())) {
                    output = runtime->pipeline.data();
                    clock.advance(256);
                }
                wasPlaying = true;
            } else {
                if (wasPlaying) {
                    clock.stop();
                    clock.set_position_ticks(0);
                    runtime->pipeline.reset_instrument();
                }
                wasPlaying = false;
            }
        }
        const int result = sceAudioOutOutput(state->handle, output);
        if (result < 0) {
            state->lastOutputResult = result;
            break;
        }
    }
    if (previewBytes) { if (previewOwnedBySDL) SDL_FreeWAV(previewBytes); else SDL_free(previewBytes); }
    for(auto& buffer:sampleBuffers)releaseSampleBuffer(buffer);
    SampleClipCommand abandoned{};while(state->sampleCommands.try_pop(abandoned))if(abandoned.bytes){if(abandoned.sdlOwned)SDL_FreeWAV(abandoned.bytes);else SDL_free(abandoned.bytes);}
    delete runtime;
    return 0;
}

bool startAudioOutProbe() {
    if (audioOutProbe.thread) return true;
    const int initResult = sceAudioOutInit();
    constexpr int alreadyInitialized = static_cast<int>(0x8026000Eu);
    if (initResult < 0 && initResult != alreadyInitialized) {
        std::printf("NEXUS AudioOut init failed: 0x%08X\\n", initResult);
        statusMessage = "AUDIO TEST INIT FAILED";
        return false;
    }
    constexpr OrbisUserServiceUserId systemUser = ORBIS_USER_SERVICE_USER_ID_SYSTEM;
    constexpr OrbisAudioOutPort mainPort = ORBIS_AUDIO_OUT_PORT_TYPE_MAIN;
    constexpr uint32_t floatStereo = ORBIS_AUDIO_OUT_PARAM_FORMAT_FLOAT_STEREO;
    const int handle = sceAudioOutOpen(systemUser, mainPort, 0, 256, 48000, floatStereo);
    if (handle < 0) {
        std::printf("NEXUS AudioOut open failed: 0x%08X\\n", handle);
        statusMessage = "AUDIO TEST PORT OPEN FAILED";
        return false;
    }
    audioOutProbe.handle = handle;
    audioOutProbe.lastOutputResult = 0;
    SDL_AtomicSet(&audioOutProbe.stop, 0);
    audioOutProbe.thread = SDL_CreateThread(audioOutProbeThread, "NexusAudioOutProbe", &audioOutProbe);
    if (!audioOutProbe.thread) {
        std::printf("NEXUS AudioOut thread failed: %s\\n", SDL_GetError());
        sceAudioOutClose(handle);
        audioOutProbe.handle = -1;
        statusMessage = "AUDIO TEST THREAD FAILED";
        return false;
    }
    enqueueAllPlaylistSamples();
    statusMessage = "PATTERN AUDIO ACTIVE - F10 TO STOP";
    return true;
}

void stopAudioOutProbe() {
    if (!audioOutProbe.thread) return;
    SDL_AtomicSet(&audioOutProbe.stop, 1);
    SDL_WaitThread(audioOutProbe.thread, nullptr);
    audioOutProbe.thread = nullptr;
    SampleClipCommand abandonedSample{};
    while(audioOutProbe.sampleCommands.try_pop(abandonedSample))if(abandonedSample.bytes){if(abandonedSample.sdlOwned)SDL_FreeWAV(abandonedSample.bytes);else SDL_free(abandonedSample.bytes);}
    AudioFileCommand abandoned{};
    while(audioOutProbe.previewCommands.try_pop(abandoned)) {
        if(abandoned.bytes){if(abandoned.sdlOwned)SDL_FreeWAV(abandoned.bytes);else SDL_free(abandoned.bytes);}
    }
    const int outputError = audioOutProbe.lastOutputResult;
    const int closeResult = sceAudioOutClose(audioOutProbe.handle);
    audioOutProbe.handle = -1;
    if (outputError < 0) {
        std::printf("NEXUS AudioOut output failed: 0x%08X\\n", outputError);
        statusMessage = "AUDIO TEST OUTPUT FAILED";
    } else if (closeResult < 0) {
        std::printf("NEXUS AudioOut close failed: 0x%08X\\n", closeResult);
        statusMessage = "AUDIO TEST CLOSE FAILED";
    } else {
        statusMessage = "AUDIO TEST STOPPED";
    }
}

void toggleAudioOutProbe() {
    if (audioOutProbe.thread) stopAudioOutProbe();
    else startAudioOutProbe();
}
void publishPlaybackSnapshot() {
    if (!audioOutProbe.thread) return;
    PlaybackSnapshot snapshot{};
    snapshot.playlist = s.playlist;
    snapshot.piano = s.piano;
    snapshot.graph = s.graph;
    snapshot.bpm = static_cast<std::uint16_t>(std::clamp(s.bpm, 20, 400));
    snapshot.playing = s.playing;
    snapshot.instruments=s.trackInstruments;
    snapshot.synthParameters=s.synthParameters;
    snapshot.trackPlugins=s.trackPlugins;
    // A full queue means the audio thread is behind; the next UI frame retries
    // with a fresher complete snapshot rather than blocking the editor.
    audioOutProbe.snapshots.try_push(snapshot);
}
bool contextMenuOpen=false;
int contextMenuX=0,contextMenuY=0;
enum ContextAction{CTX_COPY,CTX_PASTE,CTX_DUPLICATE,CTX_DELETE,CTX_SLICE,CTX_MUTE};
int contextMenuItemCount(){return s.page==PLAYLIST?6:4;}
void openContextMenu(int x,int y){contextMenuOpen=true;const int height=contextMenuItemCount()*44;contextMenuX=std::clamp(x,0,W-230);contextMenuY=std::clamp(y,74,H-height);}
void runContextAction(ContextAction action){
    if(action==CTX_COPY){copySelection();contextMenuOpen=false;return;}
    if(action==CTX_PASTE){pasteSelection();contextMenuOpen=false;return;}
    bool changed=false;
    if(action==CTX_MUTE&&s.page==PLAYLIST)changed=s.playlist.toggle_mute_selected();
    else if(action==CTX_SLICE&&s.page==PLAYLIST)changed=s.playlist.slice_selected_at(static_cast<std::uint16_t>(s.step));
    else if(s.page==PLAYLIST){
        if(action==CTX_DUPLICATE)changed=s.playlist.duplicate_selected();
        else if(action==CTX_DELETE)changed=s.playlist.erase_selected();
    }else if(s.page==PIANO){
        if(action==CTX_DUPLICATE)changed=s.piano.duplicate_selected();
        else if(action==CTX_DELETE)changed=s.piano.erase_selected();
    }
    statusMessage=changed?(action==CTX_DUPLICATE?"DUPLICATED":(action==CTX_SLICE?"CLIPS SLICED":(action==CTX_MUTE?"CLIP MUTE STATE CHANGED":"DELETED"))):(action==CTX_SLICE?"MOVE PLAYHEAD INSIDE SELECTED CLIP":"NOTHING SELECTED");
    if(changed)commitHistory();
    contextMenuOpen=false;
}
void drawContextMenu(){
    if(!contextMenuOpen)return;
    const char* labels[]={"COPY     CTRL+C","PASTE    CTRL+V","DUPLICATE CTRL+D","DELETE   DEL","SLICE    C","MUTE     M"};
    const int count=contextMenuItemCount(),height=count*44;
    fill(contextMenuX,contextMenuY,230,height,Color{20,23,29,255});
    border(contextMenuX,contextMenuY,230,height,BLUE);
    for(int i=0;i<count;++i){const int y=contextMenuY+i*44;fill(contextMenuX+2,y+2,226,42,(i==3)?Color{65,38,42,255}:CELL);text(contextMenuX+12,y+15,labels[i],i==3?Color{235,155,155,255}:FG,1);}
}

struct EditorSnapshot {
    nexus::PlaylistModel playlist;
    nexus::PianoRollModel piano;
    nexus::MixerModel mixer;
    nexus::MixerGraphModel graph;
    int mixerBank=0,mixerBankPage=0;
    decltype(s.channelSteps) channelSteps{};
    int bpm=128;
    bool metro=false;
    std::array<SynthInstrument,6> trackInstruments{};
    std::array<SynthParameters,6> synthParameters{};
    std::array<std::array<PluginSlot,2>,128> trackPlugins{};
};
nexus::FixedHistory<EditorSnapshot,32> history;
const char* projectPath="/data/nexus_audio/current.nxa";
EditorSnapshot captureEditor(){return {s.playlist,s.piano,s.mixer,s.graph,s.mixerBank,s.mixerBankPage,s.channelSteps,s.bpm,s.metro,s.trackInstruments,s.synthParameters,s.trackPlugins};}
void restoreEditor(const EditorSnapshot& v){s.playlist=v.playlist;s.piano=v.piano;s.mixer=v.mixer;s.graph=v.graph;s.mixerBank=v.mixerBank;s.mixerBankPage=v.mixerBankPage;s.channelSteps=v.channelSteps;s.bpm=v.bpm;s.metro=v.metro;s.trackInstruments=v.trackInstruments;s.synthParameters=v.synthParameters;s.trackPlugins=v.trackPlugins;}
void commitHistory(){history.push(captureEditor());}
void undoEdit(){EditorSnapshot v{};if(history.undo(v))restoreEditor(v);}
void redoEdit(){EditorSnapshot v{};if(history.redo(v))restoreEditor(v);}
nexus::MixerGraphModel::NodeRef graphNode(std::size_t index){
    if(index<128)return nexus::MixerGraphModel::NodeRef::track(static_cast<std::uint8_t>(index));
    if(index<160)return nexus::MixerGraphModel::NodeRef::bus(static_cast<std::uint8_t>(index-128));
    return nexus::MixerGraphModel::NodeRef::fx(static_cast<std::uint8_t>(index-160));
}
nexus::MixerGraphModel::NodeRef graphRef(std::uint8_t type,std::uint8_t index){
    switch(static_cast<nexus::MixerGraphModel::NodeType>(type)){
        case nexus::MixerGraphModel::NodeType::track:return nexus::MixerGraphModel::NodeRef::track(index);
        case nexus::MixerGraphModel::NodeType::bus:return nexus::MixerGraphModel::NodeRef::bus(index);
        case nexus::MixerGraphModel::NodeType::fx_return:return nexus::MixerGraphModel::NodeRef::fx(index);
        case nexus::MixerGraphModel::NodeType::master:return nexus::MixerGraphModel::NodeRef::master();
        default:return nexus::MixerGraphModel::NodeRef::master();
    }
}
void importGraph(const nexus::ProjectData& data){
    nexus::MixerGraphModel candidate;
    for(std::size_t i=0;i<data.buses.size();++i){const auto& c=data.buses[i];candidate.set_bus_controls(i,{c.gain,c.pan,c.muted!=0,c.solo!=0});}
    for(std::size_t i=0;i<data.fxReturns.size();++i){const auto& c=data.fxReturns[i];candidate.set_fx_controls(i,{c.gain,c.pan,c.muted!=0,c.solo!=0});}
    for(std::size_t i=0;i<data.graph.size();++i){const auto& n=data.graph[i];candidate.set_output(graphNode(i),graphRef(n.outputType,n.outputIndex));}
    for(std::size_t i=0;i<data.graph.size();++i)for(std::size_t j=0;j<data.graph[i].sends.size();++j){const auto& send=data.graph[i].sends[j];if(send.active)candidate.set_send(graphNode(i),j,graphRef(send.destinationType,send.destinationIndex),send.level);}
    s.graph=candidate;
}
void exportGraph(nexus::ProjectData& data){
    for(std::size_t i=0;i<data.buses.size();++i){nexus::MixerGraphModel::ChannelControls c{};s.graph.get_bus_controls(i,c);data.buses[i]={c.gain,c.pan,static_cast<std::uint8_t>(c.muted),static_cast<std::uint8_t>(c.solo)};}
    for(std::size_t i=0;i<data.fxReturns.size();++i){nexus::MixerGraphModel::ChannelControls c{};s.graph.get_fx_controls(i,c);data.fxReturns[i]={c.gain,c.pan,static_cast<std::uint8_t>(c.muted),static_cast<std::uint8_t>(c.solo)};}
    for(std::size_t i=0;i<data.graph.size();++i){nexus::MixerGraphModel::Routing route{};s.graph.get_routing(graphNode(i),route);auto& n=data.graph[i];n.outputType=static_cast<std::uint8_t>(route.output.type);n.outputIndex=route.output.index;for(std::size_t j=0;j<route.sends.size();++j){const auto& send=route.sends[j];n.sends[j]={static_cast<std::uint8_t>(send.destination.type),send.destination.index,send.level,static_cast<std::uint8_t>(send.active)};}}
}
void saveProjectTo(const char* targetPath,const char* successText){
    ::mkdir("/data/nexus_audio",0777);
    nexus::ProjectData data{};
    std::array<nexus::PlaylistModel::Clip,nexus::PlaylistModel::kCapacity> clips{};
    std::array<nexus::PianoRollModel::Note,nexus::PianoRollModel::kCapacity> notes{};
    s.playlist.export_state(clips);s.piano.export_state(notes);
    for(std::size_t i=0;i<clips.size();++i){const auto& c=clips[i];data.clips[i]={c.start,c.length,c.track,c.kind,static_cast<std::uint8_t>(c.active),c.id,static_cast<std::uint8_t>(c.muted)};data.clips[i].source_offset_frames=c.source_offset_frames;}
    for(std::size_t i=0;i<notes.size();++i){const auto& n=notes[i];data.notes[i]={n.start,n.length,n.pitch,n.velocity,static_cast<std::uint8_t>(n.active),n.id};}
    for(std::size_t r=0;r<8;++r)for(std::size_t c=0;c<16;++c)data.steps[r][c]=s.channelSteps[r][c]?1:0;
    data.bpm=static_cast<std::uint16_t>(s.bpm);data.metronome=s.metro?1:0;
    for(std::size_t track=0;track<s.trackInstruments.size();++track)
        data.instruments[track]=static_cast<std::uint8_t>(s.trackInstruments[track]);
    for(std::size_t track=0;track<s.synthParameters.size();++track){const auto& source=s.synthParameters[track];data.synths[track]={source.attack,source.decay,source.sustain,source.release,source.cutoff,source.resonance,source.osc_a,source.osc_b,source.osc_mix,source.detune,source.unison,source.pulse_width,source.sub_level,source.fm_index,source.noise,source.lfo_rate,source.lfo_depth,source.filter_env};}
    for(std::size_t track=0;track<data.plugins.size();++track)
        for(std::size_t slot=0;slot<2;++slot) {
            const auto& source=s.trackPlugins[track][slot];
            auto& target=data.plugins[track][slot];
            target.id=static_cast<std::uint16_t>(source.id);target.enabled=source.enabled?1:0;
            target.parameters=source.parameters;target.mix=source.mix;
        }
    exportGraph(data);
    data.masterGain=s.mixer.master_gain();
    for(std::size_t i=0;i<data.mixer.size();++i){const auto& c=s.mixer.channel(i);data.mixer[i].gain=c.gain;data.mixer[i].pan=c.pan;
        data.mixer[i].muted=static_cast<std::uint8_t>(c.muted);data.mixer[i].solo=static_cast<std::uint8_t>(c.solo);
        nexus::MixerModel::Routing route{};s.mixer.get_routing(i,route);data.mixer[i].output=route.output;
        for(std::size_t j=0;j<route.sends.size();++j)data.mixer[i].sends[j]={route.sends[j].destination,route.sends[j].level,static_cast<std::uint8_t>(route.sends[j].active)};}
    statusMessage=nexus::ProjectStore::save(targetPath,data)?successText:"SAVE FAILED";
    std::printf("NEXUS: %s (%s)\\n",statusMessage,targetPath);
}
void loadProjectFrom(const char* sourcePath){
    nexus::ProjectData data{};
    if(!nexus::ProjectStore::load(sourcePath,data)){statusMessage="LOAD FAILED / NO VALID PROJECT";std::printf("NEXUS: %s\\n",statusMessage);return;}
    std::array<nexus::PlaylistModel::Clip,nexus::PlaylistModel::kCapacity> clips{};
    std::array<nexus::PianoRollModel::Note,nexus::PianoRollModel::kCapacity> notes{};
    for(std::size_t i=0;i<clips.size();++i){const auto& c=data.clips[i];clips[i]={c.start,c.length,c.track,c.kind,c.id,c.active!=0,false,c.muted!=0};clips[i].source_offset_frames=c.source_offset_frames;}
    for(std::size_t i=0;i<notes.size();++i){const auto& n=data.notes[i];notes[i]={n.start,n.length,n.pitch,n.velocity,n.id,n.active!=0,false};}
    auto playlist=s.playlist;auto piano=s.piano;
    if(!playlist.import_state(clips)||!piano.import_state(notes)){statusMessage="PROJECT DATA INVALID";return;}
    s.playlist=playlist;s.piano=piano;
    s.waveforms={};
    for(std::size_t i=0;i<clips.size();++i)if(clips[i].active&&clips[i].kind==0){
        char clipPath[512];std::snprintf(clipPath,sizeof(clipPath),"/data/nexus_audio/clips/%u.wav",clips[i].id);
        buildWaveformForClip(clips[i].id,clipPath);
    }
    for(std::size_t r=0;r<8;++r)for(std::size_t c=0;c<16;++c)s.channelSteps[r][c]=data.steps[r][c]!=0;
    s.bpm=data.bpm;s.metro=data.metronome!=0;
    nexus::MixerModel restoredMixer;
    if(!restoredMixer.set_master_gain(data.masterGain)){statusMessage="PROJECT MIXER INVALID";return;}
    for(std::size_t i=0;i<data.mixer.size();++i){
        const auto& c=data.mixer[i];
        if(!restoredMixer.set_channel(i,{c.gain,c.pan,c.muted!=0,c.solo!=0})||!restoredMixer.set_output(i,c.output)){statusMessage="PROJECT MIXER INVALID";return;}
        for(std::size_t j=0;j<c.sends.size();++j)if(!restoredMixer.set_send(i,j,c.sends[j].destination,c.sends[j].active?c.sends[j].level:0.0f)){statusMessage="PROJECT MIXER INVALID";return;}
    }
    s.mixer=restoredMixer;
    for(std::size_t track=0;track<s.trackInstruments.size();++track)
        s.trackInstruments[track]=static_cast<SynthInstrument>(data.instruments[track]);
    for(std::size_t track=0;track<s.synthParameters.size();++track){const auto& source=data.synths[track];s.synthParameters[track]={source.attack,source.decay,source.sustain,source.release,source.cutoff,source.resonance,source.osc_a,source.osc_b,source.osc_mix,source.detune,source.unison,source.pulse_width,source.sub_level,source.fm_index,source.noise,source.lfo_rate,source.lfo_depth,source.filter_env};}
    for(std::size_t track=0;track<data.plugins.size();++track)
        for(std::size_t slot=0;slot<2;++slot) {
            const auto& source=data.plugins[track][slot];
            auto& target=s.trackPlugins[track][slot];
            target.id=static_cast<nexus::BuiltinPluginId>(source.id);
            target.enabled=source.enabled!=0;target.parameters=source.parameters;target.mix=source.mix;
        }
    importGraph(data);
    if(audioOutProbe.thread)enqueueAllPlaylistSamples();
    history=decltype(history){};history.push(captureEditor());
    statusMessage="PROJECT LOADED";
    std::printf("NEXUS: %s (%s)\\n",statusMessage,sourcePath);
}
void copySelection(){
    if(s.page==PLAYLIST){pianoClipboardCount=0;if(s.playlist.copy_selected(playlistClipboard,playlistClipboardCount))statusMessage="PLAYLIST COPIED";else statusMessage="NO CLIPS SELECTED";}
    else if(s.page==PIANO){playlistClipboardCount=0;if(s.piano.copy_selected(pianoClipboard,pianoClipboardCount))statusMessage="MIDI NOTES COPIED";else statusMessage="NO NOTES SELECTED";}
}
void pasteSelection(){
    bool ok=false;
    if(s.page==PLAYLIST&&playlistClipboardCount){int end=0,track=5;for(std::size_t i=0;i<playlistClipboardCount;++i){end=std::max(end,static_cast<int>(playlistClipboard[i].start)+playlistClipboard[i].length);track=std::min(track,static_cast<int>(playlistClipboard[i].track));}ok=s.playlist.paste_clips(playlistClipboard,playlistClipboardCount,static_cast<std::uint16_t>(end),static_cast<std::uint8_t>(track));}
    else if(s.page==PIANO&&pianoClipboardCount){int end=0,pitch=127;for(std::size_t i=0;i<pianoClipboardCount;++i){end=std::max(end,static_cast<int>(pianoClipboard[i].start)+pianoClipboard[i].length);pitch=std::min(pitch,static_cast<int>(pianoClipboard[i].pitch));}ok=s.piano.paste_notes(pianoClipboard,pianoClipboardCount,static_cast<std::uint16_t>(end),static_cast<std::uint8_t>(pitch));}
    statusMessage=ok?"PASTED":"PASTE FAILED / EMPTY CLIPBOARD";
    if(ok)commitHistory();
}
void saveProject(){saveProjectTo(projectPath,"PROJECT SAVED");}
void loadProject(){loadProjectFrom(projectPath);}
void recoverAutosave(){loadProjectFrom("/data/nexus_audio/autosave.nxa");if(std::strcmp(statusMessage,"PROJECT LOADED")==0)statusMessage="AUTOSAVE RECOVERED";}
void set(Color c){SDL_SetRenderDrawColor(renderer,c.r,c.g,c.b,c.a);}
int tx(int x){return workspaceOffsetX+static_cast<int>(std::lround(x*workspaceScaleX));}
int ty(int y){return workspaceOffsetY+static_cast<int>(std::lround(y*workspaceScaleY));}
int tw(int w){return std::max(1,static_cast<int>(std::lround(w*workspaceScaleX)));}
int th(int h){return std::max(1,static_cast<int>(std::lround(h*workspaceScaleY)));}
int virtualMouseX(){return static_cast<int>(std::lround((mouseX-workspaceOffsetX)/workspaceScaleX));}
int virtualMouseY(){return static_cast<int>(std::lround((mouseY-workspaceOffsetY)/workspaceScaleY));}
void setWorkspaceTransform(bool enabled){if(!enabled){workspaceScaleX=workspaceScaleY=1.0f;workspaceOffsetX=workspaceOffsetY=0;return;}const auto& r=uiWindows.get(static_cast<nexus::UiWindowLayout::Window>(s.page)).bounds;workspaceScaleX=static_cast<float>(r.width)/1880.0f;workspaceScaleY=static_cast<float>(r.height)/900.0f;workspaceOffsetX=r.x-static_cast<int>(std::lround(20*workspaceScaleX));workspaceOffsetY=r.y-static_cast<int>(std::lround(145*workspaceScaleY));}
bool saveUiLayout(){
    ::mkdir("/data/nexus_audio",0777);
    const auto state=uiWindows.save();
    constexpr const char* temporaryPath="/data/nexus_audio/ui-layout.bin.tmp";
    FILE* f=std::fopen(temporaryPath,"wb");
    if(!f){statusMessage="UI LAYOUT SAVE FAILED";return false;}
    bool ok=std::fwrite(&state,sizeof(state),1,f)==1;
    if(ok)ok=std::fflush(f)==0;
    if(std::fclose(f)!=0)ok=false;
    if(ok)ok=std::rename(temporaryPath,uiLayoutPath)==0;
    if(!ok){std::remove(temporaryPath);statusMessage="UI LAYOUT SAVE FAILED";return false;}
    return true;
}
void loadUiLayout(){
    FILE* f=std::fopen(uiLayoutPath,"rb");
    if(!f)return;
    nexus::UiWindowLayout::SavedLayout state{};
    const bool fullRead=std::fread(&state,sizeof(state),1,f)==1;
    const int trailing=fullRead?std::fgetc(f):EOF;
    const bool cleanEnd=fullRead&&trailing==EOF&&!std::ferror(f);
    const bool closeOk=std::fclose(f)==0;
    if(!cleanEnd||!closeOk||!uiWindows.restore(state))
        statusMessage="UI LAYOUT RESET - INVALID FILE";
}
void fill(int x,int y,int w,int h,Color c){SDL_Rect r{tx(x),ty(y),tw(w),th(h)};set(c);SDL_RenderFillRect(renderer,&r);}
void border(int x,int y,int w,int h,Color c){SDL_Rect r{tx(x),ty(y),tw(w),th(h)};set(c);SDL_RenderDrawRect(renderer,&r);}
void line(int x,int y,int x2,int y2,Color c){set(c);SDL_RenderDrawLine(renderer,tx(x),ty(y),tx(x2),ty(y2));}
const char* bits(char c){
static const char* f[36]={
"01110/10001/10001/11111/10001/10001/10001","11110/10001/10001/11110/10001/10001/11110","01111/10000/10000/10000/10000/10000/01111","11110/10001/10001/10001/10001/10001/11110","11111/10000/10000/11110/10000/10000/11111","11111/10000/10000/11110/10000/10000/10000","01111/10000/10000/10111/10001/10001/01111","10001/10001/10001/11111/10001/10001/10001","11111/00100/00100/00100/00100/00100/11111","00111/00010/00010/00010/10010/10010/01100","10001/10010/10100/11000/10100/10010/10001","10000/10000/10000/10000/10000/10000/11111","10001/11011/10101/10101/10001/10001/10001","10001/11001/10101/10011/10001/10001/10001","01110/10001/10001/10001/10001/10001/01110","11110/10001/10001/11110/10000/10000/10000","01110/10001/10001/10001/10101/10010/01101","11110/10001/10001/11110/10100/10010/10001","01111/10000/10000/01110/00001/00001/11110","11111/00100/00100/00100/00100/00100/00100","10001/10001/10001/10001/10001/10001/01110","10001/10001/10001/10001/10001/01010/00100","10001/10001/10001/10101/10101/10101/01010","10001/10001/01010/00100/01010/10001/10001","10001/10001/01010/00100/00100/00100/00100","11111/00001/00010/00100/01000/10000/11111",
"01110/10001/10011/10101/11001/10001/01110","00100/01100/00100/00100/00100/00100/01110","01110/10001/00001/00010/00100/01000/11111","11110/00001/00001/01110/00001/00001/11110","00010/00110/01010/10010/11111/00010/00010","11111/10000/10000/11110/00001/00001/11110","01110/10000/10000/11110/10001/10001/01110","11111/00001/00010/00100/01000/01000/01000","01110/10001/10001/01110/10001/10001/01110","01110/10001/10001/01111/00001/00001/01110"};
if(c>='A'&&c<='Z')return f[c-'A'];if(c>='0'&&c<='9')return f[26+c-'0'];return "00000/00000/00000/00000/00000/00000/00000";
}
void text(int x,int y,const char* str,Color c,int z=2){for(;*str;++str,x+=6*z){const char*p=bits(*str);for(int r=0;r<7;++r)for(int k=0;k<5;++k)if(p[r*6+k]=='1')fill(x+k*z,y+r*z,z,z,c);}}
void button(int x,int y,int w,int h,const char* name,bool active=false){const int hx=virtualMouseX(),hy=virtualMouseY();const bool hovered=mousePositionKnown&&hx>=x&&hx<x+w&&hy>=y&&hy<y+h;const Color face=active?Color{43,76,108,255}:(hovered?Color{55,65,79,255}:CELL);const Color edge=hovered?Color{115,170,220,255}:(active?BLUE:GRID);fill(x,y,w,h,face);border(x,y,w,h,edge);if(hovered){line(x+3,y+2,x+w-4,y+2,Color{120,175,225,255});}text(x+10,y+(h-14)/2,name,(active||hovered)?FG:DIM);}
void panel(int x,int y,int w,int h,const char* name){fill(x,y,w,h,PANEL);border(x,y,w,h,GRID);fill(x,y,w,38,CELL);text(x+14,y+11,name,FG);}
void switchPage(int p){s.page=static_cast<Page>(std::clamp(p,0,4));s.synthEditorOpen=false;s.pluginPickerOpen=false;s.pluginEditorOpen=false;const auto id=static_cast<nexus::UiWindowLayout::Window>(s.page);uiWindows.setVisible(id,true);uiWindows.focus(id);}
void transport(){fill(0,0,W,74,Color{23,26,32,255});text(24,18,"NEXUS AUDIO",BLUE,3);button(285,12,70,48,"SAVE");button(363,12,70,48,"UNDO");button(441,12,70,48,"REDO");button(519,12,96,48,"BROWSER",s.page==BROWSER);button(650,12,74,48,"PLAY",s.playing);button(732,12,74,48,"STOP");fill(814,12,74,48,Color{25,28,34,255});border(814,12,74,48,GRID);text(826,29,"REC N/A",DIM,1);button(920,12,94,48,"- BPM");fill(1020,12,100,48,CELL);border(1020,12,100,48,GRID);char b[12];std::snprintf(b,sizeof(b),"%d",s.bpm);text(1048,28,b,FG,3);button(1126,12,82,48,"+ BPM");button(1222,12,90,48,"4 4");button(1322,12,110,48,"PATTERN 1",true);button(1442,12,92,48,"SNAP 1 4");button(1544,12,96,48,"METRO",s.metro);text(1680,25,audioOutProbe.thread?"AUDIO ONLINE":"AUDIO OFFLINE",audioOutProbe.thread?GREEN:Color{220,160,78,255});}
void tabs(){const char*n[]={"PLAYLIST","CHANNEL RACK","PIANO ROLL","MIXER","BROWSER"};int x=20,w[]={150,190,170,110,130};for(int i=0;i<5;++i){button(x,88,w[i],42,n[i],s.page==i);x+=w[i]+8;}}
const char* synthLabel(SynthInstrument instrument){switch(instrument){case SynthInstrument::analog_subtractive:return "ANALOG";case SynthInstrument::fm_bell:return "FM BELL";case SynthInstrument::wavetable:return "WAVETABLE";case SynthInstrument::pluck:return "PLUCK";case SynthInstrument::chip:return "CHIP";}return "ANALOG";}
void cycleTrackSynth(int track,int direction){if(track<0||track>=6)return;int value=static_cast<int>(s.trackInstruments[static_cast<std::size_t>(track)]);value=(value+direction+5)%5;s.trackInstruments[static_cast<std::size_t>(track)]=static_cast<SynthInstrument>(value);s.focus=track;commitHistory();statusMessage="TRACK SYNTH CHANGED";}
const char* pluginShortName(const PluginSlot& slot){const auto* descriptor=nexus::find_builtin_plugin(slot.id);return slot.enabled&&descriptor?descriptor->name:"EMPTY";}
int presetIndexForPlugin(nexus::BuiltinPluginId id){
    for(std::size_t i=0;i<nexus::kPluginPresets.size();++i)if(nexus::kPluginPresets[i].id==id)return static_cast<int>(i);
    return 0;
}
void selectBuiltinPlugin(std::size_t index){
    if(index>=nexus::kBuiltinPlugins.size())return;
    const auto& descriptor=nexus::kBuiltinPlugins[index];
    auto& slot=s.trackPlugins[static_cast<std::size_t>(s.pluginPickerTrack)][static_cast<std::size_t>(s.pluginPickerSlot)];
    slot.enabled=true;slot.id=descriptor.id;slot.mix=1.0f;
    for(std::size_t parameter=0;parameter<slot.parameters.size();++parameter)
        slot.parameters[parameter]=descriptor.parameters[parameter].default_value;
    s.pluginPickerSelection=static_cast<int>(index);s.pluginPresetSelection=presetIndexForPlugin(slot.id);
    s.pluginPickerOpen=false;s.pluginEditorOpen=true;commitHistory();statusMessage="BUILT IN EFFECT LOADED";
}
float* synthParameterPointer(SynthParameters& p,int index){
    switch(index){case 0:return &p.attack;case 1:return &p.decay;case 2:return &p.sustain;case 3:return &p.release;case 4:return &p.cutoff;case 5:return &p.resonance;case 6:return &p.osc_a;case 7:return &p.osc_b;case 8:return &p.osc_mix;case 9:return &p.detune;case 10:return &p.unison;case 11:return &p.pulse_width;case 12:return &p.sub_level;case 13:return &p.fm_index;case 14:return &p.noise;case 15:return &p.lfo_rate;case 16:return &p.lfo_depth;case 17:return &p.filter_env;default:return nullptr;}
}
const float kSynthMinimum[18]={0.001f,0.001f,0.0f,0.001f,0.01f,0.0f,0.0f,0.0f,0.0f,0.0f,0.0f,0.05f,0.0f,0.0f,0.0f,0.05f,0.0f,-1.0f};
const float kSynthMaximum[18]={5.0f,5.0f,1.0f,8.0f,1.0f,0.95f,4.0f,4.0f,1.0f,1.0f,1.0f,0.95f,1.0f,1.0f,0.5f,20.0f,1.0f,1.0f};
void formatSynthParameter(int index,const SynthParameters& p,char* output,std::size_t capacity){
    float* value=synthParameterPointer(const_cast<SynthParameters&>(p),index);
    if(!value){std::snprintf(output,capacity,"-");return;}
    if(index==6||index==7){const char* shapes[]={"SINE","SAW","PULSE","TRI","TABLE"};std::snprintf(output,capacity,"%s",shapes[std::clamp(static_cast<int>(std::lround(*value)),0,4)]);return;}
    if(index==0||index==1||index==3)std::snprintf(output,capacity,"%.0f ms",*value*1000.0f);
    else if(index==9)std::snprintf(output,capacity,"%.1f ct",*value*50.0f);
    else if(index==15)std::snprintf(output,capacity,"%.2f Hz",*value);
    else if(index==17)std::snprintf(output,capacity,"%+.0f%%",*value*100.0f);
    else std::snprintf(output,capacity,"%.0f%%",*value*100.0f);
}
void adjustSynthParameter(int index,float direction){
    auto& p=s.synthParameters[static_cast<std::size_t>(s.synthEditorTrack)];
    float* value=synthParameterPointer(p,index);if(!value)return;
    const float step=(index==6||index==7)?1.0f:((index==15)?0.25f:(kSynthMaximum[index]-kSynthMinimum[index])*0.05f);
    *value=std::clamp(*value+direction*step,kSynthMinimum[index],kSynthMaximum[index]);
    if(index==6||index==7)*value=std::round(*value);
    commitHistory();
}
void setSynthParameterFromPointer(int index,int x){
    if(index<0||index>=18)return;
    auto& p=s.synthParameters[static_cast<std::size_t>(s.synthEditorTrack)];
    float* value=synthParameterPointer(p,index);if(!value)return;
    const float v=std::clamp((x-650)/520.0f,0.0f,1.0f);
    *value=kSynthMinimum[index]+v*(kSynthMaximum[index]-kSynthMinimum[index]);
    if(index==6||index==7)*value=std::round(*value);
    commitHistory();
}
int presetIndexForSynth(SynthInstrument instrument){
    for(std::size_t i=0;i<nexus::kSynthPresets.size();++i)if(nexus::kSynthPresets[i].instrument==instrument)return static_cast<int>(i);
    return 0;
}
void applySynthPreset(std::size_t index){
    if(index>=nexus::kSynthPresets.size())return;
    const auto& preset=nexus::kSynthPresets[index];
    s.trackInstruments[static_cast<std::size_t>(s.synthEditorTrack)]=preset.instrument;
    s.synthParameters[static_cast<std::size_t>(s.synthEditorTrack)]=preset.parameters;
    s.synthPresetSelection=static_cast<int>(index);commitHistory();statusMessage="SYNTH PRESET LOADED";
}
struct UserSynthPresetFile {
    char magic[8];
    std::uint32_t version;
    std::uint32_t instrument;
    SynthParameters parameters;
};
bool saveUserSynthPreset(){
    ::mkdir("/data/nexus_audio",0777);
    ::mkdir("/data/nexus_audio/presets",0777);
    char path[160];std::snprintf(path,sizeof(path),"/data/nexus_audio/presets/track_%02d.nxp",s.synthEditorTrack+1);
    UserSynthPresetFile file{{'N','X','S','Y','N','T','H','1'},1u,static_cast<std::uint32_t>(s.trackInstruments[static_cast<std::size_t>(s.synthEditorTrack)]),s.synthParameters[static_cast<std::size_t>(s.synthEditorTrack)]};
    FILE* out=std::fopen(path,"wb");if(!out){statusMessage="USER PRESET SAVE FAILED";return false;}
    const bool wrote=std::fwrite(&file,sizeof(file),1,out)==1;const bool closed=std::fclose(out)==0;const bool ok=wrote&&closed;
    statusMessage=ok?"USER PRESET SAVED":"USER PRESET SAVE FAILED";return ok;
}
bool loadUserSynthPreset(){
    char path[160];std::snprintf(path,sizeof(path),"/data/nexus_audio/presets/track_%02d.nxp",s.synthEditorTrack+1);
    FILE* in=std::fopen(path,"rb");if(!in){statusMessage="NO USER PRESET FOR THIS TRACK";return false;}
    UserSynthPresetFile file{};const bool read=std::fread(&file,sizeof(file),1,in)==1;const int extra=std::fgetc(in);std::fclose(in);
    if(!read||extra!=EOF||std::memcmp(file.magic,"NXSYNTH1",8)!=0||file.version!=1u||file.instrument>static_cast<std::uint32_t>(SynthInstrument::chip)){
        statusMessage="USER PRESET FILE INVALID";return false;
    }
    const auto& p=file.parameters;
    const float values[]={p.attack,p.decay,p.sustain,p.release,p.cutoff,p.resonance,p.osc_a,p.osc_b,p.osc_mix,p.detune,p.unison,p.pulse_width,p.sub_level,p.fm_index,p.noise,p.lfo_rate,p.lfo_depth,p.filter_env};
    for(float v:values)if(!std::isfinite(v)){statusMessage="USER PRESET DATA INVALID";return false;}
    s.trackInstruments[static_cast<std::size_t>(s.synthEditorTrack)]=static_cast<SynthInstrument>(file.instrument);
    s.synthParameters[static_cast<std::size_t>(s.synthEditorTrack)]=p;
    commitHistory();statusMessage="USER PRESET LOADED";return true;
}
void drawSynthEditor(){
    if(!s.synthEditorOpen)return;
    const auto& p=s.synthParameters[static_cast<std::size_t>(s.synthEditorTrack)];
    fill(220,155,1480,850,Color{17,20,26,250});border(220,155,1480,850,BLUE);
    char title[96];std::snprintf(title,sizeof(title),"SYNTH / OSCILLATOR LAB  -  TRACK %02d  /  %s",s.synthEditorTrack+1,synthLabel(s.trackInstruments[static_cast<std::size_t>(s.synthEditorTrack)]));text(250,174,title,FG,2);
    button(1050,165,90,34,"PREV",false);button(1150,165,90,34,"NEXT",false);button(1260,165,90,34,"SAVE",false);button(1360,165,90,34,"LOAD",false);button(1490,165,160,34,"CLOSE",false);
    const auto& preset=nexus::kSynthPresets[static_cast<std::size_t>(std::clamp(s.synthPresetSelection,0,static_cast<int>(nexus::kSynthPresets.size()-1)))];
    text(250,222,preset.name,BLUE,2);text(250,260,"OSCILLATORS / MODULATION",FG,1);
    const char* names[]={"AMP ATTACK","AMP DECAY","AMP SUSTAIN","AMP RELEASE","FILTER CUTOFF","FILTER RESONANCE","OSC A SHAPE","OSC B SHAPE","OSC B MIX","DETUNE (CENTS)","UNISON WIDTH","PULSE WIDTH","SUB OSC LEVEL","FM MOD INDEX","NOISE LEVEL","LFO RATE","LFO DEPTH","FILTER ENV AMOUNT"};
    for(int i=0;i<18;++i){
        const int y=292+i*37;float* value=synthParameterPointer(const_cast<SynthParameters&>(p),i);
        const float normalized=value?(*value-kSynthMinimum[i])/(kSynthMaximum[i]-kSynthMinimum[i]):0.0f;
        text(250,y,names[i],i>=6?BLUE:FG,1);
        fill(650,y+2,520,12,Color{27,31,38,255});
        fill(650,y+2,static_cast<int>(520*std::clamp(normalized,0.0f,1.0f)),12,BLUE);
        border(650,y+2,520,12,GRID);
        char display[32];formatSynthParameter(i,p,display,sizeof(display));text(1190,y,display,DIM,1);
        button(1370,y-5,52,28,"-",false);button(1430,y-5,52,28,"+",false);
    }
    text(250,965,"OSC SHAPES: 0 SINE  1 SAW  2 PULSE  3 TRIANGLE  4 WAVETABLE  |  DRAG ANY SLIDER",DIM,1);
}
void applyPluginPreset(std::size_t index){
    if(index>=nexus::kPluginPresets.size())return;
    const auto& preset=nexus::kPluginPresets[index];
    auto& slot=s.trackPlugins[static_cast<std::size_t>(s.pluginPickerTrack)][static_cast<std::size_t>(s.pluginPickerSlot)];
    slot.enabled=true;slot.id=preset.id;slot.parameters=preset.parameters;slot.mix=preset.mix;
    s.pluginPresetSelection=static_cast<int>(index);s.pluginEditorOpen=true;s.pluginPickerOpen=false;commitHistory();statusMessage="PROCESSING PRESET LOADED";
}
void drawPluginPicker(){
    if(!s.pluginPickerOpen)return;
    fill(180,250,1580,590,Color{17,20,26,255});border(180,250,1580,590,BLUE);
    text(205,270,"52 BUILT IN EFFECTS  /  SELECT A MODULE",FG,2);
    button(1490,260,92,32,"BYPASS",false);button(1590,260,120,32,"CLOSE",false);
    for(std::size_t i=0;i<nexus::kBuiltinPlugins.size();++i){
        const int x=200+static_cast<int>(i%11)*140;
        const int y=310+static_cast<int>(i/11)*100;
        char label[24];std::snprintf(label,sizeof(label),"%02d %.12s",static_cast<int>(i+1),nexus::kBuiltinPlugins[i].name);
        button(x,y,134,78,label,static_cast<int>(i)==s.pluginPickerSelection);
    }
}
void drawPluginEditor(){
    if(!s.pluginEditorOpen)return;
    const auto& slot=s.trackPlugins[static_cast<std::size_t>(s.pluginPickerTrack)][static_cast<std::size_t>(s.pluginPickerSlot)];
    const auto* descriptor=nexus::find_builtin_plugin(slot.id);
    if(!slot.enabled||!descriptor){s.pluginEditorOpen=false;return;}
    fill(350,300,1220,500,Color{17,20,26,255});border(350,300,1220,500,BLUE);
    text(380,322,descriptor->name,FG,3);
    button(1160,315,120,34,"REPLACE",false);button(1290,315,100,34,"BYPASS",false);button(1400,315,130,34,"CLOSE",false);
    button(390,365,72,30,"PREV",false);button(470,365,72,30,"NEXT",false);
    const auto& preset=nexus::kPluginPresets[static_cast<std::size_t>(std::clamp(s.pluginPresetSelection,0,static_cast<int>(nexus::kPluginPresets.size()-1)))];text(565,373,preset.name,BLUE,1);
    for(std::size_t i=0;i<4;++i){
        const int y=420+70*static_cast<int>(i);
        text(390,y,descriptor->parameters[i].name,FG,1);
        const float range=descriptor->parameters[i].maximum-descriptor->parameters[i].minimum;
        const float normalized=range>0?(slot.parameters[i]-descriptor->parameters[i].minimum)/range:0;
        fill(650,y+2,520,12,Color{27,31,38,255});
        fill(650,y+2,static_cast<int>(520*std::clamp(normalized,0.0f,1.0f)),12,BLUE);
        border(650,y+2,520,12,GRID);
        char value[32];std::snprintf(value,sizeof(value),"%.3f",slot.parameters[i]);text(1180,y,value,DIM,1);
        button(1370,y-8,52,30,"-",false);button(1430,y-8,52,30,"+",false);
    }
    text(390,710,"WET / DRY",FG,1);
    fill(650,712,520,12,Color{27,31,38,255});fill(650,712,static_cast<int>(520*slot.mix),12,GREEN);border(650,712,520,12,GRID);
    char mixValue[24];std::snprintf(mixValue,sizeof(mixValue),"%.2f",slot.mix);text(1180,710,mixValue,DIM,1);
    button(1370,700,52,30,"-",false);button(1430,700,52,30,"+",false);
}
void playlist(){panel(20,145,1880,900,"PLAYLIST ARRANGEMENT");button(1300,150,120,28,"SELECT",playlistTool==TOOL_SELECT);button(1424,150,120,28,"DRAW",playlistTool==TOOL_DRAW);button(1548,150,120,28,"SLICE",playlistTool==TOOL_SLICE);button(1672,150,120,28,"MUTE",playlistTool==TOOL_MUTE);int l=190,t=218,h=118,cw=100;for(int b=0;b<16;++b){char n[8];std::snprintf(n,sizeof(n),"%d",b+1);text(l+b*cw+8,193,n,DIM);line(l+b*cw,t,l+b*cw,1015,GRID);}for(int i=0;i<6;++i){int y=t+i*h;fill(21,y,168,h-2,Color{33,37,45,255});char n[16];std::snprintf(n,sizeof(n),"TRACK %02d",i+1);text(34,y+12,n,i==s.focus?BLUE:FG);button(28,y+46,140,30,synthLabel(s.trackInstruments[static_cast<std::size_t>(i)]),i==s.focus);}for(std::size_t i=0;i<nexus::PlaylistModel::kCapacity;++i){const auto*c=s.playlist.at(i);if(!c)continue;int x=l+c->start*cw+4,y=t+c->track*h+10,w=c->length*cw-8;Color col=c->muted?Color{42,45,50,255}:(c->kind?Color{60,88,116,255}:Color{48,98,79,255});fill(x,y,w,76,col);border(x,y,w,76,c->selected?Color{255,190,75,255}:(c->kind?BLUE:GREEN));if(c->muted)text(x+10,y+16,"MUTED",DIM);else if(c->kind)text(x+10,y+16,"PATTERN CLIP",FG);else{char audioLabel[40];std::snprintf(audioLabel,sizeof(audioLabel),"AUDIO CLIP  #%u",c->id);text(x+10,y+12,audioLabel,FG);if(const auto* wave=waveformForClip(c->id);wave&&wave->frameCount>0){const std::uint64_t visibleFrames=static_cast<std::uint64_t>(c->length)*240ull*48000ull/std::max(20,s.bpm);const std::size_t first=std::min<std::size_t>(47,static_cast<std::size_t>(static_cast<std::uint64_t>(c->source_offset_frames)*wave->peaks.size()/wave->frameCount));const std::size_t last=std::clamp<std::size_t>(static_cast<std::size_t>((static_cast<std::uint64_t>(c->source_offset_frames)+visibleFrames)*wave->peaks.size()/wave->frameCount),first+1,wave->peaks.size());for(std::size_t peak=first;peak<last;++peak){const int px=x+4+static_cast<int>((w-8)*(peak-first)/std::max<std::size_t>(1,last-first));const int amp=std::max(1,static_cast<int>(wave->peaks[peak]*25.0f));line(px,y+52-amp,px,y+52+amp,GREEN);}}} }if(s.playlistMarqueeSelecting){const int left=std::min(s.playlistMarqueeStartBar,s.playlistMarqueeEndBar),right=std::max(s.playlistMarqueeStartBar,s.playlistMarqueeEndBar);const int top=std::min(s.playlistMarqueeStartTrack,s.playlistMarqueeEndTrack),bottom=std::max(s.playlistMarqueeStartTrack,s.playlistMarqueeEndTrack);border(190+left*100,218+top*118,(right-left+1)*100,(bottom-top+1)*118,Color{255,190,75,255});}}
void rack(){panel(20,145,1880,900,"CHANNEL RACK STEP SEQUENCER");const char*n[]={"KICK","SNARE","CLOSED HAT","OPEN HAT","CLAP","BASS","LEAD","FX"};for(int i=0;i<8;++i){int y=210+i*94;fill(38,y,260,76,Color{34,39,47,255});border(38,y,260,76,GRID);text(58,y+18,n[i],i==s.focus?BLUE:FG);text(58,y+48,"M  S",DIM,1);for(int j=0;j<16;++j){int x=330+j*88;bool on=s.channelSteps[i][j];fill(x,y+10,70,56,on?Color{55,111,91,255}:CELL);border(x,y+10,70,56,j==s.step?BLUE:(on?GREEN:GRID));}}text(40,980,"SELECT STEP TO TOGGLE",DIM);}
constexpr int PIANO_X=190,PIANO_Y=220,PIANO_ROW_H=54,PIANO_VISIBLE_STEPS=16;
int piano_step_at(int x){return std::clamp(s.pianoScrollStep+(x-PIANO_X)/s.pianoCellWidth,0,255);}
int piano_row_at(int y){return std::clamp((y-PIANO_Y)/PIANO_ROW_H,0,11);}
int piano_pitch_at(int y){return s.pianoTopPitch-piano_row_at(y);}
void piano_mouse_down(int x,int y,Uint8 button){
    if(x<PIANO_X||y<PIANO_Y||y>=PIANO_Y+12*PIANO_ROW_H||x>=PIANO_X+PIANO_VISIBLE_STEPS*s.pianoCellWidth)return;
    const int step=piano_step_at(x),row=piano_row_at(y),pitch=piano_pitch_at(y);
    s.step=step;s.focus=row;
    if(button==SDL_BUTTON_LEFT){const SDL_Keymod mod=SDL_GetModState();if(mod&KMOD_CTRL){s.marqueeSelecting=true;s.marqueeAdditive=(mod&KMOD_SHIFT)!=0;s.marqueeStartStep=s.marqueeEndStep=step;s.marqueeStartPitch=s.marqueeEndPitch=pitch;s.draggingNote=false;s.resizingNote=false;return;}if(mod&KMOD_SHIFT){s.piano.toggle_selection_at(static_cast<std::uint16_t>(step),static_cast<std::uint8_t>(pitch));return;}}
    if(button==SDL_BUTTON_RIGHT){
        if(!s.piano.selected_at(static_cast<std::uint16_t>(step),static_cast<std::uint8_t>(pitch)))
            s.piano.select_at(static_cast<std::uint16_t>(step),static_cast<std::uint8_t>(pitch));
        openContextMenu(x,y);
        return;
    }
    if(button!=SDL_BUTTON_LEFT)return;
    const bool hit=s.piano.selected_at(static_cast<std::uint16_t>(step),static_cast<std::uint8_t>(pitch))||s.piano.select_at(static_cast<std::uint16_t>(step),static_cast<std::uint8_t>(pitch));
    if(!hit){
        s.piano.create(static_cast<std::uint16_t>(step),static_cast<std::uint8_t>(pitch),2,100);
        s.draggingNote=s.piano.selected()!=nullptr;s.resizingNote=false;
    }else{
        const auto* note=s.piano.selected();
        const int right=PIANO_X+(static_cast<int>(note->start)+note->length-s.pianoScrollStep)*s.pianoCellWidth;
        s.resizingNote=x>=right-12;
        s.draggingNote=!s.resizingNote;
    }
    s.noteDragStep=step;s.noteDragPitch=pitch;
}
int piano_velocity_at(int y){return std::clamp((1010-y)*127/80,1,127);}
void piano_velocity_mouse_down(int x,int y){
    if(x<PIANO_X||x>=PIANO_X+PIANO_VISIBLE_STEPS*s.pianoCellWidth||y<920||y>=1020)return;
    const int step=piano_step_at(x);s.step=step;
    if(s.piano.select_start(static_cast<std::uint16_t>(step))){
        s.piano.set_velocity_selected(piano_velocity_at(y));s.draggingVelocity=true;
    }
}
void piano_mouse_motion(int x,int y){
    if(s.marqueeSelecting){s.marqueeEndStep=piano_step_at(x);s.marqueeEndPitch=piano_pitch_at(std::clamp(y,PIANO_Y,PIANO_Y+12*PIANO_ROW_H-1));return;}
    if(s.draggingVelocity){s.piano.set_velocity_selected(piano_velocity_at(std::clamp(y,920,1019)));return;}
    if(!s.draggingNote&&!s.resizingNote)return;
    const int step=piano_step_at(x),pitch=piano_pitch_at(std::clamp(y,PIANO_Y,PIANO_Y+12*PIANO_ROW_H-1));
    if(s.resizingNote){s.piano.resize_selected(step-s.noteDragStep);s.noteDragStep=step;}
    else if(s.draggingNote){s.piano.move_selected(step-s.noteDragStep,pitch-s.noteDragPitch);s.noteDragStep=step;s.noteDragPitch=pitch;}
}
void piano_mouse_up(){
    if(s.marqueeSelecting){
        const int left=std::min(s.marqueeStartStep,s.marqueeEndStep);
        const int right=std::max(s.marqueeStartStep,s.marqueeEndStep);
        const int low=std::min(s.marqueeStartPitch,s.marqueeEndPitch);
        const int high=std::max(s.marqueeStartPitch,s.marqueeEndPitch);
        s.piano.select_rectangle(static_cast<std::uint16_t>(left),
            static_cast<std::uint16_t>(std::min(256,right+1)),
            static_cast<std::uint8_t>(low),static_cast<std::uint8_t>(high),s.marqueeAdditive);
    }
    s.marqueeSelecting=false;
}
void piano(){
    panel(20,145,1880,900,"PIANO ROLL PATTERN 01");
    const char* pitchNames[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    for(int r=0;r<12;++r){
        const int y=PIANO_Y+r*PIANO_ROW_H;
        const int pitch=s.pianoTopPitch-r;
        const int semitone=((pitch%12)+12)%12;
        const bool black=semitone==1||semitone==3||semitone==6||semitone==8||semitone==10;
        fill(38,y,145,PIANO_ROW_H,black?Color{36,41,49,255}:Color{174,183,190,255});
        fill(38,y+PIANO_ROW_H-2,145,2,Color{95,106,116,255});
        if(black)fill(38,y,91,PIANO_ROW_H-5,Color{28,32,38,255});
        if(r==s.focus)border(38,y,145,PIANO_ROW_H,Color{255,190,75,255});
        char k[16];std::snprintf(k,sizeof(k),"%s%d",pitchNames[semitone],pitch/12-1);
        text(140,y+18,k,black?Color{225,230,237,255}:Color{24,30,36,255},1);
        line(PIANO_X,y,PIANO_X+PIANO_VISIBLE_STEPS*s.pianoCellWidth,y,GRID);
    }
    fill(190,188,PIANO_VISIBLE_STEPS*s.pianoCellWidth,26,Color{27,32,39,255});
    for(int j=0;j<PIANO_VISIBLE_STEPS;++j){const int x=PIANO_X+j*s.pianoCellWidth;if(j%4==0){char bar[8];std::snprintf(bar,sizeof(bar),"%d",(s.pianoScrollStep+j)/4+1);text(x+6,195,bar,DIM,1);}line(x,188,x,870,j%4==0?Color{85,98,112,255}:GRID);}
    for(int j=0;j<PIANO_VISIBLE_STEPS;++j){const int x=PIANO_X+j*s.pianoCellWidth;line(x,PIANO_Y,x,870,GRID);}
    for(std::size_t i=0;i<nexus::PianoRollModel::kCapacity;++i){
        const auto* note=s.piano.at(i);if(!note||note->pitch>s.pianoTopPitch||note->pitch<s.pianoTopPitch-11)continue;
        const int visibleStart=std::max(static_cast<int>(note->start),s.pianoScrollStep);
        const int visibleEnd=std::min(static_cast<int>(note->start+note->length),s.pianoScrollStep+PIANO_VISIBLE_STEPS);
        if(visibleEnd<=visibleStart)continue;
        const int x=PIANO_X+(visibleStart-s.pianoScrollStep)*s.pianoCellWidth+5;
        const int y=PIANO_Y+(s.pianoTopPitch-note->pitch)*PIANO_ROW_H+6;
        const int w=std::max(8,(visibleEnd-visibleStart)*s.pianoCellWidth-10);
        fill(x,y,w,PIANO_ROW_H-12,Color{58,119,159,255});
        border(x,y,w,PIANO_ROW_H-12,note->selected?Color{255,190,75,255}:BLUE);
    }
    if(s.step>=s.pianoScrollStep&&s.step<s.pianoScrollStep+PIANO_VISIBLE_STEPS)border(PIANO_X+(s.step-s.pianoScrollStep)*s.pianoCellWidth,PIANO_Y,s.pianoCellWidth,PIANO_ROW_H*12,BLUE);
    text(40,900,"LEFT DRAG MOVE  EDGE RESIZE  RIGHT CLICK DELETE",DIM);
    fill(190,920,PIANO_VISIBLE_STEPS*s.pianoCellWidth,100,Color{24,27,33,255});border(190,920,PIANO_VISIBLE_STEPS*s.pianoCellWidth,100,GRID);text(205,935,"CONTROL LANE  /  VELOCITY",DIM);for(int guide=1;guide<=3;++guide)line(190,920+guide*22,190+PIANO_VISIBLE_STEPS*s.pianoCellWidth,920+guide*22,Color{48,55,65,255});
    if(s.marqueeSelecting){const int left=std::min(s.marqueeStartStep,s.marqueeEndStep),right=std::max(s.marqueeStartStep,s.marqueeEndStep);const int high=std::max(s.marqueeStartPitch,s.marqueeEndPitch),low=std::min(s.marqueeStartPitch,s.marqueeEndPitch);if(right>=s.pianoScrollStep&&left<s.pianoScrollStep+PIANO_VISIBLE_STEPS&&high<=s.pianoTopPitch&&low>=s.pianoTopPitch-11){const int x=PIANO_X+(std::max(left,s.pianoScrollStep)-s.pianoScrollStep)*s.pianoCellWidth;const int y=PIANO_Y+(s.pianoTopPitch-high)*PIANO_ROW_H;const int w=(std::min(right,s.pianoScrollStep+PIANO_VISIBLE_STEPS)-std::max(left,s.pianoScrollStep)+1)*s.pianoCellWidth;const int h=(high-low+1)*PIANO_ROW_H;border(x,y,w,h,Color{255,190,75,255});}}
    for(int column=0;column<PIANO_VISIBLE_STEPS;++column){
        const int step=s.pianoScrollStep+column;int velocity=0;
        for(std::size_t i=0;i<nexus::PianoRollModel::kCapacity;++i){const auto* n=s.piano.at(i);if(n&&n->start==step)velocity=std::max(velocity,static_cast<int>(n->velocity));}
        fill(PIANO_X+column*s.pianoCellWidth+std::max(4,s.pianoCellWidth/2-12),1008-velocity*70/127,24,std::max(1,velocity*70/127),velocity?BLUE:GRID);
    }
}
void cycleMixerOutput(int direction){
    if(s.focus<0||s.focus>=11)return;
    const auto index=static_cast<std::size_t>(s.focus);
    nexus::MixerModel::Routing route{};s.mixer.get_routing(index,route);
    int position=static_cast<int>(route.output)+1;
    for(int attempt=0;attempt<129;++attempt){
        position=(position+direction+129)%129;
        const std::int16_t candidate=position==0?nexus::MixerModel::kMasterOutput:static_cast<std::int16_t>(position-1);
        if(s.mixer.set_output(index,candidate)){statusMessage="MIXER OUTPUT ROUTED";commitHistory();return;}
    }
    statusMessage="NO VALID ROUTE";
}
void toggleMixerSend(){
    if(s.focus<0||s.focus>=11)return;
    const auto index=static_cast<std::size_t>(s.focus);
    nexus::MixerModel::Routing route{};s.mixer.get_routing(index,route);
    if(route.sends[0].active){s.mixer.clear_send(index,0);statusMessage="SEND REMOVED";commitHistory();return;}
    for(std::size_t offset=1;offset<nexus::MixerModel::kMaxChannels;++offset){
        const auto destination=(index+offset)%nexus::MixerModel::kMaxChannels;
        if(s.mixer.set_send(index,0,static_cast<std::int16_t>(destination),0.35f)){statusMessage="SEND CREATED -35%";commitHistory();return;}
    }
    statusMessage="NO VALID SEND DESTINATION";
}
nexus::MixerGraphModel::NodeRef selectedGraphNode(int index){
    return s.mixerBank==1?nexus::MixerGraphModel::NodeRef::bus(static_cast<std::uint8_t>(index)):
        nexus::MixerGraphModel::NodeRef::fx(static_cast<std::uint8_t>(index));
}
nexus::MixerGraphModel::ChannelControls selectedGraphControls(int index){
    nexus::MixerGraphModel::ChannelControls c{};
    if(s.mixerBank==1)s.graph.get_bus_controls(static_cast<std::size_t>(index),c);
    else s.graph.get_fx_controls(static_cast<std::size_t>(index),c);
    return c;
}
void setSelectedGraphControls(int index,nexus::MixerGraphModel::ChannelControls c){
    if(s.mixerBank==1)s.graph.set_bus_controls(static_cast<std::size_t>(index),c);
    else s.graph.set_fx_controls(static_cast<std::size_t>(index),c);
}
void cycleGraphOutput(int direction){
    if(s.focus<0||s.focus>=11)return;
    const auto source=selectedGraphNode(s.focus);
    nexus::MixerGraphModel::Routing route{};if(!s.graph.get_routing(source,route))return;
    int position=route.output.type==nexus::MixerGraphModel::NodeType::master?-1:
        (route.output.type==nexus::MixerGraphModel::NodeType::track?route.output.index:
        (route.output.type==nexus::MixerGraphModel::NodeType::bus?128+route.output.index:160+route.output.index));
    for(int attempt=0;attempt<177;++attempt){
        position=(position+direction+177)%177;
        const auto candidate=position==176?nexus::MixerGraphModel::NodeRef::master():graphNode(static_cast<std::size_t>(position));
        if(s.graph.set_output(source,candidate)){statusMessage="TYPED GRAPH OUTPUT ROUTED";commitHistory();return;}
    }
    statusMessage="NO VALID GRAPH OUTPUT";
}
void cycleGraphSendSlot(int direction){s.mixerSendSlot=(s.mixerSendSlot+direction+static_cast<int>(nexus::MixerGraphModel::kSends))%static_cast<int>(nexus::MixerGraphModel::kSends);statusMessage="SEND SLOT SELECTED";}
void toggleGraphSend(){
    if(s.focus<0||s.focus>=11)return;
    const auto source=selectedGraphNode(s.focus);const auto slot=static_cast<std::size_t>(s.mixerSendSlot);
    nexus::MixerGraphModel::Routing route{};if(!s.graph.get_routing(source,route))return;
    if(route.sends[slot].active){s.graph.clear_send(source,slot);statusMessage="GRAPH SEND REMOVED";commitHistory();return;}
    const int sourceIndex=s.mixerBank==1?128+s.focus:160+s.focus;
    for(int offset=1;offset<=177;++offset){const int position=(sourceIndex+offset)%177;const auto destination=position==176?nexus::MixerGraphModel::NodeRef::master():graphNode(static_cast<std::size_t>(position));if(s.graph.set_send(source,slot,destination,0.35f)){statusMessage="GRAPH SEND CREATED -35%";commitHistory();return;}}
    statusMessage="NO VALID GRAPH SEND";
}
void cycleGraphSendDestination(int direction){
    if(s.focus<0||s.focus>=11)return;const auto source=selectedGraphNode(s.focus);const auto slot=static_cast<std::size_t>(s.mixerSendSlot);nexus::MixerGraphModel::Routing route{};if(!s.graph.get_routing(source,route)||!route.sends[slot].active){statusMessage="SELECT AN ACTIVE SEND";return;}
    const auto current=route.sends[slot].destination;int position=current.type==nexus::MixerGraphModel::NodeType::master?176:(current.type==nexus::MixerGraphModel::NodeType::track?current.index:(current.type==nexus::MixerGraphModel::NodeType::bus?128+current.index:160+current.index));
    for(int attempt=0;attempt<177;++attempt){position=(position+direction+177)%177;const auto destination=position==176?nexus::MixerGraphModel::NodeRef::master():graphNode(static_cast<std::size_t>(position));if(destination.type==current.type&&destination.index==current.index)continue;if(s.graph.set_send(source,slot,destination,route.sends[slot].level)){statusMessage="SEND DESTINATION UPDATED";commitHistory();return;}}
    statusMessage="NO VALID SEND DESTINATION";
}
void adjustGraphSendLevel(float delta){
    if(s.focus<0||s.focus>=11)return;const auto source=selectedGraphNode(s.focus);const auto slot=static_cast<std::size_t>(s.mixerSendSlot);nexus::MixerGraphModel::Routing route{};if(!s.graph.get_routing(source,route))return;
    if(!route.sends[slot].active){toggleGraphSend();if(!s.graph.get_routing(source,route)||!route.sends[slot].active)return;}
    const float level=std::clamp(route.sends[slot].level+delta,0.0f,1.0f);if(level<=0.0001f)s.graph.clear_send(source,slot);else s.graph.set_send(source,slot,route.sends[slot].destination,level);statusMessage="SEND LEVEL UPDATED";
}
void setGraphSendLevelFromPointer(int mouseX,int stripX){
    if(s.focus<0||s.focus>=11)return;const auto source=selectedGraphNode(s.focus);const auto slot=static_cast<std::size_t>(s.mixerSendSlot);nexus::MixerGraphModel::Routing route{};if(!s.graph.get_routing(source,route))return;
    const float level=std::clamp((mouseX-(stripX+18))/96.0f,0.0f,1.0f);
    if(!route.sends[slot].active){const int sourceIndex=s.mixerBank==1?128+s.focus:160+s.focus;for(int offset=1;offset<=177;++offset){const int position=(sourceIndex+offset)%177;const auto destination=position==176?nexus::MixerGraphModel::NodeRef::master():graphNode(static_cast<std::size_t>(position));if(s.graph.set_send(source,slot,destination,std::max(0.01f,level)))break;}}
    else if(level<=0.001f)s.graph.clear_send(source,slot);else s.graph.set_send(source,slot,route.sends[slot].destination,level);
    statusMessage="SEND LEVEL UPDATED";
}
void mixer(){
    panel(20,145,1880,900,"MIXER / INSERTS / BUS / FX RETURNS");
    button(45,188,150,24,"INSERTS",s.mixerBank==0);
    button(202,188,150,24,"BUS",s.mixerBank==1);
    button(359,188,150,24,"FX RETURNS",s.mixerBank==2);
    if(s.mixerBank>0){button(525,188,38,24,"<",s.mixerBankPage>0);button(568,188,38,24,">",s.mixerBankPage<(s.mixerBank==1?2:1));}
    if(s.mixerBank==0){
        for(int i=0;i<12;++i){
            const int x=42+i*151;const bool master=i==11;
            fill(x,215,132,730,Color{34,38,46,255});border(x,215,132,730,GRID);
            char n[16];std::snprintf(n,sizeof(n),master?"MASTER":"INSERT %02d",i+1);
            text(x+10,232,n,(i==s.focus)?BLUE:FG,1);
            const float gain=master?s.mixer.master_gain():s.mixer.channel(static_cast<std::size_t>(i)).gain;
            const int knobY=540-static_cast<int>(gain*130.0f);
            fill(x+18,280,96,260,Color{22,25,31,255});border(x+18,280,96,260,GRID);
            fill(x+56,knobY,20,10,master?GREEN:BLUE);
            char value[16];std::snprintf(value,sizeof(value),"%d%%",static_cast<int>(gain*100.0f));
            text(x+35,555,value,FG,1);
            if(!master){
                const auto& c=s.mixer.channel(static_cast<std::size_t>(i));
                fill(x+18,590,96,8,Color{22,25,31,255});fill(x+18,590,static_cast<int>((c.pan+1.0f)*48.0f),8,BLUE);
                text(x+28,610,c.pan<-.05f?"PAN L":(c.pan>.05f?"PAN R":"PAN C"),DIM,1);
                nexus::MixerModel::Routing route{};s.mixer.get_routing(static_cast<std::size_t>(i),route);
                char outputLabel[24];if(route.output<0)std::snprintf(outputLabel,sizeof(outputLabel),"OUT: MASTER");else std::snprintf(outputLabel,sizeof(outputLabel),"OUT: %03d",route.output+1);
                char sendLabel[24];if(route.sends[0].active)std::snprintf(sendLabel,sizeof(sendLabel),"SEND: %03d",route.sends[0].destination+1);else std::snprintf(sendLabel,sizeof(sendLabel),"ADD SEND");
                button(x+8,642,116,28,outputLabel,false);button(x+8,676,116,28,sendLabel,route.sends[0].active);
                button(x+20,790,42,38,"M",c.muted);button(x+68,790,42,38,"S",c.solo);
                if(i<6){
                    button(x+8,842,54,28,"FX 1",s.trackPlugins[static_cast<std::size_t>(i)][0].enabled);
                    button(x+68,842,54,28,"FX 2",s.trackPlugins[static_cast<std::size_t>(i)][1].enabled);
                    text(x+8,880,pluginShortName(s.trackPlugins[static_cast<std::size_t>(i)][0]),DIM,1);
                    text(x+8,895,pluginShortName(s.trackPlugins[static_cast<std::size_t>(i)][1]),DIM,1);
                }
            }else{text(x+25,610,"MASTER OUT",DIM,1);button(x+20,790,90,38,"MASTER",true);}
        }
    }else{
        const int total=s.mixerBank==1?32:16;
        const int visible=11;
        for(int i=0;i<12;++i){
            const int x=42+i*151;const bool master=i==11;
            fill(x,215,132,730,Color{34,38,46,255});border(x,215,132,730,GRID);
            if(master){text(x+10,232,"MASTER",GREEN,1);text(x+25,610,"MASTER OUT",DIM,1);button(x+20,790,90,38,"MASTER",true);continue;}
            const int index=s.mixerBankPage*visible+i;
            if(index>=total){fill(x,215,132,730,Color{24,27,33,255});border(x,215,132,730,GRID);text(x+35,560,"EMPTY",DIM,1);continue;}
            const int actual=index;
            char n[20];std::snprintf(n,sizeof(n),s.mixerBank==1?"BUS %02d":"FX %02d",actual+1);
            text(x+10,232,n,(actual==s.focus)?BLUE:FG,1);
            const auto c=selectedGraphControls(actual);
            const int knobY=540-static_cast<int>(c.gain*130.0f);
            fill(x+18,280,96,260,Color{22,25,31,255});border(x+18,280,96,260,GRID);
            fill(x+56,knobY,20,10,BLUE);
            char value[16];std::snprintf(value,sizeof(value),"%d%%",static_cast<int>(c.gain*100.0f));text(x+35,555,value,FG,1);
            fill(x+18,590,96,8,Color{22,25,31,255});fill(x+18,590,static_cast<int>((c.pan+1.0f)*48.0f),8,BLUE);
            text(x+28,610,c.pan<-.05f?"PAN L":(c.pan>.05f?"PAN R":"PAN C"),DIM,1);
            nexus::MixerGraphModel::Routing route{};s.graph.get_routing(selectedGraphNode(actual),route);
            auto describe=[](nexus::MixerGraphModel::NodeRef ref,char* out,std::size_t size,const char* prefix){
                if(ref.type==nexus::MixerGraphModel::NodeType::master)std::snprintf(out,size,"%s MASTER",prefix);
                else if(ref.type==nexus::MixerGraphModel::NodeType::track)std::snprintf(out,size,"%s T%03d",prefix,ref.index+1);
                else if(ref.type==nexus::MixerGraphModel::NodeType::bus)std::snprintf(out,size,"%s B%02d",prefix,ref.index+1);
                else std::snprintf(out,size,"%s F%02d",prefix,ref.index+1);
            };
            char outputLabel[24],sendLabel[24];describe(route.output,outputLabel,sizeof(outputLabel),"OUT:");
            const auto& activeSend=route.sends[static_cast<std::size_t>(s.mixerSendSlot)];
            if(activeSend.active)describe(activeSend.destination,sendLabel,sizeof(sendLabel),"SEND:");else std::snprintf(sendLabel,sizeof(sendLabel),"ADD SEND");
            button(x+8,642,116,28,outputLabel,false);button(x+8,676,116,28,sendLabel,activeSend.active);
            for(int slot=0;slot<4;++slot){char slotLabel[4];std::snprintf(slotLabel,sizeof(slotLabel),"S%d",slot+1);button(x+8+slot*29,712,26,24,slotLabel,s.mixerSendSlot==slot);}
            fill(x+18,748,96,8,Color{22,25,31,255});if(activeSend.active)fill(x+18,748,static_cast<int>(activeSend.level*96.0f),8,GREEN);border(x+18,746,96,12,GRID);
            char sendLevel[16];std::snprintf(sendLevel,sizeof(sendLevel),"LEVEL %d%%",static_cast<int>(activeSend.level*100.0f));text(x+24,766,sendLevel,DIM,1);
            button(x+20,790,42,38,"M",c.muted);button(x+68,790,42,38,"S",c.solo);
        }
        char pageLabel[80];std::snprintf(pageLabel,sizeof(pageLabel),s.mixerBank==1?"BUS BANK %d / 3  |  32 TOTAL":"FX RETURN BANK %d / 2  |  16 TOTAL",s.mixerBankPage+1);
        text(45,886,pageLabel,DIM,1);
    }
    text(45,910,"DRAG GAIN / PAN / SEND LEVEL  |  SELECT S1-S4  |  G TOGGLE SEND  |  H CYCLE SEND DESTINATION",DIM,1);
    drawPluginPicker();
    drawPluginEditor();
}

struct BrowserEntry { char name[256]{}; bool directory=false; std::uint64_t size=0; };
std::array<BrowserEntry,128> browserEntries{};
std::size_t browserEntryCount=0;
int browserSelected=0,browserScroll=0;
char browserPath[512]="/app0/sce_sys";
Uint32 browserLastClick=0;
int browserLastClickIndex=-1;
using BrowserWavInfo = nexus::WavInfo;
BrowserWavInfo browserWavInfo{};
void browserReadWavInfo();
bool browserSelectedPath(char* out,std::size_t capacity);
bool browserIsWav(const char* name) {
    const char* dot=std::strrchr(name,'.'); if(!dot||std::strlen(dot)!=4) return false;
    char extension[5]{}; for(int i=0;i<4;++i) extension[i]=static_cast<char>(std::tolower(static_cast<unsigned char>(dot[i])));
    return std::strcmp(extension,".wav")==0;
}
bool browserImportSelected() {
    char source[768]; if(!browserSelectedPath(source,sizeof(source)))return false;
    if(browserSelected<0||static_cast<std::size_t>(browserSelected)>=browserEntryCount||browserEntries[static_cast<std::size_t>(browserSelected)].directory)return false;
    ::mkdir("/data/nexus_audio",0777);::mkdir("/data/nexus_audio/samples",0777);
    char destination[768];std::snprintf(destination,sizeof(destination),"/data/nexus_audio/samples/%s",browserEntries[static_cast<std::size_t>(browserSelected)].name);
    FILE* exists=std::fopen(destination,"rb");if(exists){std::fclose(exists);statusMessage="SAMPLE ALREADY IN PROJECT";return true;}
    FILE* in=std::fopen(source,"rb");if(!in){statusMessage="IMPORT SOURCE OPEN FAILED";return false;}
    FILE* out=std::fopen(destination,"wb");if(!out){std::fclose(in);statusMessage="IMPORT DESTINATION FAILED";return false;}
    std::array<unsigned char,65536> chunk{};bool ok=true;
    for(;;){const std::size_t got=std::fread(chunk.data(),1,chunk.size(),in);if(got&&std::fwrite(chunk.data(),1,got,out)!=got){ok=false;break;}if(got<chunk.size()){if(std::ferror(in))ok=false;break;}}
    if(std::fclose(in)!=0)ok=false;
    if(std::fclose(out)!=0)ok=false;
    if(!ok){std::remove(destination);statusMessage="SAMPLE IMPORT FAILED";return false;}
    statusMessage="SAMPLE COPIED INTO PROJECT LIBRARY";return true;
}
void browserScan(const char* path) {
    DIR* dir=opendir(path);
    if(!dir){statusMessage="FOLDER NOT AVAILABLE";return;}
    std::snprintf(browserPath,sizeof(browserPath),"%s",path);
    browserEntryCount=0; browserSelected=0; browserScroll=0;
    while(dirent* item=readdir(dir)) {
        if(item->d_name[0]=='.') continue;
        char full[768]; std::snprintf(full,sizeof(full),"%s/%s",browserPath,item->d_name);
        struct stat st{}; if(stat(full,&st)!=0) continue;
        const bool isDir=S_ISDIR(st.st_mode);
        if(!isDir && !browserIsWav(item->d_name)) continue;
        if(browserEntryCount>=browserEntries.size()) continue;
        auto& e=browserEntries[browserEntryCount++]; std::snprintf(e.name,sizeof(e.name),"%s",item->d_name);
        e.directory=isDir; e.size=isDir?0:static_cast<std::uint64_t>(st.st_size);
    }
    closedir(dir);
    std::sort(browserEntries.begin(),browserEntries.begin()+static_cast<std::ptrdiff_t>(browserEntryCount),
        [](const BrowserEntry& a,const BrowserEntry& b){if(a.directory!=b.directory)return a.directory>b.directory;return std::strcmp(a.name,b.name)<0;});
    browserReadWavInfo();
    statusMessage=browserEntryCount?"BROWSER READY":"NO WAV FILES IN THIS FOLDER";
}
void browserInit() {
    ::mkdir("/data/nexus_audio",0777); ::mkdir("/data/nexus_audio/samples",0777);
    DIR* probe=opendir(browserPath);
    if(probe){closedir(probe);browserScan(browserPath);}
    else {DIR* project=opendir("/data/nexus_audio/samples");if(project){closedir(project);browserScan("/data/nexus_audio/samples");}else {DIR* usb=opendir("/mnt/usb0");if(usb){closedir(usb);browserScan("/mnt/usb0");}else browserScan("/data");}}
}
void browserParent() {
    if(std::strcmp(browserPath,"/") == 0) return;
    char* slash=std::strrchr(browserPath,'/');
    if(!slash)return;
    if(slash==browserPath)slash[1]='\0';else *slash='\0';
    char next[512];std::snprintf(next,sizeof(next),"%s",browserPath);browserScan(next);
}
bool browserSelectedPath(char* out,std::size_t capacity) {
    if(browserSelected<0||static_cast<std::size_t>(browserSelected)>=browserEntryCount)return false;
    std::snprintf(out,capacity,"%s/%s",browserPath,browserEntries[static_cast<std::size_t>(browserSelected)].name);return true;
}
void browserReadWavInfo() {
    browserWavInfo = {};
    char path[768];
    if (!browserSelectedPath(path, sizeof(path)) || browserSelected < 0 ||
        static_cast<std::size_t>(browserSelected) >= browserEntryCount ||
        browserEntries[static_cast<std::size_t>(browserSelected)].directory) return;
    FILE* file = std::fopen(path, "rb");
    if (!file) return;
    nexus::read_wav_info(file, browserWavInfo);
    std::fclose(file);
}

void browserOpenSelected() {
    if(browserSelected<0||static_cast<std::size_t>(browserSelected)>=browserEntryCount)return;
    const auto& e=browserEntries[static_cast<std::size_t>(browserSelected)];
    char full[768];if(!browserSelectedPath(full,sizeof(full)))return;
    if(e.directory){browserScan(full);return;}
    SDL_AudioSpec sourceSpec{};Uint8* sourceBytes=nullptr;Uint32 sourceLength=0;
    if(!SDL_LoadWAV(full,&sourceSpec,&sourceBytes,&sourceLength)){statusMessage="CANNOT DECODE WAV FILE";return;}
    if(sourceLength==0){SDL_FreeWAV(sourceBytes);statusMessage="EMPTY WAV FILE";return;}
    if(sourceLength>64u*1024u*1024u){SDL_FreeWAV(sourceBytes);statusMessage="WAV TOO LARGE FOR PREVIEW";return;}
    AudioFileCommand command{};
    SDL_AudioCVT cvt{};const int built=SDL_BuildAudioCVT(&cvt,sourceSpec.format,sourceSpec.channels,sourceSpec.freq,AUDIO_F32SYS,2,48000);
    if(built<0){SDL_FreeWAV(sourceBytes);statusMessage="UNSUPPORTED WAV FORMAT";return;}
    if(built==0){command.bytes=sourceBytes;command.length=sourceLength;command.sdlOwned=true;}
    else if(cvt.len_mult>0&&static_cast<std::size_t>(sourceLength)*static_cast<std::size_t>(cvt.len_mult)<=64u*1024u*1024u){
        cvt.len=static_cast<int>(sourceLength);
        cvt.buf=static_cast<Uint8*>(SDL_malloc(static_cast<std::size_t>(sourceLength)*static_cast<std::size_t>(cvt.len_mult)));
        if(!cvt.buf){SDL_FreeWAV(sourceBytes);statusMessage="WAV MEMORY ALLOCATION FAILED";return;}
        std::memcpy(cvt.buf,sourceBytes,sourceLength);SDL_FreeWAV(sourceBytes);
        if(SDL_ConvertAudio(&cvt)!=0){SDL_free(cvt.buf);statusMessage="WAV CONVERSION FAILED";return;}
        command.bytes=cvt.buf;command.length=static_cast<Uint32>(cvt.len_cvt);command.sdlOwned=false;
    }else{SDL_FreeWAV(sourceBytes);statusMessage="UNSUPPORTED WAV FORMAT";return;}
    if(!audioOutProbe.thread&&!startAudioOutProbe()){if(command.sdlOwned)SDL_FreeWAV(command.bytes);else SDL_free(command.bytes);return;}
    if(audioOutProbe.previewCommands.try_push(command))statusMessage="WAV PREVIEW QUEUED";
    else{if(command.sdlOwned)SDL_FreeWAV(command.bytes);else SDL_free(command.bytes);statusMessage="AUDIO BUSY - TRY AGAIN";}
}
void browserActivate() {
    if(browserSelected>=0&&static_cast<std::size_t>(browserSelected)<browserEntryCount&&browserEntries[static_cast<std::size_t>(browserSelected)].directory)browserOpenSelected();
    else browserOpenSelected();
}
void browserStopPreview() {
    if(!audioOutProbe.thread)return;
    AudioFileCommand command{};command.stop=true;
    if(audioOutProbe.previewCommands.try_push(command))statusMessage="SAMPLE PREVIEW STOPPED";
    else statusMessage="AUDIO BUSY - TRY AGAIN";
}
bool copyFileBounded(const char* source,const char* destination){
    FILE* in=std::fopen(source,"rb");if(!in)return false;
    FILE* out=std::fopen(destination,"wb");if(!out){std::fclose(in);return false;}
    std::array<unsigned char,65536> chunk{};bool ok=true;
    for(;;){const std::size_t got=std::fread(chunk.data(),1,chunk.size(),in);if(got&&std::fwrite(chunk.data(),1,got,out)!=got){ok=false;break;}if(got<chunk.size()){if(std::ferror(in))ok=false;break;}}
    if(std::fclose(in)!=0)ok=false;if(std::fclose(out)!=0)ok=false;
    if(!ok)std::remove(destination);return ok;
}
bool browserAddSampleToPlaylist(){
    if(!browserImportSelected())return false;
    if(browserSelected<0||static_cast<std::size_t>(browserSelected)>=browserEntryCount)return false;
    const auto& entry=browserEntries[static_cast<std::size_t>(browserSelected)];
    if(entry.directory||!browserIsWav(entry.name)||!browserWavInfo.valid)return false;
    char libraryPath[768],clipDirectory[256],clipPath[512];
    std::snprintf(libraryPath,sizeof(libraryPath),"/data/nexus_audio/samples/%s",entry.name);
    ::mkdir("/data/nexus_audio/clips",0777);
    const int track=std::clamp(s.focus,0,5),start=std::clamp(s.step,0,15);
    const double duration=static_cast<double>(browserWavInfo.dataBytes)/browserWavInfo.byteRate;
    const double secondsPerBar=240.0/std::max(20,s.bpm);
    const int bars=std::clamp(static_cast<int>(std::ceil(duration/secondsPerBar)),1,16-start);
    if(!s.playlist.create(static_cast<std::uint16_t>(start),static_cast<std::uint8_t>(track),static_cast<std::uint16_t>(bars),0)){
        statusMessage="PLAYLIST FULL";return false;
    }
    const auto* clip=s.playlist.selected();
    if(!clip){statusMessage="CLIP CREATE FAILED";return false;}
    std::snprintf(clipDirectory,sizeof(clipDirectory),"/data/nexus_audio/clips");
    std::snprintf(clipPath,sizeof(clipPath),"%s/%u.wav",clipDirectory,clip->id);
    if(!copyFileBounded(libraryPath,clipPath)){
        s.playlist.erase_selected();statusMessage="CLIP ASSET COPY FAILED";return false;
    }
    buildWaveformForClip(clip->id,clipPath);
    if(audioOutProbe.thread&&!enqueueSampleClip(clip->id,clipPath))statusMessage="CLIP PLACED - AUDIO LOAD QUEUE FULL";
    commitHistory();if(std::strcmp(statusMessage,"CLIP PLACED - AUDIO LOAD QUEUE FULL")!=0)statusMessage="SAMPLE ADDED TO PLAYLIST";return true;
}
void browserMoveSelection(int delta) {
    if(browserEntryCount==0){browserSelected=0;return;}
    browserSelected=std::clamp(browserSelected+delta,0,static_cast<int>(browserEntryCount)-1);
    if(browserSelected<browserScroll)browserScroll=browserSelected;
    if(browserSelected>=browserScroll+16)browserScroll=browserSelected-15;
    browserReadWavInfo();
}
void browserClick(int x,int y) {
    if(y>=198&&y<244) {
        if(x>=480&&x<580)browserParent();
        else if(x>=590&&x<710)browserScan(browserPath);
        else if(x>=720&&x<850)browserOpenSelected();
        else if(x>=870&&x<1010)browserScan("/data/nexus_audio/samples");
        else if(x>=1020&&x<1150)browserScan("/mnt/usb0");
        else if(x>=1160&&x<1270)browserScan("/mnt/usb1");
        else if(x>=1280&&x<1400)browserScan("/app0/sce_sys");
        return;
    }
    if(x>=45&&x<435&&y>=258&&y<648) {
        const int root=(y-258)/78;
        if(root==0)browserScan("/data/nexus_audio/samples");
        else if(root==1)browserScan("/mnt/usb0");
        else if(root==2)browserScan("/mnt/usb1");
        else if(root==3)browserScan("/data");
        else if(root==4)browserScan("/app0/sce_sys");
        return;
    }
    if(x>=480&&x<1370&&y>=292&&y<932) {
        const int row=(y-292)/40,index=browserScroll+row;
        if(index<0||static_cast<std::size_t>(index)>=browserEntryCount)return;
        browserSelected=index;browserReadWavInfo();
        const Uint32 now=SDL_GetTicks();
        if(browserLastClickIndex==index&&now-browserLastClick<380)browserActivate();
        browserLastClick=now;browserLastClickIndex=index;
        return;
    }
    if(x>=1425&&x<1615&&y>=820&&y<900)browserOpenSelected();
    if(x>=1630&&x<1820&&y>=820&&y<900)browserStopPreview();
    if(x>=1425&&x<1675&&y>=730&&y<800)browserAddSampleToPlaylist();
}

void browser(){
    panel(20,145,1880,900,"BROWSER  |  WAV SAMPLES");
    button(480,198,92,38,"UP");
    button(580,198,118,38,"REFRESH");
    button(708,198,148,38,"PREVIEW",browserSelected>=0&&static_cast<std::size_t>(browserSelected)<browserEntryCount&&!browserEntries[static_cast<std::size_t>(browserSelected)].directory);
    button(870,198,140,38,"PROJECT");
    button(1020,198,120,38,"USB 0");
    button(1150,198,120,38,"USB 1");
    button(1280,198,120,38,"FACTORY",std::strcmp(browserPath,"/app0/sce_sys")==0);
    fill(1410,198,460,38,Color{22,25,31,255});border(1410,198,460,38,GRID);text(1422,211,browserPath,DIM,1);
    const char* roots[]={"PROJECT SAMPLES","USB DRIVE 0","USB DRIVE 1","SYSTEM DATA","FACTORY BANK"};
    for(int i=0;i<5;++i){const int y=258+i*78;fill(45,y,390,62,(i==0)?Color{43,64,86,255}:CELL);border(45,y,390,62,i==0?BLUE:GRID);text(62,y+23,roots[i],i==0?FG:DIM);}
    fill(480,250,890,690,Color{22,25,31,255});border(480,250,890,690,GRID);
    text(500,264,"NAME",DIM,1);text(1210,264,"SIZE",DIM,1);line(492,286,1358,286,GRID);
    for(int row=0;row<16;++row){const int index=browserScroll+row,y=292+row*40;if(index>=static_cast<int>(browserEntryCount))break;const auto& e=browserEntries[static_cast<std::size_t>(index)];fill(492,y,866,38,index==browserSelected?Color{43,64,86,255}:Color{29,33,40,255});text(506,y+12,e.directory?"[DIR]":"[WAV]",e.directory?BLUE:GREEN,1);text(570,y+12,e.name,FG,1);if(!e.directory){char size[32];if(e.size>=1048576)std::snprintf(size,sizeof(size),"%.1f MB",e.size/1048576.0);else std::snprintf(size,sizeof(size),"%llu KB",static_cast<unsigned long long>(e.size/1024));text(1220,y+12,size,DIM,1);}}
    fill(1400,250,470,690,Color{22,25,31,255});border(1400,250,470,690,GRID);
    text(1425,276,"SAMPLE PREVIEW",BLUE,2);
    if(browserSelected>=0&&static_cast<std::size_t>(browserSelected)<browserEntryCount){const auto& e=browserEntries[static_cast<std::size_t>(browserSelected)];text(1425,330,e.name,FG,2);text(1425,378,e.directory?"FOLDER":"WAV AUDIO FILE",DIM,1);if(!e.directory){char size[64];std::snprintf(size,sizeof(size),"FILE SIZE: %llu KB",static_cast<unsigned long long>(e.size/1024));text(1425,414,size,DIM,1);if(browserWavInfo.valid){char meta[96],duration[64];std::snprintf(meta,sizeof(meta),"%u Hz  |  %u CH  |  %u BIT",browserWavInfo.rate,browserWavInfo.channels,browserWavInfo.bits);const double seconds=static_cast<double>(browserWavInfo.dataBytes)/browserWavInfo.byteRate;std::snprintf(duration,sizeof(duration),"DURATION: %02u:%05.2f",static_cast<unsigned>(seconds/60.0),seconds-60.0*static_cast<unsigned>(seconds/60.0));text(1425,454,meta,DIM,1);text(1425,488,duration,DIM,1);text(1425,522,browserWavInfo.format==3?"IEEE FLOAT WAV":(browserWavInfo.format==1?"PCM WAV":"WAV FORMAT"),DIM,1);}else text(1425,454,"WAV HEADER NOT RECOGNIZED",Color{220,160,78,255},1);}}
    else text(1425,330,"SELECT A WAV FILE",DIM,2);
    button(1425,730,250,62,"ADD TO PLAYLIST",browserSelected>=0&&static_cast<std::size_t>(browserSelected)<browserEntryCount&&!browserEntries[static_cast<std::size_t>(browserSelected)].directory);
    button(1425,820,190,54,"PLAY PREVIEW",browserSelected>=0&&static_cast<std::size_t>(browserSelected)<browserEntryCount&&!browserEntries[static_cast<std::size_t>(browserSelected)].directory);
    button(1630,820,190,54,"STOP PREVIEW",audioOutProbe.thread!=nullptr);
    text(45,936,"SUPPORTED: WAV  |  DOUBLE CLICK FOLDER TO OPEN  |  DOUBLE CLICK WAV TO PREVIEW",DIM,1);
    text(45,970,"KEYS: UP/DOWN SELECT  ENTER OPEN/PREVIEW  BACKSPACE UP ONE FOLDER  SPACE PREVIEW",DIM,1);
}

void drawMouseCursor(){if(!mousePositionKnown)return;const int x=std::clamp(mouseX,0,W-1),y=std::clamp(mouseY,0,H-1);const Color outline{5,7,10,255},inside{244,247,250,255};line(x,y,x,y+21,outline);line(x,y,x+14,y+14,outline);line(x+14,y+14,x+8,y+15,outline);line(x+8,y+15,x+12,y+22,outline);line(x+12,y+22,x+8,y+24,outline);line(x+8,y+24,x+4,y+16,outline);line(x+4,y+16,x,y+21,outline);line(x+1,y+3,x+1,y+18,inside);line(x+2,y+3,x+11,y+13,inside);line(x+11,y+14,x+6,y+14,inside);line(x+6,y+14,x+9,y+21,inside);line(x+8,y+22,x+4,y+15,inside);}
void drawWorkspaceHover(){if(!mousePositionKnown)return;const int x=virtualMouseX(),y=virtualMouseY();if(s.page==PLAYLIST&&x>=190&&x<1890&&y>=218&&y<926){const int bar=(x-190)/100,track=(y-218)/118;border(190+bar*100,218+track*118,100,118,Color{105,145,180,255});}else if(s.page==RACK&&x>=330&&x<330+16*88&&y>=220&&y<210+8*94+76){const int step=(x-330)/88,row=(y-210)/94;border(330+step*88,210+row*94+10,70,56,Color{115,170,220,255});}else if(s.page==PIANO&&x>=PIANO_X&&x<PIANO_X+PIANO_VISIBLE_STEPS*s.pianoCellWidth&&y>=PIANO_Y&&y<PIANO_Y+12*PIANO_ROW_H){const int step=(x-PIANO_X)/s.pianoCellWidth,row=(y-PIANO_Y)/PIANO_ROW_H;border(PIANO_X+step*s.pianoCellWidth,PIANO_Y+row*PIANO_ROW_H,s.pianoCellWidth,PIANO_ROW_H,Color{115,170,220,255});}else if(s.page==MIXER&&x>=42&&x<42+12*151&&y>=215&&y<945){const int strip=(x-42)/151;border(42+strip*151,215,132,730,Color{90,130,170,255});}else if(s.page==BROWSER&&x>=492&&x<1358&&y>=292&&y<932){const int row=(y-292)/40;const int index=browserScroll+row;if(index>=0&&static_cast<std::size_t>(index)<browserEntryCount&&index!=browserSelected)border(492,292+row*40,866,38,Color{82,110,140,255});}}
void render(){
    fill(0,0,W,H,BG);transport();tabs();
    const Page activePage=s.page;
    std::array<int,5> order{{0,1,2,3,4}};
    std::sort(order.begin(),order.end(),[](int a,int b){
        return uiWindows.get(static_cast<nexus::UiWindowLayout::Window>(a)).z<
               uiWindows.get(static_cast<nexus::UiWindowLayout::Window>(b)).z;
    });
    const char* names[]={"PLAYLIST","CHANNEL RACK","PIANO ROLL","MIXER","BROWSER"};
    for(const int index:order){
        const auto id=static_cast<nexus::UiWindowLayout::Window>(index);
        const auto& entry=uiWindows.get(id);
        if(!entry.visible)continue;
        SDL_Rect windowClip{entry.bounds.x,entry.bounds.y,entry.bounds.width,entry.bounds.height};
        SDL_RenderSetClipRect(renderer,&windowClip);
        s.page=static_cast<Page>(index);
        setWorkspaceTransform(true);
        switch(s.page){case PLAYLIST:playlist();drawSynthEditor();break;case RACK:rack();break;case PIANO:piano();break;case MIXER:mixer();break;case BROWSER:browser();break;}
        drawWorkspaceHover();
        if(s.page==activePage)drawContextMenu();
        fill(20,145,1880,30,Color{35,43,54,255});
        border(20,145,1880,900,index==static_cast<int>(activePage)?BLUE:GRID);
        text(34,155,names[index],index==static_cast<int>(activePage)?FG:DIM,1);
        button(1838,147,48,24,"X",false);
        fill(1884,1014,16,16,BLUE);
    }
    SDL_RenderSetClipRect(renderer,nullptr);
    s.page=activePage;setWorkspaceTransform(false);
    fill(0,1048,W,32,Color{14,16,20,255});
    text(22,1056,"NEXUS AUDIO  MULTI-WINDOW WORKSPACE",DIM,1);
    text(1110,1056,"F5 PLAYLIST | F6 RACK | F7 PIANO | F8 BROWSER | F9 MIXER | F10 AUDIO",DIM,1);
    text(22,1028,statusMessage,BLUE,1);drawMouseCursor();
}
void activate(){if(s.page==RACK)s.channelSteps[std::clamp(s.focus,0,7)][s.step%16]=!s.channelSteps[std::clamp(s.focus,0,7)][s.step%16];else if(s.page==PIANO){const auto pitch=static_cast<std::uint8_t>(s.pianoTopPitch-std::clamp(s.focus,0,11));if(s.piano.select_at(static_cast<std::uint16_t>(s.step),pitch))s.piano.erase_selected();else s.piano.create(static_cast<std::uint16_t>(s.step),pitch,2,100);}else if(s.page==PLAYLIST){if(!s.playlist.selected())s.playlist.create(0,static_cast<std::uint8_t>(std::clamp(s.focus,0,5)),2,0);else s.playlist.duplicate_selected();}else if(s.page==MIXER){if(s.mixerBank==0)s.focus=(s.focus+1)%12;else{s.focus=(s.focus+1)%(s.mixerBank==1?32:16);s.mixerBankPage=s.focus/11;}}else if(s.page==BROWSER)browserActivate();}
void click(int x,int y){if(s.synthEditorOpen){
    if(x>=1490&&x<1650&&y>=165&&y<199){s.synthEditorOpen=false;return;}
    if(x>=1260&&x<1350&&y>=165&&y<199){saveUserSynthPreset();return;}
    if(x>=1360&&x<1450&&y>=165&&y<199){loadUserSynthPreset();return;}
    if(x>=1050&&x<1140&&y>=165&&y<199){s.synthPresetSelection=(s.synthPresetSelection+static_cast<int>(nexus::kSynthPresets.size())-1)%static_cast<int>(nexus::kSynthPresets.size());applySynthPreset(static_cast<std::size_t>(s.synthPresetSelection));return;}
    if(x>=1150&&x<1240&&y>=165&&y<199){s.synthPresetSelection=(s.synthPresetSelection+1)%static_cast<int>(nexus::kSynthPresets.size());applySynthPreset(static_cast<std::size_t>(s.synthPresetSelection));return;}
    for(int i=0;i<18;++i){const int rowY=292+i*37;
        if(y>=rowY&&y<rowY+18&&x>=650&&x<1170){setSynthParameterFromPointer(i,x);s.draggingSynthParameter=i;return;}
        if(y>=rowY-5&&y<rowY+23&&x>=1370&&x<1422){adjustSynthParameter(i,-1.0f);return;}
        if(y>=rowY-5&&y<rowY+23&&x>=1430&&x<1482){adjustSynthParameter(i,1.0f);return;}
    }
    s.synthEditorOpen=false;return;
}if(y>=145&&y<175&&x>=1838&&x<1888){contextMenuOpen=false;uiWindows.setVisible(static_cast<nexus::UiWindowLayout::Window>(s.page),false);int best=-1,bestZ=-1;for(int i=0;i<5;++i){const auto id=static_cast<nexus::UiWindowLayout::Window>(i);const auto& entry=uiWindows.get(id);if(entry.visible&&entry.z>bestZ){best=i;bestZ=entry.z;}}if(best<0)best=0;const auto next=static_cast<nexus::UiWindowLayout::Window>(best);uiWindows.setVisible(next,true);uiWindows.focus(next);s.page=static_cast<Page>(best);saveUiLayout();return;}if(s.page==BROWSER&&y>=145){browserClick(x,y);return;}if(contextMenuOpen){if(x>=contextMenuX&&x<contextMenuX+230&&y>=contextMenuY&&y<contextMenuY+contextMenuItemCount()*44){const int item=(y-contextMenuY)/44;if(item>=0&&item<contextMenuItemCount())runContextAction(static_cast<ContextAction>(item));}else contextMenuOpen=false;return;}if(s.page==MIXER&&s.pluginEditorOpen){
    auto& slot=s.trackPlugins[static_cast<std::size_t>(s.pluginPickerTrack)][static_cast<std::size_t>(s.pluginPickerSlot)];
    const auto* descriptor=nexus::find_builtin_plugin(slot.id);
    if(x>=1400&&x<1530&&y>=315&&y<349){s.pluginEditorOpen=false;return;}
    if(y>=365&&y<395&&x>=390&&x<462){s.pluginPresetSelection=(s.pluginPresetSelection+static_cast<int>(nexus::kPluginPresets.size())-1)%static_cast<int>(nexus::kPluginPresets.size());applyPluginPreset(static_cast<std::size_t>(s.pluginPresetSelection));return;}
    if(y>=365&&y<395&&x>=470&&x<542){s.pluginPresetSelection=(s.pluginPresetSelection+1)%static_cast<int>(nexus::kPluginPresets.size());applyPluginPreset(static_cast<std::size_t>(s.pluginPresetSelection));return;}
    if(x>=1160&&x<1280&&y>=315&&y<349){s.pluginEditorOpen=false;s.pluginPickerOpen=true;return;}
    if(x>=1290&&x<1390&&y>=315&&y<349){slot.enabled=false;s.pluginEditorOpen=false;commitHistory();statusMessage="INSERT BYPASSED";return;}
    if(descriptor){
        for(std::size_t parameter=0;parameter<4;++parameter){
            const int rowY=420+70*static_cast<int>(parameter);
            const float minimum=descriptor->parameters[parameter].minimum,maximum=descriptor->parameters[parameter].maximum;
            if(y>=rowY+2&&y<rowY+16&&x>=650&&x<1170){
                slot.parameters[parameter]=minimum+(maximum-minimum)*std::clamp((x-650)/520.0f,0.0f,1.0f);
                s.draggingPluginParameter=static_cast<int>(parameter);commitHistory();return;
            }
            const float step=(maximum-minimum)*0.05f;
            if(y>=rowY-8&&y<rowY+22&&x>=1370&&x<1422){
                slot.parameters[parameter]=std::max(descriptor->parameters[parameter].minimum,slot.parameters[parameter]-step);
                commitHistory();return;
            }
            if(y>=rowY-8&&y<rowY+22&&x>=1430&&x<1482){
                slot.parameters[parameter]=std::min(descriptor->parameters[parameter].maximum,slot.parameters[parameter]+step);
                commitHistory();return;
            }
        }
        if(y>=712&&y<726&&x>=650&&x<1170){slot.mix=std::clamp((x-650)/520.0f,0.0f,1.0f);s.draggingPluginMix=true;commitHistory();return;}
        if(y>=700&&y<730&&x>=1370&&x<1422){slot.mix=std::max(0.0f,slot.mix-0.05f);commitHistory();return;}
        if(y>=700&&y<730&&x>=1430&&x<1482){slot.mix=std::min(1.0f,slot.mix+0.05f);commitHistory();return;}
    }
    s.pluginEditorOpen=false;return;
}if(s.page==MIXER&&s.pluginPickerOpen){
    if(x>=1590&&x<1710&&y>=260&&y<292){s.pluginPickerOpen=false;return;}
    if(x>=1490&&x<1582&&y>=260&&y<292){s.trackPlugins[static_cast<std::size_t>(s.pluginPickerTrack)][static_cast<std::size_t>(s.pluginPickerSlot)].enabled=false;s.pluginPickerOpen=false;commitHistory();statusMessage="INSERT BYPASSED";return;}
    if(x>=200&&x<1750&&y>=310&&y<810){
        const int column=(x-200)/140,row=(y-310)/100;
        if(column>=0&&column<11&&row>=0&&row<5&&x<200+column*140+134&&y<310+row*100+78){
            const std::size_t index=static_cast<std::size_t>(row*11+column);
            if(index<nexus::kBuiltinPlugins.size()){selectBuiltinPlugin(index);return;}
        }
    }
    s.pluginPickerOpen=false;return;
}if(y>=12&&y<60&&x>=285&&x<355){saveProjectTo(projectPath,"PROJECT SAVED");return;}if(y>=12&&y<60&&x>=363&&x<433){undoEdit();statusMessage="UNDO";return;}if(y>=12&&y<60&&x>=441&&x<511){redoEdit();statusMessage="REDO";return;}if(y>=12&&y<60&&x>=519&&x<615){switchPage(BROWSER);statusMessage="BROWSER";return;}if(x>=650&&x<724&&y>=12&&y<60){s.playing=!s.playing;return;}if(x>=732&&x<806&&y>=12&&y<60){s.playing=false;return;}if(x>=920&&x<1014){s.bpm=std::max(40,s.bpm-1);return;}if(x>=1126&&x<1208){s.bpm=std::min(300,s.bpm+1);return;}if(x>=1544&&x<1640){s.metro=!s.metro;return;}if(s.page==MIXER&&y>=188&&y<213){
    if(x>=45&&x<195){s.mixerBank=0;s.mixerBankPage=0;s.focus=0;return;}
    if(x>=202&&x<352){s.mixerBank=1;s.mixerBankPage=0;s.focus=0;return;}
    if(x>=359&&x<509){s.mixerBank=2;s.mixerBankPage=0;s.focus=0;return;}
    if(x>=525&&x<563&&s.mixerBank>0){s.mixerBankPage=std::max(0,s.mixerBankPage-1);s.focus=s.mixerBankPage*11;return;}
    if(x>=568&&x<606&&s.mixerBank>0){s.mixerBankPage=std::min(s.mixerBank==1?2:1,s.mixerBankPage+1);s.focus=s.mixerBankPage*11;return;}
    return;
}
if(s.page==MIXER&&y>=215&&y<945&&x>=42&&x<42+12*151){
    const int strip=std::clamp((x-42)/151,0,11);
    const int index=s.mixerBank==0?strip:s.mixerBankPage*11+strip;
    if((s.mixerBank==1&&strip<11&&index>=32)||(s.mixerBank==2&&strip<11&&index>=16))return;
    s.focus=index;s.mixerDragStrip=strip;
    const int sx=42+strip*151;
    if(s.mixerBank==0&&strip<6&&y>=842&&y<872){
        s.pluginPickerTrack=index;s.pluginPickerSlot=x<sx+64?0:1;s.pluginPickerSelection=0;s.pluginPresetSelection=presetIndexForPlugin(s.trackPlugins[static_cast<std::size_t>(index)][static_cast<std::size_t>(s.pluginPickerSlot)].id);if(s.trackPlugins[static_cast<std::size_t>(index)][static_cast<std::size_t>(s.pluginPickerSlot)].enabled)s.pluginEditorOpen=true;else s.pluginPickerOpen=true;return;
    }
    if(s.mixerBank>0&&strip<11){
        if(y>=642&&y<672){cycleGraphOutput(1);return;}
        if(y>=676&&y<708){if(SDL_GetModState()&KMOD_SHIFT)cycleGraphSendDestination(1);else toggleGraphSend();return;}
        if(y>=712&&y<740){s.mixerSendSlot=std::clamp((x-(sx+8))/29,0,3);statusMessage="SEND SLOT SELECTED";return;}
        if(y>=742&&y<782){setGraphSendLevelFromPointer(x,sx);s.draggingMixerSendLevel=true;return;}
        if(y>=780&&y<840){
            auto c=selectedGraphControls(index);
            if(x<sx+64)c.muted=!c.muted;else c.solo=!c.solo;
            setSelectedGraphControls(index,c);commitHistory();return;
        }
        if(y>=580&&y<630){
            auto c=selectedGraphControls(index);c.pan=std::clamp((x-(sx+18))/96.0f*2.0f-1.0f,-1.0f,1.0f);
            setSelectedGraphControls(index,c);s.draggingMixerPan=true;return;
        }
        if(y>=280&&y<=550){
            auto c=selectedGraphControls(index);c.gain=std::clamp((540.0f-y)/130.0f,0.0f,2.0f);
            setSelectedGraphControls(index,c);s.draggingMixerGain=true;return;
        }
        return;
    }
    if(y>=642&&y<672&&strip<11){cycleMixerOutput(1);return;}
    if(y>=676&&y<708&&strip<11){toggleMixerSend();return;}
    if(y>=780&&y<840&&strip<11){
        if(x<sx+64)s.mixer.toggle_mute(static_cast<std::size_t>(strip));
        else s.mixer.toggle_solo(static_cast<std::size_t>(strip));
        commitHistory();return;
    }
    if(y>=580&&y<630&&strip<11){
        const float pan=std::clamp((x-(sx+18))/96.0f*2.0f-1.0f,-1.0f,1.0f);
        s.mixer.set_pan(static_cast<std::size_t>(strip),pan);s.draggingMixerPan=true;return;
    }
    if(y>=280&&y<=550){s.draggingMixerGain=true;const float gain=std::clamp((540.0f-y)/130.0f,0.0f,2.0f);if(strip==11)s.mixer.set_master_gain(gain);else s.mixer.set_gain(static_cast<std::size_t>(strip),gain);return;}
    return;
}if(s.page==PLAYLIST&&y>=146&&y<182){if(x>=1300&&x<1420)playlistTool=TOOL_SELECT;else if(x>=1424&&x<1544)playlistTool=TOOL_DRAW;else if(x>=1548&&x<1668)playlistTool=TOOL_SLICE;else if(x>=1672&&x<1792)playlistTool=TOOL_MUTE;return;}int xs[]={20,178,376,554,672},ws[]={150,190,170,110,130};for(int i=0;i<5;++i)if(x>=xs[i]&&x<xs[i]+ws[i]&&y>=88&&y<130){switchPage(i);return;}if(s.page==PLAYLIST&&x>=28&&x<168&&y>=218&&y<218+6*118){s.synthEditorTrack=(y-218)/118;s.synthPresetSelection=presetIndexForSynth(s.trackInstruments[static_cast<std::size_t>(s.synthEditorTrack)]);s.synthEditorOpen=true;return;}if(s.page==PLAYLIST&&y>=218&&y<926&&x>=190&&x<1890){s.focus=std::clamp((y-218)/118,0,5);const int bar=std::clamp((x-190)/100,0,15);s.step=bar;const SDL_Keymod mod=SDL_GetModState();if(mod&KMOD_CTRL){s.playlistMarqueeSelecting=true;s.playlistMarqueeAdditive=(mod&KMOD_SHIFT)!=0;s.playlistMarqueeStartBar=s.playlistMarqueeEndBar=bar;s.playlistMarqueeStartTrack=s.playlistMarqueeEndTrack=s.focus;return;}if(mod&KMOD_SHIFT){s.playlist.toggle_selection_at(static_cast<std::uint16_t>(bar),static_cast<std::uint8_t>(s.focus));return;}if(playlistTool==TOOL_SLICE){if(s.playlist.select_at(static_cast<std::uint16_t>(bar),static_cast<std::uint8_t>(s.focus))&&s.playlist.slice_selected_at(static_cast<std::uint16_t>(bar))){statusMessage="CLIPS SLICED";commitHistory();}else statusMessage="SLICE INSIDE A CLIP";return;}if(playlistTool==TOOL_MUTE){if(s.playlist.select_at(static_cast<std::uint16_t>(bar),static_cast<std::uint8_t>(s.focus))&&s.playlist.toggle_mute_selected()){statusMessage="CLIP MUTE STATE CHANGED";commitHistory();}return;}const bool alreadySelected=s.playlist.selected_at(static_cast<std::uint16_t>(bar),static_cast<std::uint8_t>(s.focus));const bool hit=alreadySelected||s.playlist.select_at(static_cast<std::uint16_t>(bar),static_cast<std::uint8_t>(s.focus));if(!hit)s.playlist.create(static_cast<std::uint16_t>(bar),static_cast<std::uint8_t>(s.focus),2,0);const auto* clip=s.playlist.selected();s.trimmingClipLeft=hit&&clip&&clip->kind==0&&x<=190+static_cast<int>(clip->start)*100+12;s.resizingClip=hit&&clip&&!s.trimmingClipLeft&&x>=190+(static_cast<int>(clip->start+clip->length)*100)-12;s.draggingClip=!s.resizingClip&&!s.trimmingClipLeft&&s.playlist.selected()!=nullptr;s.dragBar=bar;s.dragTrack=s.focus;}else if(s.page==RACK&&y>=210&&y<962){s.focus=std::clamp((y-210)/94,0,7);if(x>=330){s.step=std::clamp((x-330)/88,0,15);s.paintRow=s.focus;s.paintValue=!s.channelSteps[s.focus][s.step];s.channelSteps[s.focus][s.step]=s.paintValue;s.paintingSteps=true;}}else if(s.page==PIANO&&x>=190&&y>=220&&y<868){}else if(s.page==MIXER&&y>=215&&y<945&&x>=42)s.focus=std::clamp((x-42)/151,0,11);else if(s.page==BROWSER&&y>=210&&y<866)s.focus=std::clamp((y-210)/82,0,7);}
}
int main(){setvbuf(stdout,nullptr,_IONBF,0);if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS|SDL_INIT_JOYSTICK)!=0){std::printf("SDL init failed: %s\n",SDL_GetError());return 1;}window=SDL_CreateWindow("NEXUS AUDIO",SDL_WINDOWPOS_UNDEFINED,SDL_WINDOWPOS_UNDEFINED,W,H,0);if(!window){std::printf("SDL window failed: %s\n",SDL_GetError());SDL_Quit();return 2;}windowSurface=SDL_GetWindowSurface(window);renderer=windowSurface?SDL_CreateSoftwareRenderer(windowSurface):nullptr;if(!renderer){std::printf("SDL software renderer failed: %s\n",SDL_GetError());SDL_DestroyWindow(window);SDL_Quit();return 3;}SDL_RaiseWindow(window);SDL_SetWindowInputFocus(window);SDL_StartTextInput();SDL_ShowCursor(SDL_ENABLE);SDL_PumpEvents();SDL_GetMouseState(&mouseX,&mouseY);mousePositionKnown=true;if(SDL_NumJoysticks()>0)pad=SDL_JoystickOpen(0);browserInit();loadUiLayout();switchPage(static_cast<int>(s.page));history.push(captureEditor());nexus::ProjectData startupData{};if(nexus::ProjectStore::load(projectPath,startupData))loadProject();else recoverAutosave();bool running=true;Uint32 last=0;Uint32 lastAutosave=SDL_GetTicks();while(running){SDL_Event e;while(SDL_PollEvent(&e)){if(e.type==SDL_QUIT)running=false;if(e.type==SDL_MOUSEMOTION){mouseX=e.motion.x;mouseY=e.motion.y;mousePositionKnown=true;if(workspaceWindowGesture){uiWindows.updatePointer(mouseX,mouseY);continue;}if((e.motion.state&SDL_BUTTON_LMASK)&&workspaceContentGesture){const auto& b=uiWindows.get(static_cast<nexus::UiWindowLayout::Window>(s.page)).bounds;const float sx=static_cast<float>(b.width)/1880.0f,sy=static_cast<float>(b.height)/900.0f;e.motion.x=static_cast<int>(std::lround((e.motion.x-(b.x-20*sx))/sx));e.motion.y=static_cast<int>(std::lround((e.motion.y-(b.y-145*sy))/sy));}}if(e.type==SDL_MOUSEBUTTONDOWN){mouseX=e.button.x;mouseY=e.button.y;mousePositionKnown=true;workspaceContentGesture=false;const int hitWindow=uiWindows.topmostAt(e.button.x,e.button.y);if(hitWindow>=0)s.page=static_cast<Page>(hitWindow);const auto& b=uiWindows.get(static_cast<nexus::UiWindowLayout::Window>(s.page)).bounds;const bool inside=e.button.x>=b.x&&e.button.x<b.x+b.width&&e.button.y>=b.y&&e.button.y<b.y+b.height;if(e.button.button==SDL_BUTTON_LEFT&&inside){workspaceWindowGesture=uiWindows.beginPointer(e.button.x,e.button.y);if(workspaceWindowGesture)continue;}workspaceContentGesture=inside;if(inside){const float sx=static_cast<float>(b.width)/1880.0f,sy=static_cast<float>(b.height)/900.0f;e.button.x=static_cast<int>(std::lround((e.button.x-(b.x-20*sx))/sx));e.button.y=static_cast<int>(std::lround((e.button.y-(b.y-145*sy))/sy));}}if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.y>=145&&!workspaceContentGesture)continue;if(e.type==SDL_MOUSEWHEEL){const int wheelWindow=uiWindows.topmostAt(mouseX,mouseY);if(wheelWindow>=0)s.page=static_cast<Page>(wheelWindow);const auto& wheelBounds=uiWindows.get(static_cast<nexus::UiWindowLayout::Window>(s.page)).bounds;const float wheelScaleX=static_cast<float>(wheelBounds.width)/1880.0f,wheelScaleY=static_cast<float>(wheelBounds.height)/900.0f;const int wheelX=static_cast<int>(std::lround((mouseX-(wheelBounds.x-20*wheelScaleX))/wheelScaleX)),wheelY=static_cast<int>(std::lround((mouseY-(wheelBounds.y-145*wheelScaleY))/wheelScaleY));if(s.page==BROWSER&&wheelX>=492&&wheelX<1358&&wheelY>=292&&wheelY<932){browserMoveSelection(-e.wheel.y*3);}else if(s.page==PIANO&&wheelX>=PIANO_X&&wheelX<PIANO_X+PIANO_VISIBLE_STEPS*s.pianoCellWidth&&wheelY>=PIANO_Y&&wheelY<PIANO_Y+12*PIANO_ROW_H){const SDL_Keymod mod=SDL_GetModState();const int wheel=e.wheel.y!=0?e.wheel.y:e.wheel.x;if(wheel!=0){if(mod&KMOD_CTRL)s.pianoCellWidth=std::clamp(s.pianoCellWidth+(wheel>0?6:-6),50,106);else if(mod&KMOD_SHIFT)s.pianoScrollStep=std::clamp(s.pianoScrollStep-wheel*2,0,240);else s.pianoTopPitch=std::clamp(s.pianoTopPitch+wheel,11,127);}}}if(e.type==SDL_MOUSEBUTTONDOWN){if(e.button.button==SDL_BUTTON_RIGHT&&s.page==PLAYLIST&&e.button.x>=190&&e.button.x<1890&&e.button.y>=218&&e.button.y<926){const int bar=std::clamp((e.button.x-190)/100,0,15),track=std::clamp((e.button.y-218)/118,0,5);s.step=bar;if(!s.playlist.selected_at(static_cast<std::uint16_t>(bar),static_cast<std::uint8_t>(track)))s.playlist.select_at(static_cast<std::uint16_t>(bar),static_cast<std::uint8_t>(track));openContextMenu(e.button.x,e.button.y);}else if(s.page==PIANO&&(e.button.button==SDL_BUTTON_LEFT||e.button.button==SDL_BUTTON_RIGHT)&&e.button.x>=PIANO_X&&e.button.x<PIANO_X+16*s.pianoCellWidth&&e.button.y>=PIANO_Y&&e.button.y<PIANO_Y+12*PIANO_ROW_H)piano_mouse_down(e.button.x,e.button.y,e.button.button);else if(s.page==PIANO&&e.button.button==SDL_BUTTON_LEFT&&e.button.y>=920&&e.button.y<1020)piano_velocity_mouse_down(e.button.x,e.button.y);else if(e.button.button==SDL_BUTTON_LEFT)click(e.button.x,e.button.y);}if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT){workspaceContentGesture=false;if(workspaceWindowGesture){uiWindows.endPointer();workspaceWindowGesture=false;if(saveUiLayout())statusMessage="WORKSPACE LAYOUT SAVED";continue;}s.draggingClip=false;s.resizingClip=false;s.trimmingClipLeft=false;s.paintingSteps=false;s.draggingMixerGain=false;s.draggingMixerPan=false;s.draggingMixerSendLevel=false;s.draggingPluginParameter=-1;s.draggingPluginMix=false;s.draggingSynthParameter=-1;s.draggingNote=false;s.resizingNote=false;s.draggingVelocity=false;if(s.playlistMarqueeSelecting){const int first=std::min(s.playlistMarqueeStartBar,s.playlistMarqueeEndBar),last=std::max(s.playlistMarqueeStartBar,s.playlistMarqueeEndBar);s.playlist.select_rectangle(static_cast<std::uint16_t>(first),static_cast<std::uint16_t>(last+1),static_cast<std::uint8_t>(s.playlistMarqueeStartTrack),static_cast<std::uint8_t>(s.playlistMarqueeEndTrack),s.playlistMarqueeAdditive);}s.playlistMarqueeSelecting=false;piano_mouse_up();commitHistory();}if(e.type==SDL_MOUSEMOTION&&(e.motion.state&SDL_BUTTON_LMASK)&&s.synthEditorOpen&&s.draggingSynthParameter>=0&&s.draggingSynthParameter<18)setSynthParameterFromPointer(s.draggingSynthParameter,e.motion.x);
if(e.type==SDL_MOUSEMOTION&&(e.motion.state&SDL_BUTTON_LMASK)&&s.page==MIXER&&s.pluginEditorOpen&&(s.draggingPluginParameter>=0||s.draggingPluginMix)){
    auto& slot=s.trackPlugins[static_cast<std::size_t>(s.pluginPickerTrack)][static_cast<std::size_t>(s.pluginPickerSlot)];
    const auto* descriptor=nexus::find_builtin_plugin(slot.id);
    if(descriptor&&s.draggingPluginParameter>=0&&s.draggingPluginParameter<4){
        const auto& parameter=descriptor->parameters[static_cast<std::size_t>(s.draggingPluginParameter)];
        slot.parameters[static_cast<std::size_t>(s.draggingPluginParameter)]=parameter.minimum+(parameter.maximum-parameter.minimum)*std::clamp((e.motion.x-650)/520.0f,0.0f,1.0f);
    }else if(s.draggingPluginMix)slot.mix=std::clamp((e.motion.x-650)/520.0f,0.0f,1.0f);
}
if(e.type==SDL_MOUSEMOTION&&(e.motion.state&SDL_BUTTON_LMASK)&&s.page==MIXER&&(s.draggingMixerGain||s.draggingMixerPan)){
    const int strip=s.mixerDragStrip;
    const int sx=42+strip*151;
    if(s.draggingMixerGain){
        const float gain=std::clamp((540.0f-e.motion.y)/130.0f,0.0f,2.0f);
        if(s.mixerBank==0){if(strip==11)s.mixer.set_master_gain(gain);else s.mixer.set_gain(static_cast<std::size_t>(strip),gain);}
        else if(strip<11){auto c=selectedGraphControls(s.focus);c.gain=gain;setSelectedGraphControls(s.focus,c);}
    }else if(s.draggingMixerPan&&strip<11){
        const float pan=std::clamp((e.motion.x-(sx+18))/96.0f*2.0f-1.0f,-1.0f,1.0f);
        if(s.mixerBank==0)s.mixer.set_pan(static_cast<std::size_t>(s.focus),pan);
        else{auto c=selectedGraphControls(s.focus);c.pan=pan;setSelectedGraphControls(s.focus,c);}
    }else if(s.draggingMixerSendLevel&&s.mixerBank>0&&strip<11){setGraphSendLevelFromPointer(e.motion.x,sx);}
}if(e.type==SDL_MOUSEMOTION&&(e.motion.state&SDL_BUTTON_LMASK)&&s.page==PIANO&&(s.draggingNote||s.resizingNote||s.draggingVelocity||s.marqueeSelecting))piano_mouse_motion(e.motion.x,e.motion.y);if(e.type==SDL_MOUSEMOTION&&(e.motion.state&SDL_BUTTON_LMASK)&&s.page==RACK&&s.paintingSteps&&e.motion.y>=210&&e.motion.y<962&&e.motion.x>=330){int row=std::clamp((e.motion.y-210)/94,0,7);int step=std::clamp((e.motion.x-330)/88,0,15);if(row==s.paintRow)s.channelSteps[row][step]=s.paintValue;}if(e.type==SDL_MOUSEMOTION&&(e.motion.state&SDL_BUTTON_LMASK)&&s.page==PLAYLIST&&s.playlistMarqueeSelecting&&e.motion.x>=190&&e.motion.y>=218&&e.motion.y<926){s.playlistMarqueeEndBar=std::clamp((e.motion.x-190)/100,0,15);s.playlistMarqueeEndTrack=std::clamp((e.motion.y-218)/118,0,5);}if(e.type==SDL_MOUSEMOTION&&(e.motion.state&SDL_BUTTON_LMASK)&&s.page==PLAYLIST&&!s.playlistMarqueeSelecting&&e.motion.x>=190){int bar=std::clamp((e.motion.x-190)/100,0,15);if(s.trimmingClipLeft){const auto framesPerBar=static_cast<std::uint32_t>(240ull*48000ull/std::max(20,s.bpm));s.playlist.trim_selected_left(bar-s.dragBar,framesPerBar);s.dragBar=bar;}else if(s.resizingClip){s.playlist.resize_selected(bar-s.dragBar);s.dragBar=bar;}else if(s.draggingClip&&e.motion.y>=218&&e.motion.y<926){int track=std::clamp((e.motion.y-218)/118,0,5);s.playlist.move_selected(bar-s.dragBar,track-s.dragTrack);s.dragBar=bar;s.dragTrack=track;s.focus=track;}}if(e.type==SDL_KEYDOWN&&s.synthEditorOpen){
    if(e.key.keysym.sym==SDLK_ESCAPE){s.synthEditorOpen=false;continue;}
    if(e.key.keysym.sym==SDLK_LEFT){s.synthPresetSelection=(s.synthPresetSelection+static_cast<int>(nexus::kSynthPresets.size())-1)%static_cast<int>(nexus::kSynthPresets.size());applySynthPreset(static_cast<std::size_t>(s.synthPresetSelection));continue;}
    if(e.key.keysym.sym==SDLK_RIGHT){s.synthPresetSelection=(s.synthPresetSelection+1)%static_cast<int>(nexus::kSynthPresets.size());applySynthPreset(static_cast<std::size_t>(s.synthPresetSelection));continue;}
}
if(e.type==SDL_KEYDOWN&&s.page==MIXER&&s.pluginPickerOpen){
    bool handled=true;
    switch(e.key.keysym.sym){
        case SDLK_ESCAPE:s.pluginPickerOpen=false;break;
        case SDLK_RETURN:selectBuiltinPlugin(static_cast<std::size_t>(s.pluginPickerSelection));break;
        case SDLK_LEFT:s.pluginPickerSelection=std::max(0,s.pluginPickerSelection-1);break;
        case SDLK_RIGHT:s.pluginPickerSelection=std::min(49,s.pluginPickerSelection+1);break;
        case SDLK_UP:s.pluginPickerSelection=std::max(0,s.pluginPickerSelection-10);break;
        case SDLK_DOWN:s.pluginPickerSelection=std::min(49,s.pluginPickerSelection+10);break;
        default:handled=false;break;
    }
    if(handled)continue;
}
if(e.type==SDL_KEYDOWN)switch(e.key.keysym.sym){case SDLK_z:if(e.key.keysym.mod&KMOD_CTRL){if(e.key.keysym.mod&KMOD_SHIFT)redoEdit();else undoEdit();}break;case SDLK_y:if(e.key.keysym.mod&KMOD_CTRL)redoEdit();break;case SDLK_s:if(e.key.keysym.mod&KMOD_CTRL)saveProject();break;case SDLK_o:if(e.key.keysym.mod&KMOD_CTRL){if(e.key.keysym.mod&KMOD_SHIFT)recoverAutosave();else loadProject();}break;case SDLK_ESCAPE:if(s.page==BROWSER){browserParent();break;}if(contextMenuOpen){contextMenuOpen=false;break;}s.draggingClip=false;s.resizingClip=false;s.paintingSteps=false;s.draggingNote=false;s.resizingNote=false;s.draggingVelocity=false;s.marqueeSelecting=false;break;case SDLK_F5:switchPage(PLAYLIST);statusMessage="PLAYLIST";break;case SDLK_F6:switchPage(RACK);statusMessage="CHANNEL RACK";break;case SDLK_F7:switchPage(PIANO);statusMessage="PIANO ROLL";break;case SDLK_F8:switchPage(BROWSER);statusMessage="BROWSER";break;case SDLK_F9:switchPage(MIXER);statusMessage="MIXER";break;case SDLK_F10:toggleAudioOutProbe();break;case SDLK_SPACE:if(s.page==BROWSER)browserOpenSelected();else s.playing=!s.playing;break;
case SDLK_i:if(s.page==BROWSER)browserImportSelected();break;case SDLK_t:if(s.page==PLAYLIST)cycleTrackSynth(std::clamp(s.focus,0,5),(e.key.keysym.mod&KMOD_SHIFT)?-1:1);break;case SDLK_LEFT:if(s.page==BROWSER)browserParent();else if(s.page==MIXER){if(s.mixerBank>0){auto c=selectedGraphControls(s.focus);if(e.key.keysym.mod&KMOD_SHIFT)c.pan=std::max(-1.0f,c.pan-0.05f);else c.gain=std::max(0.0f,c.gain-0.05f);setSelectedGraphControls(s.focus,c);}else if(s.focus==11)s.mixer.set_master_gain(std::max(0.0f,s.mixer.master_gain()-0.05f));else if(e.key.keysym.mod&KMOD_SHIFT){const auto c=s.mixer.channel(static_cast<std::size_t>(s.focus));s.mixer.set_pan(static_cast<std::size_t>(s.focus),std::max(-1.0f,c.pan-0.05f));}else{const auto c=s.mixer.channel(static_cast<std::size_t>(s.focus));s.mixer.set_gain(static_cast<std::size_t>(s.focus),std::max(0.0f,c.gain-0.05f));}}else if(s.page==PLAYLIST){if(e.key.keysym.mod&KMOD_SHIFT)s.playlist.resize_selected(-1);else s.playlist.move_selected(-1,0);}else if(s.page==PIANO){if(s.piano.selected()){if(e.key.keysym.mod&KMOD_SHIFT)s.piano.resize_selected(-1);else s.piano.move_selected(-1,0);}else s.step=std::max(0,s.step-1);}else s.step=(s.step+15)%16;break;case SDLK_RIGHT:if(s.page==BROWSER)browserOpenSelected();else if(s.page==MIXER){if(s.mixerBank>0){auto c=selectedGraphControls(s.focus);if(e.key.keysym.mod&KMOD_SHIFT)c.pan=std::min(1.0f,c.pan+0.05f);else c.gain=std::min(2.0f,c.gain+0.05f);setSelectedGraphControls(s.focus,c);}else if(s.focus==11)s.mixer.set_master_gain(std::min(2.0f,s.mixer.master_gain()+0.05f));else if(e.key.keysym.mod&KMOD_SHIFT){const auto c=s.mixer.channel(static_cast<std::size_t>(s.focus));s.mixer.set_pan(static_cast<std::size_t>(s.focus),std::min(1.0f,c.pan+0.05f));}else{const auto c=s.mixer.channel(static_cast<std::size_t>(s.focus));s.mixer.set_gain(static_cast<std::size_t>(s.focus),std::min(2.0f,c.gain+0.05f));}}else if(s.page==PLAYLIST){if(e.key.keysym.mod&KMOD_SHIFT)s.playlist.resize_selected(1);else s.playlist.move_selected(1,0);}else if(s.page==PIANO){if(s.piano.selected()){if(e.key.keysym.mod&KMOD_SHIFT)s.piano.resize_selected(1);else s.piano.move_selected(1,0);}else s.step=std::min(255,s.step+1);}else s.step=(s.step+1)%16;break;case SDLK_RETURN:if(s.page==BROWSER)browserActivate();else activate();break;case SDLK_c:if(e.key.keysym.mod&KMOD_CTRL)copySelection();else if(s.page==PLAYLIST)playlistTool=TOOL_SLICE;break;case SDLK_m:if(s.page==PLAYLIST)playlistTool=TOOL_MUTE;break;case SDLK_r:if(s.page==MIXER){if(s.mixerBank==0)cycleMixerOutput(1);else cycleGraphOutput(1);}break;case SDLK_g:if(s.page==MIXER){if(s.mixerBank==0)toggleMixerSend();else toggleGraphSend();}break;case SDLK_h:if(s.page==MIXER&&s.mixerBank>0)cycleGraphSendDestination(1);break;case SDLK_LEFTBRACKET:if(s.page==MIXER&&s.mixerBank>0)cycleGraphSendSlot(-1);break;case SDLK_RIGHTBRACKET:if(s.page==MIXER&&s.mixerBank>0)cycleGraphSendSlot(1);break;case SDLK_COMMA:if(s.page==MIXER&&s.mixerBank>0){adjustGraphSendLevel(-0.05f);commitHistory();}break;case SDLK_PERIOD:if(s.page==MIXER&&s.mixerBank>0){adjustGraphSendLevel(0.05f);commitHistory();}break;case SDLK_p:if(s.page==PLAYLIST)playlistTool=TOOL_DRAW;break;case SDLK_e:if(s.page==PLAYLIST)playlistTool=TOOL_SELECT;else if(s.page==MIXER&&s.mixerBank==0&&s.focus>=0&&s.focus<6){s.pluginPickerTrack=s.focus;s.pluginPickerSelection=0;s.pluginEditorOpen=s.trackPlugins[static_cast<std::size_t>(s.focus)][static_cast<std::size_t>(s.pluginPickerSlot)].enabled;s.pluginPickerOpen=!s.pluginEditorOpen;}break;case SDLK_v:if(e.key.keysym.mod&KMOD_CTRL)pasteSelection();break;case SDLK_a:if(e.key.keysym.mod&KMOD_CTRL){if(s.page==PIANO)s.piano.select_all();else if(s.page==PLAYLIST)s.playlist.select_all();}break;case SDLK_DELETE:if(s.page==PLAYLIST)s.playlist.erase_selected();else if(s.page==PIANO)s.piano.erase_selected();break;case SDLK_BACKSPACE:if(s.page==BROWSER)browserParent();else if(s.page==PLAYLIST)s.playlist.erase_selected();else if(s.page==PIANO)s.piano.erase_selected();break;case SDLK_n:if((e.key.keysym.mod&KMOD_CTRL)&&s.page==PLAYLIST)s.playlist.create(0,static_cast<std::uint8_t>(std::clamp(s.focus,0,5)),2,0);break;case SDLK_d:if((e.key.keysym.mod&KMOD_CTRL)){if(s.page==PLAYLIST)s.playlist.duplicate_selected();else if(s.page==PIANO)s.piano.duplicate_selected();}break;case SDLK_b:if((e.key.keysym.mod&KMOD_CTRL)&&s.page==PLAYLIST)s.playlist.duplicate_selected();break;case SDLK_UP:if(s.page==BROWSER)browserMoveSelection(-1);else if(s.page==PLAYLIST)s.playlist.move_selected(0,-1);else if(s.page==PIANO&&s.piano.selected())s.piano.transpose_selected((e.key.keysym.mod&KMOD_CTRL)?12:1);else if(s.page==MIXER&&s.mixerBank>0){s.focus=std::max(0,s.focus-1);s.mixerBankPage=s.focus/11;}else s.focus=std::max(0,s.focus-1);break;case SDLK_DOWN:if(s.page==BROWSER)browserMoveSelection(1);else if(s.page==PLAYLIST)s.playlist.move_selected(0,1);else if(s.page==PIANO&&s.piano.selected())s.piano.transpose_selected((e.key.keysym.mod&KMOD_CTRL)?-12:-1);else if(s.page==MIXER&&s.mixerBank>0){s.focus=std::min(s.mixerBank==1?31:15,s.focus+1);s.mixerBankPage=s.focus/11;}else s.focus=std::min((s.page==PIANO||s.page==MIXER)?11:7,s.focus+1);break;case SDLK_PAGEUP:if(s.page==BROWSER)browserMoveSelection(-16);else if(s.page==PIANO)s.pianoScrollStep=std::max(0,s.pianoScrollStep-16);break;case SDLK_PAGEDOWN:if(s.page==BROWSER)browserMoveSelection(16);else if(s.page==PIANO)s.pianoScrollStep=std::min(240,s.pianoScrollStep+16);break;case SDLK_MINUS:s.bpm=std::max(40,s.bpm-1);break;case SDLK_EQUALS:s.bpm=std::min(300,s.bpm+1);break;default:break;}if(e.key.keysym.sym==SDLK_LEFT||e.key.keysym.sym==SDLK_RIGHT||e.key.keysym.sym==SDLK_UP||e.key.keysym.sym==SDLK_DOWN||e.key.keysym.sym==SDLK_RETURN||e.key.keysym.sym==SDLK_DELETE||e.key.keysym.sym==SDLK_BACKSPACE||e.key.keysym.sym==SDLK_n||e.key.keysym.sym==SDLK_d||e.key.keysym.sym==SDLK_b||e.key.keysym.sym==SDLK_MINUS||e.key.keysym.sym==SDLK_EQUALS)commitHistory();}SDL_PumpEvents();int polledMouseX=mouseX,polledMouseY=mouseY;SDL_GetMouseState(&polledMouseX,&polledMouseY);if(polledMouseX!=mouseX||polledMouseY!=mouseY){mouseX=polledMouseX;mouseY=polledMouseY;mousePositionKnown=true;}publishPlaybackSnapshot();const Uint32 autosaveNow=SDL_GetTicks();if(autosaveNow-lastAutosave>=60000){saveProjectTo("/data/nexus_audio/autosave.nxa","AUTOSAVE SAVED");lastAutosave=autosaveNow;}if(pad&&SDL_GetTicks()-last>160){Uint32 now=SDL_GetTicks();if(s.synthEditorOpen){
    if(SDL_JoystickGetButton(pad,PAD_LEFT)){s.synthPresetSelection=(s.synthPresetSelection+static_cast<int>(nexus::kSynthPresets.size())-1)%static_cast<int>(nexus::kSynthPresets.size());applySynthPreset(static_cast<std::size_t>(s.synthPresetSelection));}
    else if(SDL_JoystickGetButton(pad,PAD_RIGHT)){s.synthPresetSelection=(s.synthPresetSelection+1)%static_cast<int>(nexus::kSynthPresets.size());applySynthPreset(static_cast<std::size_t>(s.synthPresetSelection));}
    else if(SDL_JoystickGetButton(pad,PAD_CIRCLE))s.synthEditorOpen=false;
    last=now;
}else if(s.page==MIXER&&s.pluginPickerOpen){
    if(SDL_JoystickGetButton(pad,PAD_UP))s.pluginPickerSelection=std::max(0,s.pluginPickerSelection-10);
    else if(SDL_JoystickGetButton(pad,PAD_DOWN))s.pluginPickerSelection=std::min(49,s.pluginPickerSelection+10);
    else if(SDL_JoystickGetButton(pad,PAD_LEFT))s.pluginPickerSelection=std::max(0,s.pluginPickerSelection-1);
    else if(SDL_JoystickGetButton(pad,PAD_RIGHT))s.pluginPickerSelection=std::min(49,s.pluginPickerSelection+1);
    else if(SDL_JoystickGetButton(pad,PAD_CROSS))selectBuiltinPlugin(static_cast<std::size_t>(s.pluginPickerSelection));
    else if(SDL_JoystickGetButton(pad,PAD_CIRCLE))s.pluginPickerOpen=false;
    last=now;
}else if(s.page==BROWSER){if(SDL_JoystickGetButton(pad,PAD_UP))browserMoveSelection(-1);else if(SDL_JoystickGetButton(pad,PAD_DOWN))browserMoveSelection(1);else if(SDL_JoystickGetButton(pad,PAD_LEFT)||SDL_JoystickGetButton(pad,PAD_CIRCLE))browserParent();else if(SDL_JoystickGetButton(pad,PAD_RIGHT)||SDL_JoystickGetButton(pad,PAD_CROSS))browserActivate();else if(SDL_JoystickGetButton(pad,PAD_TRIANGLE))browserOpenSelected();last=now;}else if(SDL_JoystickGetButton(pad,PAD_OPTIONS)&&SDL_JoystickGetButton(pad,PAD_CROSS)){saveProject();last=now;}else if(SDL_JoystickGetButton(pad,PAD_OPTIONS)&&SDL_JoystickGetButton(pad,PAD_CIRCLE)){loadProject();last=now;}else if(SDL_JoystickGetButton(pad,PAD_OPTIONS)&&SDL_JoystickGetButton(pad,PAD_L1)&&s.page==MIXER){s.mixerBank=(s.mixerBank+2)%3;s.mixerBankPage=0;s.focus=0;last=now;}else if(SDL_JoystickGetButton(pad,PAD_OPTIONS)&&SDL_JoystickGetButton(pad,PAD_R1)&&s.page==MIXER){s.mixerBank=(s.mixerBank+1)%3;s.mixerBankPage=0;s.focus=0;last=now;}else if(SDL_JoystickGetButton(pad,PAD_L1)){switchPage((s.page+4)%5);last=now;}else if(SDL_JoystickGetButton(pad,PAD_R1)){switchPage((s.page+1)%5);last=now;}else if(SDL_JoystickGetButton(pad,PAD_OPTIONS)&&SDL_JoystickGetButton(pad,PAD_TRIANGLE)){copySelection();last=now;}else if(SDL_JoystickGetButton(pad,PAD_L2)&&SDL_JoystickGetButton(pad,PAD_TRIANGLE)){pasteSelection();last=now;}else if(SDL_JoystickGetButton(pad,PAD_OPTIONS)&&SDL_JoystickGetButton(pad,PAD_SQUARE)){if(s.page==PLAYLIST)s.playlist.select_all();else if(s.page==PIANO)s.piano.select_all();commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_L2)&&SDL_JoystickGetButton(pad,PAD_CROSS)){if(s.page==PLAYLIST)s.playlist.erase_selected();else if(s.page==PIANO)s.piano.erase_selected();commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_R2)&&SDL_JoystickGetButton(pad,PAD_CROSS)){if(s.page==PLAYLIST)s.playlist.duplicate_selected();else if(s.page==PIANO)s.piano.duplicate_selected();commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_L2)&&SDL_JoystickGetButton(pad,PAD_UP)){if(s.page==PLAYLIST)s.playlist.resize_selected(-1);else if(s.page==PIANO)s.piano.resize_selected(-1);commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_R2)&&SDL_JoystickGetButton(pad,PAD_UP)){if(s.page==PLAYLIST)s.playlist.resize_selected(1);else if(s.page==PIANO)s.piano.resize_selected(1);commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_L2)&&SDL_JoystickGetButton(pad,PAD_SQUARE)){if(s.page==PLAYLIST&&s.playlist.toggle_mute_selected()){statusMessage="CLIP MUTE STATE CHANGED";commitHistory();}else if(s.page==MIXER){if(s.mixerBank==0)toggleMixerSend();else toggleGraphSend();}last=now;}else if(SDL_JoystickGetButton(pad,PAD_R2)&&SDL_JoystickGetButton(pad,PAD_SQUARE)&&s.page==MIXER&&s.mixerBank>0){cycleGraphSendDestination(1);last=now;}else if(SDL_JoystickGetButton(pad,PAD_SQUARE)&&s.page==MIXER&&s.focus<11){if(s.mixerBank==0)s.mixer.toggle_mute(static_cast<std::size_t>(s.focus));else{auto c=selectedGraphControls(s.focus);c.muted=!c.muted;setSelectedGraphControls(s.focus,c);}commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_TRIANGLE)&&s.page==MIXER&&s.focus<11){if(s.mixerBank==0)s.mixer.toggle_solo(static_cast<std::size_t>(s.focus));else{auto c=selectedGraphControls(s.focus);c.solo=!c.solo;setSelectedGraphControls(s.focus,c);}commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_SQUARE)){undoEdit();last=now;}else if(SDL_JoystickGetButton(pad,PAD_TRIANGLE)){redoEdit();last=now;}else if(SDL_JoystickGetButton(pad,PAD_CROSS)&&s.page==MIXER){if(s.mixerBank==0)cycleMixerOutput(1);else cycleGraphOutput(1);last=now;}else if(SDL_JoystickGetButton(pad,PAD_CROSS)){activate();commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_CIRCLE)){s.playing=false;last=now;}else if(SDL_JoystickGetButton(pad,PAD_OPTIONS)){s.playing=!s.playing;last=now;}else if(SDL_JoystickGetButton(pad,PAD_L2)&&SDL_JoystickGetButton(pad,PAD_LEFT)&&s.page==MIXER&&s.mixerBank>0){cycleGraphSendSlot(-1);last=now;}else if(SDL_JoystickGetButton(pad,PAD_L2)&&SDL_JoystickGetButton(pad,PAD_RIGHT)&&s.page==MIXER&&s.mixerBank>0){cycleGraphSendSlot(1);last=now;}else if(SDL_JoystickGetButton(pad,PAD_R2)&&SDL_JoystickGetButton(pad,PAD_LEFT)&&s.page==MIXER&&s.mixerBank>0){adjustGraphSendLevel(-0.05f);commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_R2)&&SDL_JoystickGetButton(pad,PAD_RIGHT)&&s.page==MIXER&&s.mixerBank>0){adjustGraphSendLevel(0.05f);commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_L2)&&s.page==MIXER){if(s.mixerBank>0){auto c=selectedGraphControls(s.focus);c.gain=std::max(0.0f,c.gain-0.05f);setSelectedGraphControls(s.focus,c);}else if(s.focus==11)s.mixer.set_master_gain(std::max(0.0f,s.mixer.master_gain()-0.05f));else{const auto c=s.mixer.channel(static_cast<std::size_t>(s.focus));s.mixer.set_gain(static_cast<std::size_t>(s.focus),std::max(0.0f,c.gain-0.05f));}commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_R2)&&s.page==MIXER){if(s.mixerBank>0){auto c=selectedGraphControls(s.focus);c.gain=std::min(2.0f,c.gain+0.05f);setSelectedGraphControls(s.focus,c);}else if(s.focus==11)s.mixer.set_master_gain(std::min(2.0f,s.mixer.master_gain()+0.05f));else{const auto c=s.mixer.channel(static_cast<std::size_t>(s.focus));s.mixer.set_gain(static_cast<std::size_t>(s.focus),std::min(2.0f,c.gain+0.05f));}commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_L2)){if(s.page==PLAYLIST)s.playlist.move_selected(-1,0);else if(s.page==PIANO&&s.piano.selected())s.piano.move_selected(-1,0);else s.step=(s.step+15)%16;commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_R2)){if(s.page==PLAYLIST)s.playlist.move_selected(1,0);else if(s.page==PIANO&&s.piano.selected())s.piano.move_selected(1,0);else s.step=(s.step+1)%16;commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_UP)){if(s.page==PLAYLIST)s.playlist.move_selected(0,-1);else if(s.page==PIANO&&s.piano.selected())s.piano.transpose_selected(1);else if(s.page==MIXER&&s.mixerBank>0){s.focus=std::max(0,s.focus-1);s.mixerBankPage=s.focus/11;}else s.focus=std::max(0,s.focus-1);commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_DOWN)){if(s.page==PLAYLIST)s.playlist.move_selected(0,1);else if(s.page==PIANO&&s.piano.selected())s.piano.transpose_selected(-1);else if(s.page==MIXER&&s.mixerBank>0){s.focus=std::min(s.mixerBank==1?31:15,s.focus+1);s.mixerBankPage=s.focus/11;}else s.focus=std::min(s.page==PIANO?11:(s.page==RACK?7:(s.page==MIXER?11:7)),s.focus+1);commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_LEFT)){if(s.page==PLAYLIST)s.playlist.move_selected(-1,0);else if(s.page==PIANO&&s.piano.selected())s.piano.move_selected(-1,0);else if(s.page==MIXER&&s.focus<11){if(s.mixerBank==0){const auto c=s.mixer.channel(static_cast<std::size_t>(s.focus));s.mixer.set_pan(static_cast<std::size_t>(s.focus),std::max(-1.0f,c.pan-0.05f));}else{auto c=selectedGraphControls(s.focus);c.pan=std::max(-1.0f,c.pan-0.05f);setSelectedGraphControls(s.focus,c);}}else s.step=(s.step+255)%256;commitHistory();last=now;}else if(SDL_JoystickGetButton(pad,PAD_RIGHT)){if(s.page==PLAYLIST)s.playlist.move_selected(1,0);else if(s.page==PIANO&&s.piano.selected())s.piano.move_selected(1,0);else if(s.page==MIXER&&s.focus<11){if(s.mixerBank==0){const auto c=s.mixer.channel(static_cast<std::size_t>(s.focus));s.mixer.set_pan(static_cast<std::size_t>(s.focus),std::min(1.0f,c.pan+0.05f));}else{auto c=selectedGraphControls(s.focus);c.pan=std::min(1.0f,c.pan+0.05f);setSelectedGraphControls(s.focus,c);}}else s.step=(s.step+1)%256;commitHistory();last=now;}}render();SDL_UpdateWindowSurface(window);SDL_Delay(16);}stopAudioOutProbe();if(pad)SDL_JoystickClose(pad);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();return 0;}
