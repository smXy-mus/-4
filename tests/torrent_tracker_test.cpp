#include "torrent_tracker.hpp"
#include <cassert>
#include <string>
#include <vector>

static std::vector<std::uint8_t> bytes(const std::string& s) { return {s.begin(), s.end()}; }

int main() {
    std::array<std::uint8_t,20> hash{}, peer{};
    for (std::size_t i=0;i<20;++i) { hash[i]=static_cast<std::uint8_t>(i); peer[i]=static_cast<std::uint8_t>(0xA0+i); }
    std::string url;
    assert(hub::build_torrent_tracker_announce_url("https://tracker.example/announce",hash,peer,
        6881,12,34,56,true,url));
    assert(url.find("info_hash=%00%01%02") != std::string::npos);
    assert(url.find("peer_id=%A0%A1") != std::string::npos);
    assert(url.find("event=started") != std::string::npos);
    assert(hub::build_torrent_tracker_announce_url("https://tracker.example/announce",hash,peer,
        0,0,0,56,false,url));
    assert(url.find("&port=0") != std::string::npos);
    assert(!hub::build_torrent_tracker_announce_url("file:///etc/passwd",hash,peer,6881,0,0,0,false,url));
    assert(!hub::build_torrent_tracker_announce_url("https://tracker.example/a#frag",hash,peer,6881,0,0,0,false,url));

    // One compact IPv4 peer: 1.2.3.4:6881
    const std::string response = "d8:completei7e10:incompletei9e8:intervali1800e5:peers6:";
    const std::string compact("\x01\x02\x03\x04\x1A\xE1",6);
    hub::TorrentTrackerResponse parsed;
    std::string error;
    assert(hub::parse_torrent_tracker_response(bytes(response + compact + "e"),parsed,&error));
    assert(parsed.interval==1800 && parsed.complete==7 && parsed.incomplete==9);
    assert(parsed.peers.size()==1);
    assert(parsed.peers[0].address[0]==1 && parsed.peers[0].address[3]==4);
    assert(parsed.peers[0].port==6881);

    // Non-compact BEP 3 peer dictionaries are also accepted when a tracker
    // ignores compact=1. IPv4 entries are retained; unsupported addresses
    // are skipped rather than misinterpreted as raw address bytes.
    const std::string dictionary_peers =
        "d8:intervali1800e5:peersld2:ip7:1.2.3.44:porti6881eeee";
    assert(hub::parse_torrent_tracker_response(bytes(dictionary_peers),parsed,&error));
    assert(parsed.peers.size()==1);
    assert(parsed.peers[0].address[0]==1 && parsed.peers[0].address[3]==4);
    assert(parsed.peers[0].port==6881);
    const std::string unsupported_peer =
        "d8:intervali1800e5:peersld2:ip11:2001:db8::14:porti6881eeee";
    assert(hub::parse_torrent_tracker_response(bytes(unsupported_peer),parsed,&error));
    assert(parsed.peers.empty());

    assert(!hub::parse_torrent_tracker_response(bytes("d8:intervali0e5:peers0:e"),parsed));
    assert(!hub::parse_torrent_tracker_response(bytes("d8:intervali1800e5:peers5:abcdee"),parsed));
    assert(!hub::parse_torrent_tracker_response(bytes("d14:failure reason6:deniede"),parsed));
    assert(!hub::parse_torrent_tracker_response(bytes("d8:intervali01800e5:peers0:e"),parsed));
    assert(!hub::parse_torrent_tracker_response(bytes("d8:intervali1800e8:intervali1800e5:peers0:e"),parsed));
}
