#include <orbis/AudioOut.h>
#include <orbis/Sysmodule.h>
#include <orbis/_types/audio_out.h>
#include <orbis/_types/errors.h>
#include <orbis/_types/sysmodule.h>
#include <orbis/_types/user.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {
constexpr std::uint32_t kSampleRate = 48000;
constexpr std::uint32_t kGrainFrames = 256;
constexpr std::uint32_t kProbeSeconds = 10;
constexpr float kAmplitude = 0.05f;
constexpr float kFrequencyHz = 440.0f;
constexpr float kPi = 3.14159265358979323846f;
}

int main() {
    std::printf("NEXUS AUDIO - PS4 AudioOut probe\\n");
    std::printf("Requested format: float32 stereo, %u Hz, %u frames\\n",
                kSampleRate, kGrainFrames);

    // AudioOut is an internal PS4 system module. Load it explicitly before
    // resolving/using its runtime services; linking the import stub alone is
    // not a substitute for loading the module on the console.
    const std::uint32_t module_result =
        sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_AUDIOOUT);
    std::printf("sceSysmoduleLoadModuleInternal(AUDIOOUT): 0x%08x\\n",
                static_cast<unsigned int>(module_result));
    if (module_result != 0) {
        std::printf("FAIL: could not load the AudioOut system module\\n");
        return 9;
    }

    const std::int32_t init_result = sceAudioOutInit();
    std::printf("sceAudioOutInit: 0x%08x\\n",
                static_cast<unsigned int>(init_result));
    if (init_result < 0 && init_result != ORBIS_AUDIO_OUT_ERROR_ALREADY_INIT) {
        std::printf("FAIL: AudioOut initialization failed\\n");
        return 10;
    }

    const std::int32_t handle = sceAudioOutOpen(
        ORBIS_USER_SERVICE_USER_ID_SYSTEM,
        ORBIS_AUDIO_OUT_PORT_TYPE_MAIN,
        0,
        kGrainFrames,
        kSampleRate,
        ORBIS_AUDIO_OUT_PARAM_FORMAT_FLOAT_STEREO);

    std::printf("sceAudioOutOpen: %d\\n", handle);
    if (handle < 0) {
        std::printf("FAIL: could not open stereo output port\\n");
        return 11;
    }

    std::array<float, kGrainFrames * 2> block{};
    const float phase_step = 2.0f * kPi * kFrequencyHz /
                             static_cast<float>(kSampleRate);
    float phase = 0.0f;
    const std::uint32_t block_count =
        (kSampleRate * kProbeSeconds) / kGrainFrames;

    std::uint32_t submitted = 0;
    for (; submitted < block_count; ++submitted) {
        for (std::uint32_t frame = 0; frame < kGrainFrames; ++frame) {
            const float sample = std::sin(phase) * kAmplitude;
            phase += phase_step;
            if (phase >= 2.0f * kPi) phase -= 2.0f * kPi;
            block[frame * 2] = sample;
            block[frame * 2 + 1] = sample;
        }

        const std::int32_t output_result = sceAudioOutOutput(handle, block.data());
        if (output_result < 0) {
            std::printf("FAIL: sceAudioOutOutput block %u returned 0x%08x\\n",
                        submitted,
                        static_cast<unsigned int>(output_result));
            sceAudioOutClose(handle);
            return 12;
        }
    }

    const std::int32_t close_result = sceAudioOutClose(handle);
    std::printf("Submitted blocks: %u / %u\\n", submitted, block_count);
    std::printf("sceAudioOutClose: 0x%08x\\n",
                static_cast<unsigned int>(close_result));
    std::printf("PASS: probe completed; confirm audible output on console\\n");
    return close_result < 0 ? 13 : 0;
}
