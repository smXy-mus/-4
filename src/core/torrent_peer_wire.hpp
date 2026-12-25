#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hub {
constexpr std::size_t kTorrentPeerIdBytes = 20;
constexpr std::size_t kTorrentInfoHashBytes = 20;
constexpr std::size_t kTorrentHandshakeBytes = 68;
constexpr std::size_t kTorrentMaxPeerMessage = 128u * 1024u;

struct TorrentPeerHandshake {
    std::array<std::uint8_t, 8> reserved{};
    std::array<std::uint8_t, kTorrentInfoHashBytes> info_hash{};
    std::array<std::uint8_t, kTorrentPeerIdBytes> peer_id{};
};

struct TorrentPeerMessage {
    bool keep_alive = false;
    std::uint8_t id = 0;
    std::vector<std::uint8_t> payload;
};

// Builds/parses the fixed 68-byte BitTorrent v1 peer-wire handshake.
// Parsing rejects the wrong protocol, wrong swarm, and self-connections.
std::vector<std::uint8_t> make_torrent_handshake(
    const std::array<std::uint8_t, kTorrentInfoHashBytes>& info_hash,
    const std::array<std::uint8_t, kTorrentPeerIdBytes>& peer_id);
bool parse_torrent_handshake(
    const std::uint8_t* bytes, std::size_t size,
    const std::array<std::uint8_t, kTorrentInfoHashBytes>& expected_info_hash,
    const std::array<std::uint8_t, kTorrentPeerIdBytes>& local_peer_id,
    TorrentPeerHandshake& out);

// Length-prefixed peer messages are incrementally decoded. A false return
// means malformed input or a frame larger than the hard protocol bound.
class TorrentPeerWireDecoder {
public:
    bool append(const std::uint8_t* bytes, std::size_t size);
    bool next(TorrentPeerMessage& out);
    void reset();
    std::size_t buffered_bytes() const { return buffer_.size() - offset_; }
private:
    std::vector<std::uint8_t> buffer_;
    std::size_t offset_ = 0;
};

// Encodes a standard peer-wire message (id + payload) or keep-alive.
bool make_torrent_peer_message(std::uint8_t id,
                               const std::vector<std::uint8_t>& payload,
                               std::vector<std::uint8_t>& out);
std::vector<std::uint8_t> make_torrent_keep_alive();
}
