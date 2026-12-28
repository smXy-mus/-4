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

    mixer.reset();
    assert(mixer.master_gain() == 1.0f);
    assert(mixer.audible(7));
    assert(mixer.channel(7).gain == 1.0f && mixer.channel(7).pan == 0.0f);
    return 0;
}
