#include "torrent_peer_wire.hpp"
#include <algorithm>
#include <cstring>
#include <limits>

namespace hub {
namespace {
constexpr std::uint8_t kProtocolLength = 19;
constexpr char kProtocol[] = "BitTorrent protocol";
std::uint32_t read_be32(const std::uint8_t* p) {
    return (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) |
           (std::uint32_t(p[2]) << 8) | std::uint32_t(p[3]);
}
void write_be32(std::uint8_t* p, std::uint32_t value) {
    p[0] = static_cast<std::uint8_t>(value >> 24);
    p[1] = static_cast<std::uint8_t>(value >> 16);
    p[2] = static_cast<std::uint8_t>(value >> 8);
    p[3] = static_cast<std::uint8_t>(value);
}
}
std::vector<std::uint8_t> make_torrent_handshake(
    const std::array<std::uint8_t, kTorrentInfoHashBytes>& info_hash,
    const std::array<std::uint8_t, kTorrentPeerIdBytes>& peer_id) {
    std::vector<std::uint8_t> out(kTorrentHandshakeBytes, 0);
    out[0] = kProtocolLength;
    std::memcpy(out.data() + 1, kProtocol, kProtocolLength);
    std::copy(info_hash.begin(), info_hash.end(), out.begin() + 28);
    std::copy(peer_id.begin(), peer_id.end(), out.begin() + 48);
    return out;
}
bool parse_torrent_handshake(
    const std::uint8_t* bytes, std::size_t size,
    const std::array<std::uint8_t, kTorrentInfoHashBytes>& expected_info_hash,
    const std::array<std::uint8_t, kTorrentPeerIdBytes>& local_peer_id,
    TorrentPeerHandshake& out) {
    if (!bytes || size != kTorrentHandshakeBytes || bytes[0] != kProtocolLength ||
        std::memcmp(bytes + 1, kProtocol, kProtocolLength) != 0) return false;
    TorrentPeerHandshake parsed;
    std::copy(bytes + 20, bytes + 28, parsed.reserved.begin());
    std::copy(bytes + 28, bytes + 48, parsed.info_hash.begin());
    std::copy(bytes + 48, bytes + 68, parsed.peer_id.begin());
    if (parsed.info_hash != expected_info_hash || parsed.peer_id == local_peer_id)
        return false;
    out = parsed;
    return true;
}
bool TorrentPeerWireDecoder::append(const std::uint8_t* bytes, std::size_t size) {
    if (size && !bytes) return false;
    const std::size_t buffered = buffered_bytes();
    if (size > kTorrentMaxPeerMessage + 4u ||
        buffered > kTorrentMaxPeerMessage + 4u - size) return false;
    if (offset_ && (offset_ >= buffer_.size() / 2u || buffer_.size() + size > kTorrentMaxPeerMessage + 4u)) {
        buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(offset_));
        offset_ = 0;
    }
    if (size) buffer_.insert(buffer_.end(), bytes, bytes + size);
    return true;
}
bool TorrentPeerWireDecoder::next(TorrentPeerMessage& out) {
    out = TorrentPeerMessage{};
    const std::size_t available = buffered_bytes();
    if (available < 4u) return false;
    const std::uint32_t length = read_be32(buffer_.data() + offset_);
    if (length > kTorrentMaxPeerMessage) {
        reset();
        return false;
    }
    if (available < std::size_t(length) + 4u) return false;
    if (length == 0) {
        out.keep_alive = true;
    } else {
        out.id = buffer_[offset_ + 4u];
        out.payload.assign(buffer_.begin() + static_cast<std::ptrdiff_t>(offset_ + 5u),
                           buffer_.begin() + static_cast<std::ptrdiff_t>(offset_ + 4u + length));
    }
    offset_ += 4u + length;
    if (offset_ == buffer_.size()) reset();
    return true;
}
void TorrentPeerWireDecoder::reset() {
    buffer_.clear();
    offset_ = 0;
}
bool make_torrent_peer_message(std::uint8_t id,
                               const std::vector<std::uint8_t>& payload,
                               std::vector<std::uint8_t>& out) {
    if (payload.size() > kTorrentMaxPeerMessage - 1u) return false;
    const std::uint32_t length = static_cast<std::uint32_t>(payload.size() + 1u);
    out.resize(5u + payload.size());
    write_be32(out.data(), length);
    out[4] = id;
    if (!payload.empty()) std::copy(payload.begin(), payload.end(), out.begin() + 5);
    return true;
}
std::vector<std::uint8_t> make_torrent_keep_alive() {
    return {0, 0, 0, 0};
}
}
