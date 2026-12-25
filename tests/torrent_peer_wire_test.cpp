#include "torrent_peer_wire.hpp"
#include <array>
#include <cassert>
#include <cstdint>
#include <vector>

int main() {
    std::array<std::uint8_t,20> hash{}, local{}, remote{};
    for (std::size_t i=0;i<hash.size();++i) {
        hash[i]=static_cast<std::uint8_t>(i+1);
        local[i]=static_cast<std::uint8_t>(0x40+i);
        remote[i]=static_cast<std::uint8_t>(0x70+i);
    }
    const auto handshake=hub::make_torrent_handshake(hash,local);
    assert(handshake.size()==68 && handshake[0]==19);
    auto remote_handshake=hub::make_torrent_handshake(hash,remote);
    hub::TorrentPeerHandshake parsed;
    assert(hub::parse_torrent_handshake(remote_handshake.data(),remote_handshake.size(),hash,local,parsed));
    assert(parsed.peer_id==remote && parsed.info_hash==hash);
    assert(!hub::parse_torrent_handshake(remote_handshake.data(),remote_handshake.size(),hash,remote,parsed));
    auto wrong=remote_handshake; wrong[28]^=1;
    assert(!hub::parse_torrent_handshake(wrong.data(),wrong.size(),hash,local,parsed));
    wrong=remote_handshake; wrong[1]='X';
    assert(!hub::parse_torrent_handshake(wrong.data(),wrong.size(),hash,local,parsed));

    hub::TorrentPeerWireDecoder decoder;
    std::vector<std::uint8_t> payload{0,0,0,3,7,8,9}, frame;
    assert(hub::make_torrent_peer_message(5,payload,frame));
    assert(decoder.append(frame.data(),2));
    hub::TorrentPeerMessage message;
    assert(!decoder.next(message));
    assert(decoder.append(frame.data()+2,frame.size()-2));
    assert(decoder.next(message) && !message.keep_alive && message.id==5 && message.payload==payload);
    auto keep=hub::make_torrent_keep_alive();
    assert(decoder.append(keep.data(),keep.size()));
    assert(decoder.next(message) && message.keep_alive);
    std::uint8_t oversized[]{0,2,0,1};
    assert(decoder.append(oversized,sizeof(oversized)));
    assert(!decoder.next(message) && decoder.buffered_bytes()==0);
    assert(!hub::make_torrent_peer_message(7,std::vector<std::uint8_t>(hub::kTorrentMaxPeerMessage,0),frame));
}
