#pragma once
#include <cstdint>
#include <cstdio>
#include <climits>
#include <cstring>

namespace nexus {

struct WavInfo {
    bool valid = false;
    std::uint16_t format = 0;
    std::uint16_t channels = 0;
    std::uint16_t bits = 0;
    std::uint32_t rate = 0;
    std::uint32_t byteRate = 0;
    std::uint32_t dataBytes = 0;
};

namespace detail {
inline std::uint16_t wav_u16(const unsigned char* p) noexcept {
    return static_cast<std::uint16_t>(p[0] | (static_cast<std::uint16_t>(p[1]) << 8));
}
inline std::uint32_t wav_u32(const unsigned char* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
        (static_cast<std::uint32_t>(p[1]) << 8) |
        (static_cast<std::uint32_t>(p[2]) << 16) |
        (static_cast<std::uint32_t>(p[3]) << 24);
}
} // namespace detail

// Reads metadata without allocating or loading sample payloads. The caller
// retains ownership of the FILE and its current position is restored.
inline bool read_wav_info(std::FILE* file, WavInfo& out) noexcept {
    out = {};
    if (!file) return false;
    const long original = std::ftell(file);
    if (original < 0 || std::fseek(file, 0, SEEK_END) != 0) return false;
    const long fileEnd = std::ftell(file);
    if (fileEnd < 12 || std::fseek(file, 0, SEEK_SET) != 0) {
        std::fseek(file, original, SEEK_SET);
        return false;
    }

    unsigned char riff[12]{};
    if (std::fread(riff, 1, sizeof(riff), file) != sizeof(riff) ||
        std::memcmp(riff, "RIFF", 4) != 0 ||
        std::memcmp(riff + 8, "WAVE", 4) != 0) {
        std::fseek(file, original, SEEK_SET);
        return false;
    }
    const std::uint64_t riffEnd = 8ull + detail::wav_u32(riff + 4);
    if (riffEnd < 12 || riffEnd > static_cast<std::uint64_t>(fileEnd)) {
        std::fseek(file, original, SEEK_SET);
        return false;
    }

    bool haveFormat = false;
    bool haveData = false;
    std::uint64_t cursor = 12;
    while (cursor + 8 <= riffEnd && (!haveFormat || !haveData)) {
        if (cursor > static_cast<std::uint64_t>(LONG_MAX) ||
            std::fseek(file, static_cast<long>(cursor), SEEK_SET) != 0) break;
        unsigned char chunk[8]{};
        if (std::fread(chunk, 1, sizeof(chunk), file) != sizeof(chunk)) break;
        const std::uint32_t size = detail::wav_u32(chunk + 4);
        const std::uint64_t payload = cursor + 8;
        const std::uint64_t next = payload + static_cast<std::uint64_t>(size) + (size & 1u);
        if (next < payload || next > riffEnd) break;

        if (std::memcmp(chunk, "fmt ", 4) == 0) {
            if (size < 16 || size > 65536) break;
            unsigned char fmt[40]{};
            const std::size_t take = size < sizeof(fmt) ? size : sizeof(fmt);
            if (std::fread(fmt, 1, take, file) != take) break;
            std::uint16_t format = detail::wav_u16(fmt);
            const std::uint16_t channels = detail::wav_u16(fmt + 2);
            const std::uint32_t rate = detail::wav_u32(fmt + 4);
            const std::uint32_t byteRate = detail::wav_u32(fmt + 8);
            const std::uint16_t blockAlign = detail::wav_u16(fmt + 12);
            const std::uint16_t bits = detail::wav_u16(fmt + 14);
            if (format == 0xFFFEu) {
                static constexpr unsigned char pcmGuid[16] =
                    {1,0,0,0,0,0,16,0,128,0,0,170,0,56,155,113};
                static constexpr unsigned char floatGuid[16] =
                    {3,0,0,0,0,0,16,0,128,0,0,170,0,56,155,113};
                if (size < 40 || detail::wav_u16(fmt + 16) < 22) break;
                if (std::memcmp(fmt + 24, pcmGuid, 16) == 0) format = 1;
                else if (std::memcmp(fmt + 24, floatGuid, 16) == 0) format = 3;
                else break;
            }
            const bool supportedBits =
                (format == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) ||
                (format == 3 && (bits == 32 || bits == 64));
            const std::uint32_t expectedAlign =
                static_cast<std::uint32_t>(channels) * (bits / 8u);
            if (!supportedBits || channels == 0 || channels > 8 || rate == 0 ||
                blockAlign == 0 || blockAlign != expectedAlign ||
                static_cast<std::uint64_t>(byteRate) != static_cast<std::uint64_t>(rate) * expectedAlign) break;
            out.format = format;
            out.channels = channels;
            out.rate = rate;
            out.byteRate = byteRate;
            out.bits = bits;
            haveFormat = true;
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            out.dataBytes = size;
            haveData = true;
        }
        cursor = next;
    }

    const bool aligned = haveFormat && haveData && out.dataBytes > 0 &&
        out.dataBytes % (static_cast<std::uint32_t>(out.channels) * (out.bits / 8u)) == 0;
    out.valid = aligned;
    std::fseek(file, original, SEEK_SET);
    return out.valid;
}

} // namespace nexus
