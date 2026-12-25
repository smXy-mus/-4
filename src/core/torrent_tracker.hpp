#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hub {
struct TorrentTrackerPeer {
    std::array<std::uint8_t, 4> address{};
    std::uint16_t port = 0;
};
struct TorrentTrackerResponse {
    std::uint32_t interval = 0;
    std::uint32_t min_interval = 0;
    std::uint32_t complete = 0;
    std::uint32_t incomplete = 0;
    std::vector<TorrentTrackerPeer> peers;
    std::string failure_reason;
};

// Creates a bounded BEP 3 HTTP(S) announce URL with binary fields escaped.
bool build_torrent_tracker_announce_url(
    const std::string& tracker_url,
    const std::array<std::uint8_t, 20>& info_hash,
    const std::array<std::uint8_t, 20>& peer_id,
    std::uint16_t listen_port,
    std::uint64_t uploaded, std::uint64_t downloaded, std::uint64_t left,
    bool started, std::string& announce_url);

// Parses bounded bencoded tracker responses. Compact IPv4 peers are supported;
// unsupported peer encodings fail closed instead of being silently misread.
bool parse_torrent_tracker_response(const std::vector<std::uint8_t>& bytes,
                                   TorrentTrackerResponse& out,
                                   std::string* error = nullptr);
}
