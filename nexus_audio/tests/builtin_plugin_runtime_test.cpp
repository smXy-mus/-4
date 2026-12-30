#include "nexus/builtin_plugin_runtime.hpp"
#include "nexus/builtin_plugin_presets.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>

int main() {
    using namespace nexus;
    static_assert(kBuiltinPlugins.size()==50);
    assert(builtin_plugin_ids_are_unique());
    for(const auto& descriptor:kBuiltinPlugins) {
        assert(descriptor.name&&descriptor.name[0]);
        for(const auto& parameter:descriptor.parameters) {
            assert(parameter.name&&parameter.name[0]);
            assert(parameter.minimum<=parameter.default_value);
            assert(parameter.default_value<=parameter.maximum);
        }
        BuiltinPluginInstance instance;
        assert(instance.configure(descriptor.id,48000));
        assert(instance.configured());
    }

    BuiltinPluginInstance gain;
    assert(gain.configure(BuiltinPluginId::gain));
    assert(gain.set_parameter(0,0.5f));
    std::array<float,4> left{{0.8f,-0.4f,0.2f,0.0f}};
    std::array<float,4> right=left;
    assert(gain.process(left.data(),right.data(),left.size()));
    assert(std::fabs(left[0]-0.4f)<0.0001f);
    assert(std::fabs(right[1]+0.2f)<0.0001f);

    BuiltinPluginInstance dry;
    assert(dry.configure(BuiltinPluginId::overdrive));
    assert(dry.set_parameter(0,8.0f));
    assert(dry.set_mix(0.0f));
    left={{0.25f,-0.25f,0.5f,-0.5f}};right=left;
    const auto original=left;
    assert(dry.process(left.data(),right.data(),left.size()));
    assert(left==original&&right==original);

    BuiltinPluginInstance crush;
    assert(crush.configure(BuiltinPluginId::bit_crusher));
    assert(crush.set_parameter(0,2.0f));
    left={{0.31f,-0.31f,0.62f,-0.62f}};right=left;
    assert(crush.process(left.data(),right.data(),left.size()));
    assert(std::isfinite(left[0])&&std::isfinite(right[3]));

    assert(nexus::kPluginPresets.size()==32);
    for(const auto& preset:nexus::kPluginPresets){
        const auto* descriptor=nexus::find_builtin_plugin(preset.id);
        assert(descriptor);
        for(std::size_t parameter=0;parameter<4;++parameter)
            assert(preset.parameters[parameter]>=descriptor->parameters[parameter].minimum&&
                   preset.parameters[parameter]<=descriptor->parameters[parameter].maximum);
        assert(preset.mix>=0.0f&&preset.mix<=1.0f);
    }

    BuiltinPluginInstance eq;
    assert(eq.configure(nexus::BuiltinPluginId::vocal_eq));
    assert(eq.set_parameter(0,-6.0f));assert(eq.set_parameter(1,3.0f));
    assert(eq.set_parameter(2,5.0f));assert(eq.set_parameter(3,4200.0f));
    left={{0.2f,0.2f,0.2f,0.2f}};right=left;
    assert(eq.process(left.data(),right.data(),left.size()));
    bool eqChanged=false;for(std::size_t i=0;i<left.size();++i)if(std::fabs(left[i]-0.2f)>0.0001f)eqChanged=true;
    assert(eqChanged);

    BuiltinPluginInstance tape;
    assert(tape.configure(BuiltinPluginId::tape_delay));
    std::array<float,512> firstLeft{},firstRight{};
    firstLeft[0]=1.0f;firstRight[0]=1.0f;
    assert(tape.process(firstLeft.data(),firstRight.data(),firstLeft.size()));
    assert(tape.set_parameter(1,0.5f));
    std::array<float,512> secondLeft{},secondRight{};
    assert(tape.process(secondLeft.data(),secondRight.data(),secondLeft.size()));
    assert(std::fabs(secondLeft[511]-1.0f)<0.0001f);

    BuiltinPluginInstance spectral;
    assert(spectral.configure(BuiltinPluginId::spectral_freeze));
    left={{0.2f,-0.3f,0.4f,-0.5f}};right=left;
    const auto spectralDry=left;
    assert(spectral.process(left.data(),right.data(),left.size()));
    assert(left==spectralDry&&right==spectralDry);

    BuiltinPluginInstance fold;
    assert(fold.configure(BuiltinPluginId::wavefolder));
    left={{1000000.0f,-1000000.0f,0.5f,-0.5f}};right=left;
    assert(fold.process(left.data(),right.data(),left.size()));
    for(float sample:left)assert(std::isfinite(sample));

    BuiltinPluginInstance invalid;
    assert(!invalid.configure(static_cast<BuiltinPluginId>(65000)));
    assert(!invalid.process(left.data(),right.data(),left.size()));
    assert(!gain.set_parameter(99,1.0f));
    assert(!gain.set_parameter(0,NAN));
    assert(!gain.set_mix(INFINITY));
    return 0;
}
