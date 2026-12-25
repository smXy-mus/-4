#pragma once
#include "ps4_torrent_tcp.hpp"
#include "../core/torrent_peer_session.hpp"
#include <array>
#include <cstddef>
#include <memory>
#include <cstdint>
#include <string>
#include <vector>

namespace hub {
class Ps4CatalogHttp;

// Connects the PS4 TCP transport to the tested peer-wire state machine.
// A verified piece is returned to the caller; this class never marks disk
// data complete and never bypasses the storage layer's SHA-1 check.
class Ps4TorrentPeerConnection {
public:
    bool connect(Ps4CatalogHttp& network, const std::string& host, std::uint16_t port,
                 const TorrentMeta& meta,
                 const std::array<std::uint8_t,20>& local_peer_id);
    TorrentPeerEvent pump(const std::vector<std::uint8_t>& local_verified_bits,
                          std::size_t& piece_index,
                          std::vector<std::uint8_t>& completed_piece);
    void close();
    bool is_open() const { return transport_.is_open() && session_ != nullptr; }

private:
    bool flush_outbound();
    TorrentPeerEvent process_buffered(std::size_t& piece_index,
                                      std::vector<std::uint8_t>& completed_piece);
    Ps4TorrentTcpPeer transport_;
    std::unique_ptr<TorrentPeerSession> session_;
};
}
