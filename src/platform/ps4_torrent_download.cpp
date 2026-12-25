#include "ps4_torrent_download.hpp"
#include "ps4_catalog_http.hpp"
#include "ps4_torrent_peer.hpp"
#include "../core/torrent_tracker.hpp"
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace hub {
namespace {
bool decode_info_hash(const std::string& hex,std::array<std::uint8_t,20>& out) {
    if(hex.size()!=40) return false;
    auto digit=[](char c)->int {
        if(c>='0'&&c<='9') return c-'0';
        if(c>='a'&&c<='f') return c-'a'+10;
        if(c>='A'&&c<='F') return c-'A'+10;
        return -1;
    };
    for(std::size_t i=0;i<20;++i) {
        const int hi=digit(hex[i*2]),lo=digit(hex[i*2+1]);
        if(hi<0||lo<0) return false;
        out[i]=static_cast<std::uint8_t>((hi<<4)|lo);
    }
    return true;
}
std::string ipv4_text(const std::array<std::uint8_t,4>& ip) {
    return std::to_string(ip[0])+"."+std::to_string(ip[1])+"."+
           std::to_string(ip[2])+"."+std::to_string(ip[3]);
}
void set_error(std::string* error,const char* value) { if(error)*error=value; }
}
bool Ps4TorrentDownloadWorker::download_one_piece(
    Ps4CatalogHttp& network,const TorrentMeta& meta,TorrentStorageSession& storage,
    const std::array<std::uint8_t,20>& local_peer_id,std::string* error) {
    if(error) error->clear();
    if(!storage.is_open()||meta.announce_urls.empty()||meta.total_size==0||
       meta.piece_length==0||meta.piece_hashes.empty()) {
        set_error(error,"storage or tracker metadata unavailable");
        return false;
    }
    std::array<std::uint8_t,20> info_hash{};
    if(!decode_info_hash(meta.info_hash_hex,info_hash)) {
        set_error(error,"invalid torrent info hash");
        return false;
    }
    const auto& bits=storage.verified_bits();
    const std::size_t piece_count=meta.piece_hashes.size()/20u;
    std::uint64_t verified_bytes=0;
    for(std::size_t i=0;i<piece_count;++i) {
        if(i/8u<bits.size()&&(bits[i/8u]&(1u<<(i%8u)))) {
            const std::uint64_t offset=static_cast<std::uint64_t>(i)*meta.piece_length;
            verified_bytes+=std::min<std::uint64_t>(meta.piece_length,meta.total_size-offset);
        }
    }
    if(verified_bytes>=meta.total_size) {
        set_error(error,"torrent already complete");
        return false;
    }
    const std::uint64_t left=meta.total_size-verified_bytes;
    constexpr std::uint16_t kAnnouncePort=0; // zero advertises that this client has no inbound listener yet
    std::size_t trackers_tried=0;
    for(const auto& tracker:meta.announce_urls) {
        if(trackers_tried++>=8u) break;
        std::string url;
        if(!build_torrent_tracker_announce_url(tracker,info_hash,local_peer_id,
             kAnnouncePort,0,verified_bytes,left,!started_announced_,url)) continue;
        std::string response_body;
        if(!network.fetch(url,256u*1024u,response_body)) continue;
        std::vector<std::uint8_t> response_bytes(response_body.begin(),response_body.end());
        TorrentTrackerResponse response;
        if(!parse_torrent_tracker_response(response_bytes,response,nullptr)) continue;
        started_announced_=true;
        const std::size_t peer_limit=std::min<std::size_t>(response.peers.size(),4u);
        for(std::size_t p=0;p<peer_limit;++p) {
            const auto& candidate=response.peers[p];
            Ps4TorrentPeerConnection peer;
            if(!peer.connect(network,ipv4_text(candidate.address),candidate.port,meta,local_peer_id))
                continue;
            bool peer_done=false;
            for(unsigned attempt=0;attempt<3u;++attempt) {
                std::size_t piece_index=static_cast<std::size_t>(-1);
                std::vector<std::uint8_t> piece;
                const auto event=peer.pump(storage.verified_bits(),piece_index,piece);
                if(event==TorrentPeerEvent::piece_verified) {
                    if(!storage.accept_piece(piece_index,piece)||!storage.checkpoint()) {
                        set_error(error,"verified piece could not be committed to storage");
                        peer.close();
                        return false;
                    }
                    peer_done=true;
                    break;
                }
                if(event==TorrentPeerEvent::protocol_error||event==TorrentPeerEvent::piece_rejected)
                    break;
            }
            peer.close();
            if(peer_done) return true;
        }
    }
    set_error(error,"no tracker peer supplied a verified piece");
    return false;
}
}
