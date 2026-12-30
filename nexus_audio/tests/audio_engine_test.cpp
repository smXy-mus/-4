#include "nexus/audio_engine.hpp"
#include "nexus/audio_output_adapter.hpp"
#include "nexus/audio_output_pipeline.hpp"
#include "nexus/spsc_queue.hpp"

#include <array>
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <new>

namespace {
std::atomic<bool> count_allocations{false};
std::atomic<unsigned int> allocation_count{0};
}

void* operator new(std::size_t size) {
    if (count_allocations.load(std::memory_order_relaxed))
        allocation_count.fetch_add(1, std::memory_order_relaxed);
    if (void* memory = std::malloc(size)) return memory;
    throw std::bad_alloc();
}

void* operator new[](std::size_t size) {
    if (count_allocations.load(std::memory_order_relaxed))
        allocation_count.fetch_add(1, std::memory_order_relaxed);
    if (void* memory = std::malloc(size)) return memory;
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

namespace {

bool near(float actual, float expected) {
    return std::fabs(actual - expected) < 0.0001f;
}

void test_output_adapter_interleaves_and_sanitizes_non_finite_samples() {
    const std::array<float, 4> left{{0.1f, -0.2f,
        std::numeric_limits<float>::quiet_NaN(),
        std::numeric_limits<float>::infinity()}};
    const std::array<float, 4> right{{0.3f, -0.4f,
        -std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::quiet_NaN()}};
    std::array<float, 8> output{};
    assert(nexus::AudioOutputAdapter::interleave_float_stereo(
        left.data(), right.data(), output.data(), left.size()));
    assert(near(output[0], 0.1f) && near(output[1], 0.3f));
    assert(near(output[2], -0.2f) && near(output[3], -0.4f));
    for (std::size_t i = 4; i < output.size(); ++i) assert(near(output[i], 0.0f));

    assert(!nexus::AudioOutputAdapter::interleave_float_stereo(
        left.data(), right.data(), output.data(), 257));
    assert(!nexus::AudioOutputAdapter::interleave_float_stereo(
        nullptr, right.data(), output.data(), 1));
    assert(nexus::AudioOutputAdapter::interleave_float_stereo(
        nullptr, nullptr, nullptr, 0));
}

void test_output_pipeline_renders_interleaved_device_block_without_allocations() {
    nexus::AudioEngine engine;
    nexus::AudioEngine::RoutedWorkspace workspace;
    nexus::AudioOutputPipeline pipeline(engine, workspace);
    nexus::MixerGraphModel graph;
    assert(graph.set_output(nexus::MixerGraphModel::NodeRef::track(0),
                            nexus::MixerGraphModel::NodeRef::master()));
    assert(engine.post_graph_snapshot(graph));

    const std::array<float, 4> input{{0.25f, -0.5f, 0.75f, -1.0f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0] = input.data();
    allocation_count.store(0, std::memory_order_relaxed);
    count_allocations.store(true, std::memory_order_relaxed);
    const bool rendered = pipeline.render(streams, input.size());
    count_allocations.store(false, std::memory_order_relaxed);

    assert(rendered);
    assert(allocation_count.load(std::memory_order_relaxed) == 0);
    assert(pipeline.frames() == input.size());
    assert(pipeline.channels() == 2);
    const float* output = pipeline.data();
    for (std::size_t i = 0; i < input.size(); ++i) {
        assert(near(output[i * 2], input[i]));
        assert(near(output[i * 2 + 1], input[i]));
    }

    assert(!pipeline.render(streams, 257));
    assert(pipeline.frames() == 0);
    assert(!pipeline.render(streams, 0));
    assert(pipeline.frames() == 0);
}

void test_centre_mix() {
    nexus::AudioEngine engine;
    const std::array<float, 4> input{{0.25f, -0.5f, 0.75f, 1.0f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0] = input.data();
    std::array<float, 4> left{};
    std::array<float, 4> right{};

    engine.process(streams, left.data(), right.data(), input.size());
    for (std::size_t i = 0; i < input.size(); ++i) {
        assert(near(left[i], input[i]));
        assert(near(right[i], input[i]));
    }
}

void test_pan_and_gain() {
    nexus::AudioEngine engine;
    nexus::AudioEngine::TrackControls controls;
    controls.gain = 0.5f;
    controls.pan = -1.0f;
    assert(engine.set_track_controls(3, controls));

    const std::array<float, 2> input{{0.8f, -0.4f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[3] = input.data();
    std::array<float, 2> left{};
    std::array<float, 2> right{};
    engine.process(streams, left.data(), right.data(), input.size());

    assert(near(left[0], 0.4f));
    assert(near(left[1], -0.2f));
    assert(near(right[0], 0.0f));
    assert(near(right[1], 0.0f));

    controls.pan = 1.0f;
    assert(engine.set_track_controls(3, controls));
    engine.process(streams, left.data(), right.data(), input.size());
    assert(near(left[0], 0.0f));
    assert(near(right[0], 0.4f));
}

void test_mute_and_solo() {
    nexus::AudioEngine engine;
    const std::array<float, 2> a{{0.2f, 0.2f}};
    const std::array<float, 2> b{{0.3f, 0.3f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0] = a.data();
    streams[1] = b.data();
    std::array<float, 2> left{};
    std::array<float, 2> right{};

    nexus::AudioEngine::TrackControls controls;
    controls.muted = true;
    assert(engine.set_track_controls(0, controls));
    engine.process(streams, left.data(), right.data(), 2);
    assert(near(left[0], 0.3f));

    controls = {};
    controls.solo = true;
    assert(engine.set_track_controls(0, controls));
    engine.process(streams, left.data(), right.data(), 2);
    assert(near(left[0], 0.2f));
    assert(near(right[0], 0.2f));
}

void test_master_gain_and_clamping() {
    nexus::AudioEngine engine;
    engine.set_master_gain(2.0f);
    engine.set_master_gain(std::numeric_limits<float>::quiet_NaN());
    assert(near(engine.master_gain(), 0.0f));

    const std::array<float, 1> input{{0.5f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0] = input.data();
    float left = 9.0f;
    float right = 9.0f;
    engine.process(streams, &left, &right, 1);
    assert(near(left, 0.0f));
    assert(near(right, 0.0f));

    nexus::AudioEngine::TrackControls controls;
    controls.gain = 99.0f;
    controls.pan = -99.0f;
    assert(engine.set_track_controls(0, controls));
    nexus::AudioEngine::TrackControls readback;
    assert(engine.get_track_controls(0, readback));
    assert(near(readback.gain, 4.0f));
    assert(near(readback.pan, -1.0f));
}

void test_invalid_indices_and_null_buffers() {
    nexus::AudioEngine engine;
    nexus::AudioEngine::TrackControls controls;
    assert(!engine.set_track_controls(nexus::AudioEngine::kMaxTracks, controls));
    assert(!engine.get_track_controls(nexus::AudioEngine::kMaxTracks, controls));

    float left = 7.0f;
    float right = 8.0f;
    engine.process(nullptr, &left, &right, 1);
    assert(near(left, 0.0f));
    assert(near(right, 0.0f));

    left = 7.0f;
    engine.process(nullptr, &left, nullptr, 1);
    assert(near(left, 7.0f));

    right = 8.0f;
    engine.process(nullptr, &left, &right, 0);
    assert(near(left, 7.0f));
    assert(near(right, 8.0f));
}

void test_queued_parameter_handoff() {
    nexus::AudioEngine engine;
    nexus::AudioEngine::TrackControls controls;
    controls.gain = 0.25f;
    controls.pan = 1.0f;
    assert(engine.post_track_controls(7, controls));
    assert(engine.post_master_gain(2.0f));

    float left = 1.0f;
    float right = 1.0f;
    engine.process(nullptr, &left, &right, 1);
    assert(near(left, 0.0f));
    assert(near(right, 0.0f));
    assert(near(engine.master_gain(), 2.0f));

    nexus::AudioEngine::TrackControls readback;
    assert(engine.get_track_controls(7, readback));
    assert(near(readback.gain, 0.25f));
    assert(near(readback.pan, 1.0f));

    const std::array<float, 1> input{{0.8f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[7] = input.data();
    engine.process(streams, &left, &right, 1);
    assert(near(left, 0.0f));
    assert(near(right, 0.4f));
    assert(!engine.post_track_controls(nexus::AudioEngine::kMaxTracks, controls));
}

void test_command_budget_is_bounded() {
    nexus::AudioEngine engine;
    for (int i = 0; i < 101; ++i) {
        const float gain = (i % 2 == 0) ? 0.25f : 0.5f;
        assert(engine.post_master_gain(gain));
    }

    float left = 0.0f;
    float right = 0.0f;
    engine.process(nullptr, &left, &right, 1);
    assert(near(engine.master_gain(), 0.5f));

    engine.process(nullptr, &left, &right, 1);
    assert(near(engine.master_gain(), 0.25f));
}

void test_insert_lowpass_and_compressor() {
    nexus::AudioEngine engine;
    nexus::AudioEngine::TrackControls controls{};
    controls.inserts[0].type=nexus::DspChain::Type::lowpass;
    controls.inserts[0].a=0.5f;
    assert(engine.set_track_controls(0,controls));
    const std::array<float,3> impulse{{1.0f,0.0f,0.0f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0]=impulse.data();
    std::array<float,3> left{},right{};
    engine.process(streams,left.data(),right.data(),impulse.size());
    assert(near(left[0],0.5f)&&near(left[1],0.25f)&&near(left[2],0.125f));

    nexus::AudioEngine compressorEngine;
    controls={};
    controls.inserts[0].type=nexus::DspChain::Type::compressor;
    controls.inserts[0].a=0.5f;
    controls.inserts[0].b=4.0f;
    assert(compressorEngine.set_track_controls(0,controls));
    const std::array<float,1> loud{{1.0f}};
    streams[0]=loud.data();
    compressorEngine.process(streams,left.data(),right.data(),1);
    assert(near(left[0],0.625f));
}

void test_insert_saturation_and_delay() {
    nexus::AudioEngine engine;
    nexus::AudioEngine::TrackControls controls{};
    controls.inserts[0].type=nexus::DspChain::Type::saturation;
    controls.inserts[0].a=2.0f;
    assert(engine.set_track_controls(0,controls));
    const std::array<float,1> half{{0.5f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0]=half.data();
    float left=0.0f,right=0.0f;
    engine.process(streams,&left,&right,1);
    assert(near(left,std::tanh(1.0f)/std::tanh(2.0f)));

    nexus::AudioEngine delayEngine;
    controls={};
    controls.inserts[0].type=nexus::DspChain::Type::delay;
    controls.inserts[0].a=0.5f;
    controls.inserts[0].b=0.0f;
    controls.inserts[0].delay_samples=2;
    assert(delayEngine.set_track_controls(0,controls));
    const std::array<float,3> impulse{{1.0f,0.0f,0.0f}};
    streams[0]=impulse.data();
    std::array<float,3> outLeft{},outRight{};
    delayEngine.process(streams,outLeft.data(),outRight.data(),3);
    assert(near(outLeft[0],0.5f)&&near(outLeft[1],0.0f)&&near(outLeft[2],0.5f));
}

void test_dsp_render_has_no_heap_allocations_and_sanitizes_input() {
    nexus::AudioEngine engine;
    nexus::AudioEngine::TrackControls controls{};
    controls.inserts[0].type=nexus::DspChain::Type::saturation;
    controls.inserts[0].a=3.0f;
    controls.inserts[1].type=nexus::DspChain::Type::delay;
    controls.inserts[1].a=0.25f;
    controls.inserts[1].b=0.2f;
    controls.inserts[1].delay_samples=32;
    assert(engine.set_track_controls(0,controls));
    const std::array<float,3> input{{0.5f,std::numeric_limits<float>::quiet_NaN(),0.25f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0]=input.data();
    std::array<float,3> left{},right{};
    allocation_count.store(0,std::memory_order_relaxed);
    count_allocations.store(true,std::memory_order_relaxed);
    engine.process(streams,left.data(),right.data(),input.size());
    count_allocations.store(false,std::memory_order_relaxed);
    assert(allocation_count.load(std::memory_order_relaxed)==0);
    assert(std::isfinite(left[0])&&std::isfinite(left[1])&&std::isfinite(left[2]));
    assert(near(left[1],0.0f));
}

void test_delay_state_crosses_render_chunks() {
    nexus::AudioEngine engine;
    nexus::AudioEngine::TrackControls controls{};
    controls.inserts[0].type=nexus::DspChain::Type::delay;
    controls.inserts[0].a=1.0f;
    controls.inserts[0].b=0.0f;
    controls.inserts[0].delay_samples=1024;
    assert(engine.set_track_controls(0,controls));
    std::array<float,1025> input{};
    std::array<float,1025> left{},right{};
    input[0]=1.0f;
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0]=input.data();
    engine.process(streams,left.data(),right.data(),input.size());
    assert(near(left[0],0.0f));
    assert(near(left[1023],0.0f));
    assert(near(left[1024],1.0f));
}

void test_insert_validation_and_queued_update() {
    nexus::AudioEngine engine;
    nexus::AudioEngine::TrackControls controls{};
    controls.inserts[0].type=nexus::DspChain::Type::delay;
    controls.inserts[0].delay_samples=2048;
    assert(!engine.set_track_controls(0,controls));
    controls.inserts[0].delay_samples=128;
    controls.inserts[1].type=nexus::DspChain::Type::delay;
    assert(!engine.set_track_controls(0,controls));
    controls={};
    controls.inserts[0].type=nexus::DspChain::Type::lowpass;
    controls.inserts[0].a=0.25f;
    assert(engine.post_track_controls(0,controls));
    const std::array<float,1> input{{1.0f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0]=input.data();
    float left=0.0f,right=0.0f;
    engine.process(streams,&left,&right,1);
    assert(near(left,0.25f)&&near(right,0.25f));
}

void test_queued_graph_snapshot_is_adopted_at_block_boundary() {
    nexus::AudioEngine engine;
    nexus::AudioEngine::RoutedWorkspace workspace;
    nexus::MixerGraphModel first;
    const auto track = nexus::MixerGraphModel::NodeRef::track(0);
    const auto bus = nexus::MixerGraphModel::NodeRef::bus(0);
    assert(first.set_output(track, bus));
    assert(first.set_output(bus, nexus::MixerGraphModel::NodeRef::master()));
    nexus::MixerGraphModel::ChannelControls busControls{};
    busControls.gain = 0.5f;
    assert(first.set_bus_controls(0, busControls));
    assert(engine.post_graph_snapshot(first));

    // The producer may continue editing its own graph after publication.
    busControls.gain = 0.75f;
    assert(first.set_bus_controls(0, busControls));

    nexus::MixerGraphModel newest;
    assert(newest.set_output(track, nexus::MixerGraphModel::NodeRef::master()));
    assert(engine.post_graph_snapshot(newest));
    assert(!engine.post_graph_snapshot(first)); // two queued snapshots is the bound

    const std::array<float, 1> input{{0.8f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0] = input.data();
    float left = 0.0f, right = 0.0f;
    // Invalid output must not consume the pending graph snapshot.
    engine.process_routed(streams, nullptr, &right, 1, workspace);
    allocation_count.store(0, std::memory_order_relaxed);
    count_allocations.store(true, std::memory_order_relaxed);
    engine.process_routed(streams, &left, &right, 1, workspace);
    count_allocations.store(false, std::memory_order_relaxed);
    assert(allocation_count.load(std::memory_order_relaxed) == 0);
    assert(near(left, 0.8f) && near(right, 0.8f));

    // With no newer publication, the audio-owned graph remains active.
    left = right = 0.0f;
    engine.process_routed(streams, &left, &right, 1, workspace);
    assert(near(left, 0.8f) && near(right, 0.8f));
}

void test_routed_track_through_bus() {
    nexus::AudioEngine engine;
    nexus::MixerGraphModel graph;
    nexus::AudioEngine::RoutedWorkspace workspace;
    assert(graph.set_output(nexus::MixerGraphModel::NodeRef::track(0),
                            nexus::MixerGraphModel::NodeRef::bus(0)));
    nexus::MixerGraphModel::ChannelControls bus{};
    bus.gain = 0.5f;
    bus.pan = -0.5f;
    assert(graph.set_bus_controls(0, bus));

    const std::array<float, 3> input{{0.8f, -0.4f, 0.2f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0] = input.data();
    std::array<float, 3> left{}, right{};
    engine.process_routed(streams, graph, left.data(), right.data(),
                          input.size(), workspace);
    assert(near(left[0], 0.4f));
    assert(near(right[0], 0.2f));
    assert(near(left[1], -0.2f));
    assert(near(right[1], -0.1f));
}

void test_routed_bus_solo_keeps_its_source_and_silences_unrelated_tracks() {
    nexus::AudioEngine engine;
    nexus::MixerGraphModel graph;
    nexus::AudioEngine::RoutedWorkspace workspace;
    const auto track0 = nexus::MixerGraphModel::NodeRef::track(0);
    const auto track1 = nexus::MixerGraphModel::NodeRef::track(1);
    const auto bus0 = nexus::MixerGraphModel::NodeRef::bus(0);
    assert(graph.set_output(track0, bus0));
    assert(graph.set_output(track1, nexus::MixerGraphModel::NodeRef::master()));
    assert(graph.set_output(bus0, nexus::MixerGraphModel::NodeRef::master()));
    nexus::MixerGraphModel::ChannelControls busControls{};
    busControls.solo = true;
    assert(graph.set_bus_controls(0, busControls));

    const std::array<float, 2> a{{0.2f, 0.2f}};
    const std::array<float, 2> b{{0.3f, 0.3f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0] = a.data();
    streams[1] = b.data();
    std::array<float, 2> left{}, right{};
    engine.process_routed(streams, graph, left.data(), right.data(), 2, workspace);
    assert(near(left[0], 0.2f));
    assert(near(right[0], 0.2f));
}

void test_routed_fx_solo_does_not_leak_other_source_routes() {
    nexus::AudioEngine engine;
    nexus::MixerGraphModel graph;
    nexus::AudioEngine::RoutedWorkspace workspace;
    const auto track0 = nexus::MixerGraphModel::NodeRef::track(0);
    const auto track1 = nexus::MixerGraphModel::NodeRef::track(1);
    const auto bus0 = nexus::MixerGraphModel::NodeRef::bus(0);
    const auto fx0 = nexus::MixerGraphModel::NodeRef::fx(0);
    assert(graph.set_output(track0, bus0));
    assert(graph.set_send(track0, 0, fx0, 1.0f));
    assert(graph.set_output(bus0, nexus::MixerGraphModel::NodeRef::master()));
    assert(graph.set_output(fx0, nexus::MixerGraphModel::NodeRef::master()));
    assert(graph.set_output(track1, nexus::MixerGraphModel::NodeRef::master()));

    nexus::MixerGraphModel::ChannelControls fxControls{};
    fxControls.solo = true;
    assert(graph.set_fx_controls(0, fxControls));

    const std::array<float, 1> a{{0.2f}};
    const std::array<float, 1> b{{0.3f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0] = a.data();
    streams[1] = b.data();
    float left = 0.0f, right = 0.0f;
    allocation_count.store(0, std::memory_order_relaxed);
    count_allocations.store(true, std::memory_order_relaxed);
    engine.process_routed(streams, graph, &left, &right, 1, workspace);
    count_allocations.store(false, std::memory_order_relaxed);
    assert(allocation_count.load(std::memory_order_relaxed) == 0);
    assert(near(left, 0.2f));
    assert(near(right, 0.2f));
}

void test_routed_parallel_send_and_fourth_slot() {
    nexus::AudioEngine engine;
    nexus::MixerGraphModel graph;
    nexus::AudioEngine::RoutedWorkspace workspace;
    const auto track = nexus::MixerGraphModel::NodeRef::track(0);
    const auto bus = nexus::MixerGraphModel::NodeRef::bus(0);
    assert(graph.set_output(track, nexus::MixerGraphModel::NodeRef::master()));
    assert(graph.set_output(bus, nexus::MixerGraphModel::NodeRef::master()));
    assert(graph.set_send(track, 3, bus, 0.25f));

    const std::array<float, 2> input{{0.8f, -0.4f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0] = input.data();
    std::array<float, 2> left{}, right{};
    engine.process_routed(streams, graph, left.data(), right.data(),
                          input.size(), workspace);
    assert(near(left[0], 1.0f));
    assert(near(right[0], 1.0f));
    assert(near(left[1], -0.5f));
    assert(near(right[1], -0.5f));
}

void test_routed_graph_chunks_and_no_allocations() {
    nexus::AudioEngine engine;
    nexus::MixerGraphModel graph;
    nexus::AudioEngine::RoutedWorkspace workspace;
    nexus::AudioEngine::TrackControls controls{};
    controls.inserts[0].type = nexus::DspChain::Type::delay;
    controls.inserts[0].a = 1.0f;
    controls.inserts[0].b = 0.0f;
    controls.inserts[0].delay_samples = 257;
    assert(engine.set_track_controls(0, controls));

    std::array<float, 300> input{};
    std::array<float, 300> left{}, right{};
    input[0] = 1.0f;
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0] = input.data();
    allocation_count.store(0, std::memory_order_relaxed);
    count_allocations.store(true, std::memory_order_relaxed);
    engine.process_routed(streams, graph, left.data(), right.data(),
                          input.size(), workspace);
    count_allocations.store(false, std::memory_order_relaxed);
    assert(allocation_count.load(std::memory_order_relaxed) == 0);
    assert(near(left[0], 0.0f));
    assert(near(left[256], 0.0f));
    assert(near(left[257], 1.0f));
    assert(near(right[257], 1.0f));
}


void test_routed_master_gain_across_chunk_boundary() {
    nexus::AudioEngine engine;
    nexus::MixerGraphModel graph;
    nexus::AudioEngine::RoutedWorkspace workspace;
    assert(graph.set_output(nexus::MixerGraphModel::NodeRef::track(0),
                            nexus::MixerGraphModel::NodeRef::master()));
    engine.set_master_gain(0.5f);

    std::array<float, 300> input{};
    std::array<float, 300> left{}, right{};
    input.fill(0.8f);
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0] = input.data();

    engine.process_routed(streams, graph, left.data(), right.data(),
                          input.size(), workspace);
    for (std::size_t i = 0; i < input.size(); ++i) {
        assert(near(left[i], 0.4f));
        assert(near(right[i], 0.4f));
    }
}

void test_master_meter_peak_rms_and_clipping_count() {
    nexus::AudioEngine engine;
    const std::array<float, 4> leftInput{{0.5f, -1.25f, 0.0f, 0.5f}};
    const std::array<float, 4> rightInput{{0.25f, 0.0f, -1.5f, 0.25f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0] = leftInput.data();
    streams[1] = rightInput.data();
    engine.set_master_gain(0.5f);
    std::array<float, 4> left{}, right{};
    engine.process(streams, left.data(), right.data(), left.size());
    const auto meter = engine.master_meter();
    assert(near(meter.peak_left, 0.75f));
    assert(near(meter.peak_right, 0.75f));
    const float expectedRms = std::sqrt((0.375f*0.375f + 0.625f*0.625f +
                                         0.75f*0.75f + 0.375f*0.375f) / 4.0f);
    assert(near(meter.rms_left, expectedRms));
    assert(near(meter.rms_right, expectedRms));
    assert(meter.clipped_samples == 0);
    assert(meter.blocks == 1);
}

void test_master_meter_counts_over_full_scale_samples() {
    nexus::AudioEngine engine;
    const std::array<float, 2> input{{1.0f, -1.1f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0] = input.data();
    float left[2]{}, right[2]{};
    engine.process(streams, left, right, 2);
    const auto meter = engine.master_meter();
    assert(meter.peak_left > 1.09f);
    assert(meter.peak_right > 1.09f);
    assert(meter.clipped_samples == 4);
}

void test_spsc_queue_capacity_and_wrap() {
    nexus::SpscQueue<int, 4> queue;
    int value = 0;
    assert(queue.usable_capacity() == 3);
    assert(queue.try_push(10));
    assert(queue.try_push(20));
    assert(queue.try_push(30));
    assert(!queue.try_push(40));
    assert(queue.try_pop(value) && value == 10);
    assert(queue.try_push(40));
    assert(queue.try_pop(value) && value == 20);
    assert(queue.try_pop(value) && value == 30);
    assert(queue.try_pop(value) && value == 40);
    assert(!queue.try_pop(value));
}

void test_builtin_plugin_slots_are_live_in_both_render_paths() {
    nexus::AudioEngine engine;
    nexus::AudioEngine::TrackControls controls{};
    controls.plugins[0].enabled=true;
    controls.plugins[0].id=nexus::BuiltinPluginId::gain;
    controls.plugins[0].parameters={{0.5f,0.0f,1.0f,0.0f}};
    controls.plugins[0].mix=1.0f;
    controls.plugins[1]=controls.plugins[0];
    assert(engine.set_track_controls(0,controls));

    const std::array<float,4> input{{0.8f,-0.4f,0.2f,0.6f}};
    const float* streams[nexus::AudioEngine::kMaxTracks]{};
    streams[0]=input.data();
    std::array<float,4> left{},right{};
    allocation_count.store(0,std::memory_order_relaxed);
    count_allocations.store(true,std::memory_order_relaxed);
    engine.process(streams,left.data(),right.data(),input.size());
    count_allocations.store(false,std::memory_order_relaxed);
    assert(allocation_count.load(std::memory_order_relaxed)==0);
    assert(near(left[0],0.2f)&&near(right[0],0.2f));

    nexus::AudioEngine routed;
    nexus::AudioEngine::RoutedWorkspace workspace;
    assert(routed.set_track_controls(0,controls));
    nexus::MixerGraphModel graph;
    assert(graph.set_output(nexus::MixerGraphModel::NodeRef::track(0),
                            nexus::MixerGraphModel::NodeRef::master()));
    left.fill(0.0f);right.fill(0.0f);
    allocation_count.store(0,std::memory_order_relaxed);
    count_allocations.store(true,std::memory_order_relaxed);
    routed.process_routed(streams,graph,left.data(),right.data(),input.size(),workspace);
    count_allocations.store(false,std::memory_order_relaxed);
    assert(allocation_count.load(std::memory_order_relaxed)==0);
    assert(near(left[0],0.2f)&&near(right[0],0.2f));

    controls.plugins[0].parameters[0]=0.25f;
    assert(routed.post_track_controls(0,controls));
    left.fill(0.0f);right.fill(0.0f);
    routed.process_routed(streams,graph,left.data(),right.data(),input.size(),workspace);
    assert(near(left[0],0.1f)&&near(right[0],0.1f));

    controls.plugins[0].parameters[0]=9.0f;
    assert(!routed.post_track_controls(0,controls));
}

void test_all_128_tracks_and_no_render_allocations() {
    nexus::AudioEngine engine;
    std::array<float, 4> source{{0.001f, 0.001f, 0.001f, 0.001f}};
    std::array<const float*, nexus::AudioEngine::kMaxTracks> streams{};
    for (std::size_t i = 0; i < streams.size(); ++i) streams[i] = source.data();

    std::array<float, 4> left{};
    std::array<float, 4> right{};
    allocation_count.store(0, std::memory_order_relaxed);
    count_allocations.store(true, std::memory_order_relaxed);
    engine.process(streams.data(), left.data(), right.data(), source.size());
    count_allocations.store(false, std::memory_order_relaxed);

    assert(allocation_count.load(std::memory_order_relaxed) == 0);
    for (std::size_t i = 0; i < source.size(); ++i) {
        assert(near(left[i], 0.128f));
        assert(near(right[i], 0.128f));
    }
}

} // namespace

int main() {
    test_output_adapter_interleaves_and_sanitizes_non_finite_samples();
    test_output_pipeline_renders_interleaved_device_block_without_allocations();
    test_centre_mix();
    test_pan_and_gain();
    test_mute_and_solo();
    test_master_gain_and_clamping();
    test_invalid_indices_and_null_buffers();
    test_queued_parameter_handoff();
    test_command_budget_is_bounded();
    test_insert_lowpass_and_compressor();
    test_insert_saturation_and_delay();
    test_insert_validation_and_queued_update();
    test_delay_state_crosses_render_chunks();
    test_dsp_render_has_no_heap_allocations_and_sanitizes_input();
    test_queued_graph_snapshot_is_adopted_at_block_boundary();
    test_routed_track_through_bus();
    test_routed_bus_solo_keeps_its_source_and_silences_unrelated_tracks();
    test_routed_fx_solo_does_not_leak_other_source_routes();
    test_routed_parallel_send_and_fourth_slot();
    test_routed_graph_chunks_and_no_allocations();
    test_routed_master_gain_across_chunk_boundary();
    test_master_meter_peak_rms_and_clipping_count();
    test_master_meter_counts_over_full_scale_samples();
    test_spsc_queue_capacity_and_wrap();
    test_builtin_plugin_slots_are_live_in_both_render_paths();
    test_all_128_tracks_and_no_render_allocations();
    return 0;
}
