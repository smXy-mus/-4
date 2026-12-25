#include "torrent_metainfo.hpp"
#include <cassert>
#include <string>
#include <vector>

static std::vector<std::uint8_t> bytes(const std::string& s){return {s.begin(),s.end()};}
int main(){
    // info dictionary: length=4, name=demo.bin, piece length=4, one 20-byte hash.
    std::string hash("\x4a\xd5\x83\xaf\x22\xc2\xe7\xd4\x0c\x1c\x91\x6b\x29\x20\x29\x91\x55\xa4\x64\x64",20);
    std::string info="d6:lengthi4e4:name8:demo.bin12:piece lengthi4e6:pieces20:"+hash+"e";
    std::string torrent="d4:info"+info+"e";
    hub::TorrentMeta meta; std::string error;
    assert(hub::parse_torrent_metainfo(bytes(torrent),meta,&error));
    assert(meta.name=="demo.bin" && meta.total_size==4 && meta.piece_length==4 && !meta.multi_file);
    assert(meta.piece_hashes.size()==20 && meta.info_hash_hex=="4e348ea89cf9835c3f7eb450c931d9b3738ae8eb");
    const std::string tracker = "https://tracker.example/announce";
    const std::string tracked_torrent = "d8:announce" + std::to_string(tracker.size()) +
        ":" + tracker + "13:announce-listll" + std::to_string(tracker.size()) +
        ":" + tracker + "ee4:info" + info + "e";
    assert(hub::parse_torrent_metainfo(bytes(tracked_torrent),meta,&error));
    assert(meta.announce_urls.size()==1 && meta.announce_urls[0]==tracker);
    const std::string udp_tracker = "udp://tracker.example:80";
    const std::string udp_torrent = "d8:announce" + std::to_string(udp_tracker.size()) +
        ":" + udp_tracker + "4:info" + info + "e";
    assert(hub::parse_torrent_metainfo(bytes(udp_torrent),meta,&error));
    assert(meta.announce_urls.empty());
    std::vector<std::uint8_t> piece(4, 120);
    assert(hub::verify_torrent_piece(meta,0,piece));
    assert(!hub::verify_torrent_piece(meta,1,piece));
    auto bad=bytes(torrent); bad.pop_back();
    assert(!hub::parse_torrent_metainfo(bad,meta,&error));
    std::string unsafe="d4:infod6:lengthi4e4:name3:../12:piece lengthi4e6:pieces20:"+hash+"ee";
    assert(!hub::parse_torrent_metainfo(bytes(unsafe),meta,&error));
    std::string multi_info="d5:filesld6:lengthi2e4:pathl1:aee"
        "d6:lengthi2e4:pathl1:bee"
        "e4:name4:root12:piece lengthi4e6:pieces20:"+hash+"e";
    std::string multi="d4:info"+multi_info+"e";
    assert(hub::parse_torrent_metainfo(bytes(multi),meta,&error));
    assert(meta.name=="root" && meta.total_size==4 && meta.files.size()==2 && meta.multi_file);
    assert(meta.files[0].path=="a" && meta.files[0].length==2);
    assert(meta.files[1].path=="b" && meta.files[1].length==2);
    std::string one_file_multi_info="d5:filesld6:lengthi4e4:pathl3:sub4:fileee"
        "e4:name4:root12:piece lengthi4e6:pieces20:"+hash+"e";
    std::string one_file_multi="d4:info"+one_file_multi_info+"e";
    assert(hub::parse_torrent_metainfo(bytes(one_file_multi),meta,&error));
    assert(meta.multi_file && meta.files.size()==1 && meta.files[0].path=="sub/file");
    std::string unsafe_multi_info="d5:filesld6:lengthi2e4:pathl2:..ee"
        "e4:name4:root12:piece lengthi4e6:pieces20:"+hash+"e";
    assert(!hub::parse_torrent_metainfo(bytes("d4:info"+unsafe_multi_info+"e"),meta,&error));
    std::string collision_info="d5:filesld6:lengthi1e4:pathl1:aee"
        "d6:lengthi1e4:pathl1:a1:bee"
        "e4:name4:root12:piece lengthi2e6:pieces20:"+hash+"e";
    assert(!hub::parse_torrent_metainfo(bytes("d4:info"+collision_info+"e"),meta,&error));
    std::vector<std::uint8_t> huge(2u*1024u*1024u+1u,'x');
    assert(!hub::parse_torrent_metainfo(huge,meta,&error));
}
