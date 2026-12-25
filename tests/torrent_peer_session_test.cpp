#include "torrent_peer_session.hpp"
#include <cassert>
#include <string>
#include <vector>

static std::vector<std::uint8_t> message(std::uint8_t id,const std::vector<std::uint8_t>& p) {
    std::vector<std::uint8_t> out;
    assert(hub::make_torrent_peer_message(id,p,out));
    return out;
}
static std::vector<std::uint8_t> bytes(const std::string& s) { return {s.begin(),s.end()}; }

int main() {
    hub::TorrentMeta meta;
    meta.total_size=4;
    meta.piece_length=4;
    const std::string hash("\x4a\xd5\x83\xaf\x22\xc2\xe7\xd4\x0c\x1c\x91\x6b\x29\x20\x29\x91\x55\xa4\x64\x64",20);
    meta.piece_hashes.assign(hash.begin(),hash.end());
    meta.info_hash_hex="0123456789abcdef0123456789abcdef01234567";

    std::array<std::uint8_t,20> local{},remote{},info{};
    local.fill(0x11); remote.fill(0x22);
    for(std::size_t i=0;i<20;++i) {
        const char a=meta.info_hash_hex[i*2],b=meta.info_hash_hex[i*2+1];
        auto digit=[](char c){return c<='9'?c-'0':c-'a'+10;};
        info[i]=static_cast<std::uint8_t>((digit(a)<<4)|digit(b));
    }
    hub::TorrentPeerSession peer(meta,local);
    std::vector<std::uint8_t> handshake;
    assert(peer.make_handshake(handshake) && handshake.size()==68);
    const auto remote_handshake=hub::make_torrent_handshake(info,remote);
    assert(peer.accept_handshake(remote_handshake.data(),remote_handshake.size()));
    assert(peer.ready());

    std::vector<std::uint8_t> outbound;
    assert(peer.next_outbound(outbound));
    hub::TorrentPeerWireDecoder outbound_decoder;
    assert(outbound_decoder.append(outbound.data(),outbound.size()));
    hub::TorrentPeerMessage decoded;
    assert(outbound_decoder.next(decoded) && decoded.id==2);

    const auto bitfield=message(5,{0x80});
    const auto unchoke=message(1,{});
    std::vector<std::uint8_t> incoming=bitfield;
    incoming.insert(incoming.end(),unchoke.begin(),unchoke.end());
    assert(peer.feed(incoming.data(),incoming.size()));
    std::size_t index=0;
    std::vector<std::uint8_t> piece;
    assert(peer.process_next(index,piece)==hub::TorrentPeerEvent::none);
    assert(peer.process_next(index,piece)==hub::TorrentPeerEvent::unchoked);
    assert(peer.schedule_requests({0},8));
    assert(peer.outstanding_requests()==1);
    assert(peer.next_outbound(outbound));
    outbound_decoder.reset();
    assert(outbound_decoder.append(outbound.data(),outbound.size()));
    assert(outbound_decoder.next(decoded) && decoded.id==6 && decoded.payload.size()==12);
    assert(decoded.payload[11]==4);

    std::vector<std::uint8_t> block(12,0);
    block[3]=0; block[7]=0; block[11]=0;
    const std::vector<std::uint8_t> good={'x','x','x','x'};
    block.insert(block.end(),good.begin(),good.end());
    const auto piece_message=message(7,block);
    assert(peer.feed(piece_message.data(),piece_message.size()));
    assert(peer.process_next(index,piece)==hub::TorrentPeerEvent::piece_verified);
    assert(index==0 && piece==good && peer.outstanding_requests()==0);
    assert(!peer.schedule_requests({1},8));

    // Reject invalid spare bits in a one-piece bitfield.
    hub::TorrentPeerSession malformed(meta,local);
    assert(malformed.accept_handshake(remote_handshake.data(),remote_handshake.size()));
    const auto bad_bitfield=message(5,{0x01});
    assert(malformed.feed(bad_bitfield.data(),bad_bitfield.size()));
    assert(malformed.process_next(index,piece)==hub::TorrentPeerEvent::protocol_error);

    // Self-connections are rejected by the handshake parser.
    const auto self_handshake=hub::make_torrent_handshake(info,local);
    hub::TorrentPeerSession self(meta,local);
    assert(!self.accept_handshake(self_handshake.data(),self_handshake.size()));
}
