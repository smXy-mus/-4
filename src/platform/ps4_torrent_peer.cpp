#include "ps4_torrent_peer.hpp"
#include "ps4_catalog_http.hpp"
#include <array>
#include <memory>

namespace hub {
bool Ps4TorrentPeerConnection::connect(
    Ps4CatalogHttp& network, const std::string& host, std::uint16_t port,
    const TorrentMeta& meta, const std::array<std::uint8_t,20>& local_peer_id) {
    close();
    session_.reset(new TorrentPeerSession(meta,local_peer_id));
    if(!transport_.connect(network,host,port)) { close(); return false; }
    std::vector<std::uint8_t> handshake;
    if(!session_->make_handshake(handshake)||!transport_.send_all(handshake.data(),handshake.size())) {
        close(); return false;
    }
    std::array<std::uint8_t,kTorrentHandshakeBytes> remote{};
    std::size_t received=0;
    while(received<remote.size()) {
        std::size_t count=0;
        if(!transport_.receive_some(remote.data()+received,remote.size()-received,count)||count==0) {
            close(); return false;
        }
        received+=count;
    }
    if(!session_->accept_handshake(remote.data(),remote.size())||!flush_outbound()) {
        close(); return false;
    }
    return true;
}

bool Ps4TorrentPeerConnection::flush_outbound() {
    std::vector<std::uint8_t> bytes;
    while(session_ && session_->next_outbound(bytes)) {
        if(!transport_.send_all(bytes.data(),bytes.size())) return false;
    }
    return true;
}

TorrentPeerEvent Ps4TorrentPeerConnection::process_buffered(
    std::size_t& piece_index,std::vector<std::uint8_t>& completed_piece) {
    if(!session_) return TorrentPeerEvent::protocol_error;
    for(std::size_t i=0;i<32u;++i) {
        const std::size_t before=session_->buffered_bytes();
        const auto event=session_->process_next(piece_index,completed_piece);
        if(event==TorrentPeerEvent::piece_verified ||
           event==TorrentPeerEvent::piece_rejected ||
           event==TorrentPeerEvent::protocol_error) return event;
        if(session_->buffered_bytes()==before) break;
    }
    return TorrentPeerEvent::none;
}

TorrentPeerEvent Ps4TorrentPeerConnection::pump(
    const std::vector<std::uint8_t>& local_verified_bits,
    std::size_t& piece_index,std::vector<std::uint8_t>& completed_piece) {
    piece_index=static_cast<std::size_t>(-1);
    completed_piece.clear();
    if(!is_open()) return TorrentPeerEvent::protocol_error;

    auto event=process_buffered(piece_index,completed_piece);
    if(event==TorrentPeerEvent::protocol_error) { close(); return event; }
    if(event==TorrentPeerEvent::piece_verified||event==TorrentPeerEvent::piece_rejected) return event;

    session_->schedule_requests(local_verified_bits,8);
    if(!flush_outbound()) { close(); return TorrentPeerEvent::protocol_error; }

    std::array<std::uint8_t,64u*1024u> buffer{};
    std::size_t received=0;
    if(!transport_.receive_some(buffer.data(),buffer.size(),received)||
       !session_->feed(buffer.data(),received)) {
        close();
        return TorrentPeerEvent::protocol_error;
    }
    event=process_buffered(piece_index,completed_piece);
    if(event==TorrentPeerEvent::protocol_error) { close(); return event; }
    if(event==TorrentPeerEvent::piece_verified||event==TorrentPeerEvent::piece_rejected) return event;

    session_->schedule_requests(local_verified_bits,8);
    if(!flush_outbound()) { close(); return TorrentPeerEvent::protocol_error; }
    return event;
}

void Ps4TorrentPeerConnection::close() {
    transport_.close();
    session_.reset();
}
}
