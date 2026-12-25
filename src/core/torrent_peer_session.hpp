#pragma once
#include "torrent_metainfo.hpp"
#include "torrent_peer_wire.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

namespace hub {
enum class TorrentPeerEvent {
    none,
    ready,
    choked,
    unchoked,
    piece_verified,
    piece_rejected,
    protocol_error
};

// One bounded BitTorrent v1 peer transfer state machine. TCP framing and
// handshake bytes are supplied by the platform transport; verified pieces
// are returned to the caller for durable storage.
class TorrentPeerSession {
public:
    TorrentPeerSession(const TorrentMeta& meta,
                       const std::array<std::uint8_t, 20>& local_peer_id);
    bool make_handshake(std::vector<std::uint8_t>& out) const;
    bool accept_handshake(const std::uint8_t* bytes, std::size_t size);
    bool feed(const std::uint8_t* bytes, std::size_t size);
    bool next_outbound(std::vector<std::uint8_t>& bytes);
    TorrentPeerEvent process_next(std::size_t& piece_index,
                                  std::vector<std::uint8_t>& completed_piece);
    bool schedule_requests(const std::vector<std::uint8_t>& local_verified_bits,
                           std::size_t max_in_flight = 8);
    bool ready() const { return ready_; }
    bool choked() const { return remote_choking_; }
    std::size_t outstanding_requests() const { return outstanding_.size(); }
    std::size_t buffered_bytes() const { return decoder_.buffered_bytes(); }

private:
    struct Request { std::uint32_t begin = 0; std::uint32_t length = 0; };
    void reset_assembly();
    bool queue_message(std::uint8_t id, const std::vector<std::uint8_t>& payload);

    TorrentMeta meta_;
    std::array<std::uint8_t, 20> local_peer_id_{};
    std::array<std::uint8_t, 20> info_hash_{};
    TorrentPeerWireDecoder decoder_;
    std::deque<std::vector<std::uint8_t>> outbound_;
    std::vector<std::uint8_t> remote_bitfield_;
    bool remote_bitfield_received_ = false;
    bool ready_ = false;
    bool remote_choking_ = true;
    std::size_t next_piece_ = 0;
    std::size_t active_piece_ = static_cast<std::size_t>(-1);
    std::vector<std::uint8_t> piece_buffer_;
    std::vector<std::uint8_t> received_blocks_;
    std::vector<Request> outstanding_;
};
}
