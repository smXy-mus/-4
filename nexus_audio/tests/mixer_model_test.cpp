#include "nexus/mixer_model.hpp"
#include <cassert>
#include <cmath>
#include <limits>

int main() {
    nexus::MixerModel mixer;
    assert(mixer.master_gain() == 1.0f);
    assert(!mixer.any_solo());
    assert(mixer.audible(0));
    assert(mixer.effective_gain(0) == 1.0f);

    nexus::MixerModel::Channel c{};
    c.gain = 1.5f;
    c.pan = -0.75f;
    c.muted = true;
    assert(mixer.set_channel(7, c));
    nexus::MixerModel::Channel read{};
    assert(mixer.get_channel(7, read));
    assert(read.gain == 1.5f && read.pan == -0.75f && read.muted);
    assert(!mixer.audible(7));
    assert(mixer.toggle_mute(7));
    assert(mixer.audible(7));

    assert(mixer.set_gain(7, 0.5f));
    assert(mixer.set_pan(7, 1.0f));
    assert(!mixer.set_gain(7, 2.01f));
    assert(!mixer.set_gain(7, -0.01f));
    assert(!mixer.set_gain(7, std::numeric_limits<float>::quiet_NaN()));
    assert(!mixer.set_pan(7, 1.01f));
    assert(!mixer.set_channel(128, c));
    assert(!mixer.get_channel(128, read));

    assert(mixer.set_solo(3, true));
    assert(mixer.any_solo());
    assert(!mixer.audible(7));
    assert(mixer.audible(3));
    assert(mixer.toggle_solo(3));
    assert(!mixer.any_solo());
    assert(mixer.audible(7));

    assert(mixer.set_master_gain(0.8f));
    assert(std::fabs(mixer.effective_gain(7) - 0.4f) < 0.0001f);
    assert(!mixer.set_master_gain(2.1f));
    assert(!mixer.set_master_gain(std::numeric_limits<float>::infinity()));

    // Main outputs and sends share a bounded acyclic routing graph.
    assert(mixer.set_output(0, 10));
    assert(mixer.set_output(10, nexus::MixerModel::kMasterOutput));
    assert(!mixer.set_output(10, 0)); // Would create 0 -> 10 -> 0.
    assert(mixer.set_send(0, 0, 11, 0.35f));
    assert(mixer.set_send(11, 0, 12, 0.5f));
    assert(!mixer.set_send(12, 0, 0, 0.2f)); // Send feedback cycle.
    assert(!mixer.set_send(1, 0, 1, 0.5f)); // Self-send.
    assert(!mixer.set_send(1, 0, 3, 1.1f));
    assert(!mixer.set_send(1, 4, 3, 0.5f));
    nexus::MixerModel::Routing route{};
    assert(mixer.get_routing(0, route));
    assert(route.output == 10 && route.sends[0].active);
    assert(route.sends[0].destination == 11 && std::fabs(route.sends[0].level - 0.35f) < 0.0001f);
    assert(mixer.clear_send(0, 0));
    assert(mixer.get_routing(0, route) && !route.sends[0].active);
    assert(!mixer.get_routing(128, route));

    mixer.reset();
    nexus::MixerModel::Routing defaultRoute{};
    assert(mixer.get_routing(0, defaultRoute));
    assert(defaultRoute.output == nexus::MixerModel::kMasterOutput);
    assert(!defaultRoute.sends[0].active);
    assert(mixer.master_gain() == 1.0f);
    assert(mixer.audible(7));
    assert(mixer.channel(7).gain == 1.0f && mixer.channel(7).pan == 0.0f);
    return 0;
}
