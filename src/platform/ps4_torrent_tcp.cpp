#include "ps4_torrent_tcp.hpp"
#include "ps4_catalog_http.hpp"
#include <orbis/Net.h>
#include <algorithm>
#include <cstring>
#include <sys/socket.h>
#include <sys/time.h>

namespace hub {
namespace {
constexpr int kTimeoutSeconds = 10;
bool set_socket_timeouts(int socket_id) {
    timeval timeout{};
    timeout.tv_sec = kTimeoutSeconds;
    timeout.tv_usec = 0;
    return sceNetSetsockopt(socket_id, SOL_SOCKET, SO_RCVTIMEO,
                            &timeout, sizeof(timeout)) >= 0 &&
           sceNetSetsockopt(socket_id, SOL_SOCKET, SO_SNDTIMEO,
                            &timeout, sizeof(timeout)) >= 0;
}
}
Ps4TorrentTcpPeer::~Ps4TorrentTcpPeer() { close(); }

bool Ps4TorrentTcpPeer::connect(Ps4CatalogHttp& network,
                                const std::string& host, std::uint16_t port) {
    close();
    if (host.empty() || host.size() > 253 || port == 0 || !network.initialize() ||
        network.network_pool_id() < 0) return false;

    const OrbisNetId resolver = sceNetResolverCreate(
        "GameHubTorrentResolver", network.network_pool_id(), 0);
    if (resolver < 0) return false;
    OrbisNetInAddr address{};
    const int resolved = sceNetResolverStartNtoa(
        resolver, host.c_str(), &address, kTimeoutSeconds * 1000, 2, 0);
    sceNetResolverDestroy(resolver);
    if (resolved < 0) return false;

    OrbisNetSockaddr peer_address{};
    peer_address.len = sizeof(peer_address);
    peer_address.sa_family = ORBIS_NET_AF_INET;
    const std::uint16_t network_port = sceNetHtons(port);
    std::memcpy(peer_address.sa_data, &network_port, sizeof(network_port));
    std::memcpy(peer_address.sa_data + 2, &address.s_addr, sizeof(address.s_addr));

    const OrbisNetId socket = sceNetSocket(
        "GameHubTorrentPeer", ORBIS_NET_AF_INET, ORBIS_NET_SOCK_STREAM, 0);
    if (socket < 0) return false;
    if (!set_socket_timeouts(socket) ||
        sceNetConnect(socket, &peer_address, sizeof(peer_address)) < 0) {
        sceNetSocketClose(socket);
        return false;
    }
    socket_id_ = socket;
    return true;
}

bool Ps4TorrentTcpPeer::send_all(const std::uint8_t* bytes, std::size_t size) {
    if (socket_id_ < 0 || (size && !bytes)) return false;
    std::size_t sent = 0;
    while (sent < size) {
        const std::size_t chunk = std::min<std::size_t>(
            size - sent, static_cast<std::size_t>(64u * 1024u));
        const int result = sceNetSend(socket_id_, bytes + sent, chunk, 0);
        if (result <= 0) return false;
        sent += static_cast<std::size_t>(result);
    }
    return true;
}

bool Ps4TorrentTcpPeer::receive_some(std::uint8_t* buffer, std::size_t capacity,
                                     std::size_t& received) {
    received = 0;
    if (socket_id_ < 0 || !buffer || capacity == 0) return false;
    const std::size_t chunk = std::min<std::size_t>(capacity, 64u * 1024u);
    const int result = sceNetRecv(socket_id_, buffer, chunk, 0);
    if (result <= 0) return false;
    received = static_cast<std::size_t>(result);
    return true;
}

void Ps4TorrentTcpPeer::close() {
    if (socket_id_ >= 0) sceNetSocketClose(socket_id_);
    socket_id_ = -1;
}
}
