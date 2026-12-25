#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace hub {
class Ps4CatalogHttp;

// Outbound TCP transport for one BitTorrent peer. The shared network runtime
// must be initialized first; all I/O is bounded by socket send/receive timeouts.
class Ps4TorrentTcpPeer {
public:
    Ps4TorrentTcpPeer() = default;
    ~Ps4TorrentTcpPeer();
    Ps4TorrentTcpPeer(const Ps4TorrentTcpPeer&) = delete;
    Ps4TorrentTcpPeer& operator=(const Ps4TorrentTcpPeer&) = delete;

    bool connect(Ps4CatalogHttp& network, const std::string& host, std::uint16_t port);
    bool send_all(const std::uint8_t* bytes, std::size_t size);
    // Returns false on timeout, disconnect, or transport error.
    bool receive_some(std::uint8_t* buffer, std::size_t capacity, std::size_t& received);
    void close();
    bool is_open() const { return socket_id_ >= 0; }

private:
    int socket_id_ = -1;
};
}
