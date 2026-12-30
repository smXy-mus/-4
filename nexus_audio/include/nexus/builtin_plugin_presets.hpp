#pragma once
#include "nexus/builtin_plugin_catalog.hpp"
#include <array>
#include <cstddef>

namespace nexus {
struct PluginPreset {const char* name;BuiltinPluginId id;std::array<float,4> parameters;float mix;};
inline constexpr std::array<PluginPreset,44> kPluginPresets{{
 {"Vocal Peak Catch",BuiltinPluginId::limiter,{{0.82f,80.0f,0.0f,1.0f}},1.0f},
 {"Transparent Master",BuiltinPluginId::limiter,{{0.94f,120.0f,0.0f,1.0f}},1.0f},
 {"Drum Bus Ceiling",BuiltinPluginId::limiter,{{0.88f,45.0f,0.0f,1.0f}},1.0f},
 {"Warm Tube Vocal",BuiltinPluginId::tube_saturation,{{2.8f,0.58f,0.92f,1.0f}},0.42f},
 {"Tape Glue",BuiltinPluginId::tape_saturation,{{2.2f,0.64f,0.05f,1.0f}},0.35f},
 {"Vocal Edge",BuiltinPluginId::overdrive,{{2.0f,0.72f,0.9f,1.0f}},0.18f},
 {"Bass Harmonics",BuiltinPluginId::tube_saturation,{{4.5f,0.42f,0.88f,1.0f}},0.55f},
 {"Subtle Vocal Double",BuiltinPluginId::chorus,{{0.35f,0.22f,2.0f,0.35f}},0.22f},
 {"Wide Backing Vocal",BuiltinPluginId::chorus,{{0.65f,0.72f,5.0f,0.5f}},0.48f},
 {"Retro Chorus",BuiltinPluginId::chorus,{{1.15f,0.55f,4.0f,0.5f}},0.4f},
 {"Rap Vocal Presence",BuiltinPluginId::vocal_eq,{{-3.0f,2.0f,3.0f,4200.0f}},1.0f},
 {"Warm Vocal Body",BuiltinPluginId::vocal_eq,{{-1.0f,2.5f,0.8f,3000.0f}},1.0f},
 {"Air Lift",BuiltinPluginId::vocal_eq,{{-2.0f,0.5f,4.0f,5200.0f}},0.9f},
 {"Mud Cut",BuiltinPluginId::parametric_eq,{{-3.0f,-2.5f,1.0f,2800.0f}},1.0f},
 {"Beat Bus Smile",BuiltinPluginId::parametric_eq,{{1.5f,1.0f,2.0f,3200.0f}},0.8f},
 {"Dark Warm Mix",BuiltinPluginId::parametric_eq,{{1.5f,1.0f,-2.0f,2600.0f}},0.85f},
 {"Vocal Level",BuiltinPluginId::compressor,{{0.42f,3.5f,8.0f,120.0f}},1.0f},
 {"Fast Rap Control",BuiltinPluginId::compressor,{{0.32f,5.0f,2.0f,65.0f}},1.0f},
 {"Gentle Bus Glue",BuiltinPluginId::compressor,{{0.62f,2.0f,25.0f,180.0f}},0.8f},
 {"Soft De-Ess",BuiltinPluginId::de_esser,{{6800.0f,0.22f,0.42f,1.0f}},0.7f},
 {"Hard S Control",BuiltinPluginId::de_esser,{{7200.0f,0.38f,0.72f,1.0f}},1.0f},
 {"Vocal Rumble Cut",BuiltinPluginId::highpass,{{85.0f,0.0f,12.0f,1.0f}},1.0f},
 {"Thin Mic Cleanup",BuiltinPluginId::highpass,{{125.0f,0.0f,18.0f,1.0f}},1.0f},
 {"Short Plate Vocal",BuiltinPluginId::plate_reverb,{{1.8f,18.0f,0.4f,0.25f}},0.22f},
 {"Small Booth",BuiltinPluginId::room_reverb,{{0.22f,0.55f,0.6f,0.2f}},0.18f},
 {"Long Hall Wash",BuiltinPluginId::hall_reverb,{{0.9f,7.0f,0.35f,0.3f}},0.28f},
 {"Slap Vocal",BuiltinPluginId::slapback,{{115.0f,0.12f,0.6f,0.25f}},0.22f},
 {"Tempo Echo",BuiltinPluginId::tape_delay,{{375.0f,0.32f,0.15f,0.3f}},0.25f},
 {"Ping Pong Throw",BuiltinPluginId::ping_pong_delay,{{500.0f,0.48f,1.0f,0.35f}},0.32f},
 {"Tight Gate",BuiltinPluginId::gate,{{-48.0f,2.0f,110.0f,-65.0f}},1.0f},
 {"Wide Synth Bus",BuiltinPluginId::stereo_width,{{1.35f,1.0f,1.0f,0.0f}},0.8f},
 {"Clean Stereo",BuiltinPluginId::balance,{{0.0f,1.0f,1.0f,0.0f}},1.0f},
 {"Hard Kick Punch",BuiltinPluginId::transient_shaper,{{0.72f,0.18f,0.0f,1.0f}},0.85f},
 {"Hard Kick Clip",BuiltinPluginId::soft_clipper,{{2.6f,0.72f,0.0f,1.0f}},0.72f},
 {"Raw Bass Bite",BuiltinPluginId::overdrive,{{2.8f,0.62f,0.72f,1.0f}},0.24f},
 {"Reverse Bass Control",BuiltinPluginId::compressor,{{0.36f,4.5f,3.0f,70.0f}},0.9f},
 {"Hardstyle Lead Width",BuiltinPluginId::stereo_width,{{1.55f,1.0f,1.0f,0.0f}},0.72f},
 {"Trance Lead Shine",BuiltinPluginId::parametric_eq,{{-1.5f,1.8f,2.6f,4600.0f}},0.82f},
 {"Festival Lead Chorus",BuiltinPluginId::chorus,{{0.82f,0.64f,3.8f,0.45f}},0.38f},
 {"Big Room Delay",BuiltinPluginId::ping_pong_delay,{{375.0f,0.42f,1.0f,0.28f}},0.28f},
 {"Rave Stab Room",BuiltinPluginId::room_reverb,{{0.32f,0.62f,0.55f,0.18f}},0.2f},
 {"Hard Techno Bus Glue",BuiltinPluginId::compressor,{{0.48f,3.2f,12.0f,90.0f}},0.82f},
 {"Industrial Crunch",BuiltinPluginId::tape_saturation,{{3.2f,0.48f,0.12f,1.0f}},0.46f},
 {"Master Safety Ceiling",BuiltinPluginId::limiter,{{0.9f,100.0f,0.0f,1.0f}},1.0f}
}};
} // namespace nexus
