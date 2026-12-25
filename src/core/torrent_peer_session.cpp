#include "torrent_peer_session.hpp"
#include <algorithm>
#include <limits>

namespace hub {
namespace {
constexpr std::size_t kBlockBytes = 16u * 1024u;
constexpr std::size_t kMaxInFlight = 8u;
bool parse_hash(const std::string& hex, std::array<std::uint8_t,20>& out) {
    if (hex.size() != 40) return false;
    auto digit=[](char c)->int {
        if(c>='0'&&c<='9') return c-'0';
        if(c>='a'&&c<='f') return c-'a'+10;
        if(c>='A'&&c<='F') return c-'A'+10;
        return -1;
    };
    for(std::size_t i=0;i<20;++i) {
        const int hi=digit(hex[i*2]), lo=digit(hex[i*2+1]);
        if(hi<0||lo<0) return false;
        out[i]=static_cast<std::uint8_t>((hi<<4)|lo);
    }
    return true;
}
std::uint32_t read_be32(const std::uint8_t* p) {
    return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|
           (std::uint32_t(p[2])<<8)|std::uint32_t(p[3]);
}
void write_be32(std::uint8_t* p,std::uint32_t v) {
    p[0]=static_cast<std::uint8_t>(v>>24);
    p[1]=static_cast<std::uint8_t>(v>>16);
    p[2]=static_cast<std::uint8_t>(v>>8);
    p[3]=static_cast<std::uint8_t>(v);
}
}
TorrentPeerSession::TorrentPeerSession(const TorrentMeta& meta,
                                       const std::array<std::uint8_t,20>& local_peer_id)
    : meta_(meta), local_peer_id_(local_peer_id) {
    parse_hash(meta_.info_hash_hex, info_hash_);
    const std::size_t pieces=meta_.piece_hashes.size()/20u;
    remote_bitfield_.assign((pieces+7u)/8u,0);
}

bool TorrentPeerSession::make_handshake(std::vector<std::uint8_t>& out) const {
    if (meta_.info_hash_hex.size()!=40 || meta_.piece_hashes.empty() ||
        meta_.piece_hashes.size()%20u!=0) return false;
    out=make_torrent_handshake(info_hash_,local_peer_id_);
    return out.size()==kTorrentHandshakeBytes;
}

bool TorrentPeerSession::accept_handshake(const std::uint8_t* bytes,std::size_t size) {
    if(ready_) return false;
    TorrentPeerHandshake parsed;
    if(!parse_torrent_handshake(bytes,size,info_hash_,local_peer_id_,parsed)) return false;
    ready_=true;
    return queue_message(2,{});
}

bool TorrentPeerSession::feed(const std::uint8_t* bytes,std::size_t size) {
    return ready_ && decoder_.append(bytes,size);
}

bool TorrentPeerSession::queue_message(std::uint8_t id,const std::vector<std::uint8_t>& payload) {
    std::vector<std::uint8_t> encoded;
    if(!make_torrent_peer_message(id,payload,encoded)) return false;
    outbound_.push_back(std::move(encoded));
    return true;
}

bool TorrentPeerSession::next_outbound(std::vector<std::uint8_t>& bytes) {
    bytes.clear();
    if(outbound_.empty()) return false;
    bytes=std::move(outbound_.front());
    outbound_.pop_front();
    return true;
}

void TorrentPeerSession::reset_assembly() {
    active_piece_=static_cast<std::size_t>(-1);
    piece_buffer_.clear();
    received_blocks_.clear();
    outstanding_.clear();
}

TorrentPeerEvent TorrentPeerSession::process_next(std::size_t& piece_index,
                                                   std::vector<std::uint8_t>& completed_piece) {
    piece_index=static_cast<std::size_t>(-1);
    completed_piece.clear();
    TorrentPeerMessage message;
    if(!decoder_.next(message)) return TorrentPeerEvent::none;
    if(message.keep_alive) return TorrentPeerEvent::none;
    const std::size_t piece_count=meta_.piece_hashes.size()/20u;
    switch(message.id) {
    case 0:
        if(!message.payload.empty()) return TorrentPeerEvent::protocol_error;
        remote_choking_=true;
        reset_assembly();
        return TorrentPeerEvent::choked;
    case 1:
        if(!message.payload.empty()) return TorrentPeerEvent::protocol_error;
        remote_choking_=false;
        return TorrentPeerEvent::unchoked;
    case 4: {
        if(message.payload.size()!=4u) return TorrentPeerEvent::protocol_error;
        const std::uint32_t index=read_be32(message.payload.data());
        if(index>=piece_count) return TorrentPeerEvent::protocol_error;
        remote_bitfield_[index/8u]|=static_cast<std::uint8_t>(0x80u>>(index%8u));
        return TorrentPeerEvent::none;
    }
    case 5: {
        const std::size_t expected=(piece_count+7u)/8u;
        if(remote_bitfield_received_||message.payload.size()!=expected)
            return TorrentPeerEvent::protocol_error;
        if(piece_count%8u) {
            const std::uint8_t allowed=static_cast<std::uint8_t>(0xffu<<(8u-(piece_count%8u)));
            if((message.payload.back()&static_cast<std::uint8_t>(~allowed))!=0)
                return TorrentPeerEvent::protocol_error;
        }
        remote_bitfield_=std::move(message.payload);
        remote_bitfield_received_=true;
        return TorrentPeerEvent::none;
    }
    case 7: {
        if(message.payload.size()<9u) return TorrentPeerEvent::protocol_error;
        const std::uint32_t index=read_be32(message.payload.data());
        const std::uint32_t begin=read_be32(message.payload.data()+4);
        const std::size_t length=message.payload.size()-8u;
        if(active_piece_==static_cast<std::size_t>(-1) || index!=active_piece_ ||
           begin%kBlockBytes!=0 || begin>=piece_buffer_.size()) return TorrentPeerEvent::protocol_error;
        const auto request=std::find_if(outstanding_.begin(),outstanding_.end(),
            [&](const Request& r){return r.begin==begin && r.length==length;});
        if(request==outstanding_.end()) return TorrentPeerEvent::protocol_error;
        if(length!=request->length || length>piece_buffer_.size()-begin)
            return TorrentPeerEvent::protocol_error;
        std::copy(message.payload.begin()+8,message.payload.end(),piece_buffer_.begin()+begin);
        const std::size_t block=begin/kBlockBytes;
        if(block>=received_blocks_.size()||received_blocks_[block])
            return TorrentPeerEvent::protocol_error;
        received_blocks_[block]=1;
        outstanding_.erase(request);
        if(std::find(received_blocks_.begin(),received_blocks_.end(),0)!=received_blocks_.end())
            return TorrentPeerEvent::none;
        const std::size_t finished=active_piece_;
        if(!verify_torrent_piece(meta_,finished,piece_buffer_)) {
            reset_assembly();
            return TorrentPeerEvent::piece_rejected;
        }
        piece_index=finished;
        completed_piece=std::move(piece_buffer_);
        reset_assembly();
        next_piece_=(finished+1u)%piece_count;
        return TorrentPeerEvent::piece_verified;
    }
    case 2:
    case 3:
        if(!message.payload.empty()) return TorrentPeerEvent::protocol_error;
        return TorrentPeerEvent::none;
    default:
        // Extension and optional messages are ignored after framing validation.
        return TorrentPeerEvent::none;
    }
}

bool TorrentPeerSession::schedule_requests(const std::vector<std::uint8_t>& local_bits,
                                           std::size_t max_in_flight) {
    if(!ready_||remote_choking_||max_in_flight==0||max_in_flight>kMaxInFlight)
        return false;
    const std::size_t count=meta_.piece_hashes.size()/20u;
    if(local_bits.size()!=(count+7u)/8u) return false;
    if(active_piece_==static_cast<std::size_t>(-1)) {
        bool found=false;
        for(std::size_t n=0;n<count;++n) {
            const std::size_t i=(next_piece_+n)%count;
            const bool local=(local_bits[i/8u]&(1u<<(i%8u)))!=0;
            const bool remote=(remote_bitfield_[i/8u]&(0x80u>>(i%8u)))!=0;
            if(!local&&remote) { active_piece_=i; found=true; break; }
        }
        if(!found) return false;
        const std::uint64_t offset=static_cast<std::uint64_t>(active_piece_)*meta_.piece_length;
        const std::size_t length=static_cast<std::size_t>(
            std::min<std::uint64_t>(meta_.piece_length,meta_.total_size-offset));
        if(length==0||length>16u*1024u*1024u) { reset_assembly(); return false; }
        piece_buffer_.assign(length,0);
        received_blocks_.assign((length+kBlockBytes-1u)/kBlockBytes,0);
    }
    while(outstanding_.size()<max_in_flight) {
        std::size_t block=0;
        while(block<received_blocks_.size() &&
              (received_blocks_[block] ||
               std::any_of(outstanding_.begin(),outstanding_.end(),
                   [&](const Request& r){return r.begin==block*kBlockBytes;}))) ++block;
        if(block>=received_blocks_.size()) break;
        const std::size_t begin=block*kBlockBytes;
        const std::size_t length=std::min(kBlockBytes,piece_buffer_.size()-begin);
        std::vector<std::uint8_t> payload(12);
        write_be32(payload.data(),static_cast<std::uint32_t>(active_piece_));
        write_be32(payload.data()+4,static_cast<std::uint32_t>(begin));
        write_be32(payload.data()+8,static_cast<std::uint32_t>(length));
        if(!queue_message(6,payload)) return false;
        outstanding_.push_back({static_cast<std::uint32_t>(begin),static_cast<std::uint32_t>(length)});
    }
    return !outstanding_.empty() || active_piece_!=static_cast<std::size_t>(-1);
}
}
