#include "nexus/audio_engine.hpp"

#include <algorithm>
#include <cmath>

namespace nexus {

AudioEngine::MasterMeter AudioEngine::master_meter() const noexcept {
    MasterMeter meter;
    meter.peak_left = meter_peak_left_.load(std::memory_order_relaxed);
    meter.peak_right = meter_peak_right_.load(std::memory_order_relaxed);
    meter.rms_left = meter_rms_left_.load(std::memory_order_relaxed);
    meter.rms_right = meter_rms_right_.load(std::memory_order_relaxed);
    meter.clipped_samples = meter_clipped_samples_.load(std::memory_order_relaxed);
    meter.blocks = meter_blocks_.load(std::memory_order_relaxed);
    return meter;
}

void AudioEngine::publish_master_meter(const float* left, const float* right,
                                       std::size_t frames) noexcept {
    double sum_left = 0.0, sum_right = 0.0;
    float peak_left = 0.0f, peak_right = 0.0f;
    std::uint32_t clipped = 0;
    for (std::size_t i = 0; i < frames; ++i) {
        const float l = std::isfinite(left[i]) ? left[i] : 0.0f;
        const float r = std::isfinite(right[i]) ? right[i] : 0.0f;
        const float al = std::fabs(l), ar = std::fabs(r);
        peak_left = std::max(peak_left, al);
        peak_right = std::max(peak_right, ar);
        sum_left += static_cast<double>(l) * l;
        sum_right += static_cast<double>(r) * r;
        if (al >= 1.0f) ++clipped;
        if (ar >= 1.0f) ++clipped;
    }
    const float inv = frames ? 1.0f / static_cast<float>(frames) : 0.0f;
    meter_peak_left_.store(peak_left, std::memory_order_relaxed);
    meter_peak_right_.store(peak_right, std::memory_order_relaxed);
    meter_rms_left_.store(static_cast<float>(std::sqrt(sum_left * inv)), std::memory_order_relaxed);
    meter_rms_right_.store(static_cast<float>(std::sqrt(sum_right * inv)), std::memory_order_relaxed);
    meter_clipped_samples_.store(clipped, std::memory_order_relaxed);
    meter_blocks_.fetch_add(1, std::memory_order_relaxed);
}

float AudioEngine::sanitize_gain(float value) noexcept {
    if (!std::isfinite(value)) return 0.0f;
    return std::max(0.0f, std::min(value, 4.0f));
}

float AudioEngine::sanitize_pan(float value) noexcept {
    if (!std::isfinite(value)) return 0.0f;
    return std::max(-1.0f, std::min(value, 1.0f));
}

bool AudioEngine::valid_plugin_slot(const TrackControls::PluginSlot& slot) noexcept {
    if(!slot.enabled)return true;
    const auto* descriptor=find_builtin_plugin(slot.id);
    if(!descriptor||!std::isfinite(slot.mix)||slot.mix<0.0f||slot.mix>1.0f)return false;
    for(std::size_t i=0;i<slot.parameters.size();++i) {
        const float value=slot.parameters[i];
        if(!std::isfinite(value)||value<descriptor->parameters[i].minimum||
           value>descriptor->parameters[i].maximum)return false;
    }
    return true;
}
bool AudioEngine::same_plugins(const TrackControls& a,const TrackControls& b) noexcept {
    for(std::size_t slot=0;slot<a.plugins.size();++slot) {
        if(a.plugins[slot].enabled!=b.plugins[slot].enabled||
           a.plugins[slot].id!=b.plugins[slot].id||
           a.plugins[slot].mix!=b.plugins[slot].mix||
           a.plugins[slot].parameters!=b.plugins[slot].parameters)return false;
    }
    return true;
}

bool AudioEngine::set_track_controls(std::size_t track,
                                     TrackControls controls) noexcept {
    if (track >= kMaxTracks || !DspChain::valid(controls.inserts) ||
        !valid_plugin_slot(controls.plugins[0]) ||
        !valid_plugin_slot(controls.plugins[1])) return false;
    controls.gain = sanitize_gain(controls.gain);
    controls.pan = sanitize_pan(controls.pan);
    apply_track_controls(track, controls);
    return true;
}

bool AudioEngine::get_track_controls(std::size_t track,
                                     TrackControls& controls) const noexcept {
    if (track >= kMaxTracks) return false;
    controls = tracks_[track];
    return true;
}

void AudioEngine::set_master_gain(float gain) noexcept {
    master_gain_ = sanitize_gain(gain);
}

bool AudioEngine::post_track_controls(std::size_t track,
                                      TrackControls controls) noexcept {
    if (track >= kMaxTracks || !DspChain::valid(controls.inserts) ||
        !valid_plugin_slot(controls.plugins[0]) ||
        !valid_plugin_slot(controls.plugins[1])) return false;
    Command command;
    command.type = CommandType::track;
    command.track = static_cast<std::uint8_t>(track);
    controls.gain = sanitize_gain(controls.gain);
    controls.pan = sanitize_pan(controls.pan);
    command.controls = controls;
    return commands_.try_push(command);
}

bool AudioEngine::post_master_gain(float gain) noexcept {
    Command command;
    command.type = CommandType::master;
    command.gain = sanitize_gain(gain);
    return commands_.try_push(command);
}
bool AudioEngine::post_graph_snapshot(const MixerGraphModel& graph) noexcept {
    return graph_snapshots_.try_push(graph);
}

void AudioEngine::process_routed(const float* const* inputs,
                                 float* out_left,
                                 float* out_right,
                                 std::size_t frame_count,
                                 RoutedWorkspace& workspace) noexcept {
    if (out_left == nullptr || out_right == nullptr || frame_count == 0) return;
    // Pop directly into audio-owned storage: avoid a second graph-sized
    // temporary on the output worker's stack. The final popped item is newest.
    while (graph_snapshots_.try_pop(active_graph_)) {}
    process_routed(inputs, active_graph_, out_left, out_right, frame_count, workspace);
}


void AudioEngine::apply_track_controls(std::size_t track, const TrackControls& controls) noexcept {
    if (!DspChain::same(tracks_[track].inserts, controls.inserts)) dsp_[track].reset();
    if(!same_plugins(tracks_[track],controls)) {
        for(std::size_t slot=0;slot<controls.plugins.size();++slot) {
            const auto& previous=tracks_[track].plugins[slot];
            const auto& config=controls.plugins[slot];
            if(!config.enabled) {
                if(previous.enabled)plugins_[track][slot].reset();
                continue;
            }
            if(!previous.enabled||previous.id!=config.id) {
                plugins_[track][slot].reset();
                if(!plugins_[track][slot].configure(config.id,48000))continue;
            }
            for(std::size_t parameter=0;parameter<config.parameters.size();++parameter)
                plugins_[track][slot].set_parameter(parameter,config.parameters[parameter]);
            plugins_[track][slot].set_mix(config.mix);
        }
    }
    tracks_[track] = controls;
}

void AudioEngine::apply_pending_commands() noexcept {
    // Hard upper bound: a producer cannot keep this loop alive indefinitely
    // by posting while the audio thread is draining the queue.
    constexpr std::size_t kMaxCommandsPerBlock = 64;
    Command command;
    for (std::size_t applied = 0;
         applied < kMaxCommandsPerBlock && commands_.try_pop(command);
         ++applied) {
        if (command.type == CommandType::track && command.track < kMaxTracks) {
            apply_track_controls(command.track, command.controls);
        } else if (command.type == CommandType::master) {
            master_gain_ = command.gain;
        }
    }
}

void AudioEngine::process(const float* const* inputs,
                          float* out_left,
                          float* out_right,
                          std::size_t frame_count) noexcept {
    if (out_left == nullptr || out_right == nullptr || frame_count == 0) return;

    apply_pending_commands();
    std::fill_n(out_left, frame_count, 0.0f);
    std::fill_n(out_right, frame_count, 0.0f);
    if (inputs == nullptr) { publish_master_meter(out_left, out_right, frame_count); return; }

    bool any_solo = false;
    for (const auto& track : tracks_) {
        any_solo = any_solo || track.solo;
    }

    // One bounded scratch block is reused for every track. Large requests are
    // split into fixed chunks so stack use and per-iteration work stay bounded.
    std::array<float, kMaxProcessFrames> scratch{};
    std::array<float, kMaxProcessFrames> scratch_right{};
    for (std::size_t track_index = 0; track_index < kMaxTracks; ++track_index) {
        const auto& controls = tracks_[track_index];
        const float* source = inputs[track_index];
        if (source == nullptr || controls.muted || (any_solo && !controls.solo)) continue;

        const float left_gain = controls.gain *
            (controls.pan > 0.0f ? 1.0f - controls.pan : 1.0f);
        const float right_gain = controls.gain *
            (controls.pan < 0.0f ? 1.0f + controls.pan : 1.0f);

        for (std::size_t offset=0;offset<frame_count;offset+=kMaxProcessFrames) {
            const std::size_t count=std::min(kMaxProcessFrames,frame_count-offset);
            std::copy_n(source+offset,count,scratch.data());
            for(std::size_t frame=0;frame<count;++frame)
                if(!std::isfinite(scratch[frame])) scratch[frame]=0.0f;
            dsp_[track_index].process(scratch.data(),count,controls.inserts);
            std::copy_n(scratch.data(),count,scratch_right.data());
            for(std::size_t slot=0;slot<controls.plugins.size();++slot)
                if(controls.plugins[slot].enabled)
                    plugins_[track_index][slot].process(scratch.data(),scratch_right.data(),count);
            for (std::size_t frame=0;frame<count;++frame) {
                out_left[offset+frame]+=scratch[frame]*left_gain;
                out_right[offset+frame]+=scratch_right[frame]*right_gain;
            }
        }
    }

    if (master_gain_ != 1.0f) {
        for (std::size_t frame = 0; frame < frame_count; ++frame) {
            out_left[frame] *= master_gain_;
            out_right[frame] *= master_gain_;
        }
    }
    publish_master_meter(out_left, out_right, frame_count);
}


void AudioEngine::process_routed(const float* const* inputs,
                                 const MixerGraphModel& graph,
                                 float* out_left,
                                 float* out_right,
                                 std::size_t frame_count,
                                 RoutedWorkspace& workspace) noexcept {
    if (out_left == nullptr || out_right == nullptr || frame_count == 0) return;
    apply_pending_commands();
    std::fill_n(out_left, frame_count, 0.0f);
    std::fill_n(out_right, frame_count, 0.0f);
    if (inputs == nullptr) { publish_master_meter(out_left, out_right, frame_count); return; }

    const auto node_ref = [](std::size_t index) noexcept {
        if (index < MixerGraphModel::kTracks)
            return MixerGraphModel::NodeRef::track(static_cast<std::uint8_t>(index));
        if (index < MixerGraphModel::kTracks + MixerGraphModel::kBuses)
            return MixerGraphModel::NodeRef::bus(static_cast<std::uint8_t>(index - MixerGraphModel::kTracks));
        return MixerGraphModel::NodeRef::fx(static_cast<std::uint8_t>(index - MixerGraphModel::kTracks - MixerGraphModel::kBuses));
    };
    const auto node_index = [](MixerGraphModel::NodeRef node, std::size_t& index) noexcept {
        switch (node.type) {
            case MixerGraphModel::NodeType::track:
                if (node.index >= MixerGraphModel::kTracks) return false;
                index = node.index; return true;
            case MixerGraphModel::NodeType::bus:
                if (node.index >= MixerGraphModel::kBuses) return false;
                index = MixerGraphModel::kTracks + node.index; return true;
            case MixerGraphModel::NodeType::fx_return:
                if (node.index >= MixerGraphModel::kFxReturns) return false;
                index = MixerGraphModel::kTracks + MixerGraphModel::kBuses + node.index; return true;
            case MixerGraphModel::NodeType::master:
                return node.index == 0;
            default:
                return false;
        }
    };

    // Kahn topological sort includes both main-output and send edges. The
    // graph model rejects cycles at edit time; this is a defensive render gate.
    workspace.indegree.fill(0);
    for (std::size_t source = 0; source < MixerGraphModel::kNodes; ++source) {
        MixerGraphModel::Routing route{};
        if (!graph.get_routing(node_ref(source), route)) return;
        std::size_t destination = 0;
        if (route.output.type != MixerGraphModel::NodeType::master &&
            node_index(route.output, destination)) ++workspace.indegree[destination];
        for (const auto& send : route.sends) {
            if (send.active && send.destination.type != MixerGraphModel::NodeType::master &&
                node_index(send.destination, destination)) ++workspace.indegree[destination];
        }
    }

    std::size_t queue_head = 0, queue_tail = 0, order_count = 0;
    for (std::size_t node = 0; node < MixerGraphModel::kNodes; ++node)
        if (workspace.indegree[node] == 0)
            workspace.queue[queue_tail++] = static_cast<std::uint16_t>(node);
    while (queue_head < queue_tail) {
        const std::size_t source = workspace.queue[queue_head++];
        workspace.order[order_count++] = static_cast<std::uint16_t>(source);
        MixerGraphModel::Routing route{};
        if (!graph.get_routing(node_ref(source), route)) return;
        const auto release_edge = [&](MixerGraphModel::NodeRef destination) noexcept {
            std::size_t index = 0;
            if (destination.type != MixerGraphModel::NodeType::master &&
                node_index(destination, index) && workspace.indegree[index] > 0) {
                --workspace.indegree[index];
                if (workspace.indegree[index] == 0)
                    workspace.queue[queue_tail++] = static_cast<std::uint16_t>(index);
            }
        };
        release_edge(route.output);
        for (const auto& send : route.sends) if (send.active) release_edge(send.destination);
    }
    if (order_count != MixerGraphModel::kNodes) return;

    // Solo is graph-aware: retain the complete signal path feeding a
    // soloed node and the downstream path from it to Master. This allows
    // soloing a Bus/FX Return without accidentally silencing its source tracks.
    std::array<bool, MixerGraphModel::kNodes> solo_ancestors{};
    std::array<bool, MixerGraphModel::kNodes> solo_descendants{};
    bool any_graph_solo = false;
    for (std::size_t node = 0; node < MixerGraphModel::kNodes; ++node) {
        bool solo = false;
        if (node < kMaxTracks) {
            solo = tracks_[node].solo;
        } else if (node < kMaxTracks + MixerGraphModel::kBuses) {
            MixerGraphModel::ChannelControls controls{};
            if (!graph.get_bus_controls(node - kMaxTracks, controls)) return;
            solo = controls.solo;
        } else {
            MixerGraphModel::ChannelControls controls{};
            if (!graph.get_fx_controls(node - kMaxTracks - MixerGraphModel::kBuses, controls)) return;
            solo = controls.solo;
        }
        if (solo) {
            solo_ancestors[node] = true;
            solo_descendants[node] = true;
            any_graph_solo = true;
        }
    }

    const auto edge_exists = [&](std::size_t source, std::size_t destination) noexcept {
        MixerGraphModel::Routing route{};
        if (!graph.get_routing(node_ref(source), route)) return false;
        std::size_t index = 0;
        if (route.output.type != MixerGraphModel::NodeType::master &&
            node_index(route.output, index) && index == destination) return true;
        for (const auto& send : route.sends) {
            if (send.active && send.destination.type != MixerGraphModel::NodeType::master &&
                node_index(send.destination, index) && index == destination) return true;
        }
        return false;
    };

    if (any_graph_solo) {
        // Reverse BFS: find every upstream contributor to a solo target.
        // Each node enters the fixed queue at most once.
        std::size_t head = 0, tail = 0;
        for (std::size_t node = 0; node < MixerGraphModel::kNodes; ++node) {
            if (solo_ancestors[node])
                workspace.queue[tail++] = static_cast<std::uint16_t>(node);
        }
        while (head < tail) {
            const std::size_t destination = workspace.queue[head++];
            for (std::size_t source = 0; source < MixerGraphModel::kNodes; ++source) {
                if (solo_ancestors[source]) continue;
                if (edge_exists(source, destination)) {
                    solo_ancestors[source] = true;
                    workspace.queue[tail++] = static_cast<std::uint16_t>(source);
                }
            }
        }

        // Forward BFS: retain every downstream route from each solo target.
        head = 0;
        tail = 0;
        for (std::size_t node = 0; node < MixerGraphModel::kNodes; ++node) {
            if (solo_descendants[node])
                workspace.queue[tail++] = static_cast<std::uint16_t>(node);
        }
        while (head < tail) {
            const std::size_t source = workspace.queue[head++];
            for (std::size_t destination = 0; destination < MixerGraphModel::kNodes; ++destination) {
                if (solo_descendants[destination]) continue;
                if (edge_exists(source, destination)) {
                    solo_descendants[destination] = true;
                    workspace.queue[tail++] = static_cast<std::uint16_t>(destination);
                }
            }
        }
    }

    std::array<float, kMaxRoutedFrames> mono_scratch{};

    for (std::size_t offset = 0; offset < frame_count; offset += kMaxRoutedFrames) {
        const std::size_t count = std::min(kMaxRoutedFrames, frame_count - offset);
        for (std::size_t node = 0; node < MixerGraphModel::kNodes; ++node) {
            std::fill_n(workspace.left[node].data(), count, 0.0f);
            std::fill_n(workspace.right[node].data(), count, 0.0f);
        }

        // Track sources and their insert chains are prepared before graph
        // traversal. Incoming graph edges are accumulated into the same node.
        for (std::size_t track = 0; track < kMaxTracks; ++track) {
            const float* source = inputs[track];
            if (source == nullptr) continue;
            std::copy_n(source + offset, count, mono_scratch.data());
            for (std::size_t frame = 0; frame < count; ++frame)
                if (!std::isfinite(mono_scratch[frame])) mono_scratch[frame] = 0.0f;
            dsp_[track].process(mono_scratch.data(), count, tracks_[track].inserts);
            for (std::size_t frame = 0; frame < count; ++frame) {
                workspace.left[track][frame] = mono_scratch[frame];
                workspace.right[track][frame] = mono_scratch[frame];
            }
            for(std::size_t slot=0;slot<tracks_[track].plugins.size();++slot)
                if(tracks_[track].plugins[slot].enabled)
                    plugins_[track][slot].process(workspace.left[track].data(),
                                                   workspace.right[track].data(),count);
        }

        for (std::size_t order = 0; order < order_count; ++order) {
            const std::size_t source = workspace.order[order];
            float gain = 1.0f, pan = 0.0f;
            bool muted = false;
            if (source < kMaxTracks) {
                const auto& controls = tracks_[source];
                gain = controls.gain; pan = controls.pan;
                muted = controls.muted;
            } else if (source < kMaxTracks + MixerGraphModel::kBuses) {
                MixerGraphModel::ChannelControls controls{};
                if (!graph.get_bus_controls(source - kMaxTracks, controls)) return;
                gain = controls.gain; pan = controls.pan; muted = controls.muted;
            } else {
                MixerGraphModel::ChannelControls controls{};
                if (!graph.get_fx_controls(source - kMaxTracks - MixerGraphModel::kBuses, controls)) return;
                gain = controls.gain; pan = controls.pan; muted = controls.muted;
            }
            if (any_graph_solo &&
                (!solo_ancestors[source] && !solo_descendants[source])) muted = true;

            const float left_gain = gain * (pan > 0.0f ? 1.0f - pan : 1.0f);
            const float right_gain = gain * (pan < 0.0f ? 1.0f + pan : 1.0f);
            if (muted) {
                std::fill_n(workspace.left[source].data(), count, 0.0f);
                std::fill_n(workspace.right[source].data(), count, 0.0f);
                continue;
            }
            for (std::size_t frame = 0; frame < count; ++frame) {
                workspace.left[source][frame] *= left_gain;
                workspace.right[source][frame] *= right_gain;
            }

            MixerGraphModel::Routing route{};
            if (!graph.get_routing(node_ref(source), route)) return;
            const bool upstream_only = any_graph_solo &&
                solo_ancestors[source] && !solo_descendants[source];
            const auto send_to = [&](MixerGraphModel::NodeRef destination, float level) noexcept {
                if (upstream_only) {
                    std::size_t destination_index = 0;
                    if (destination.type == MixerGraphModel::NodeType::master ||
                        !node_index(destination, destination_index) ||
                        !solo_ancestors[destination_index]) return;
                }
                if (destination.type == MixerGraphModel::NodeType::master) {
                    for (std::size_t frame = 0; frame < count; ++frame) {
                        out_left[offset + frame] += workspace.left[source][frame] * level;
                        out_right[offset + frame] += workspace.right[source][frame] * level;
                    }
                    return;
                }
                std::size_t index = 0;
                if (!node_index(destination, index)) return;
                for (std::size_t frame = 0; frame < count; ++frame) {
                    workspace.left[index][frame] += workspace.left[source][frame] * level;
                    workspace.right[index][frame] += workspace.right[source][frame] * level;
                }
            };
            send_to(route.output, 1.0f);
            for (const auto& send : route.sends)
                if (send.active && send.level > 0.0f) send_to(send.destination, send.level);
        }
    }

    if (master_gain_ != 1.0f) {
        for (std::size_t frame = 0; frame < frame_count; ++frame) {
            out_left[frame] *= master_gain_;
            out_right[frame] *= master_gain_;
        }
    }
    publish_master_meter(out_left, out_right, frame_count);
}

} // namespace nexus
