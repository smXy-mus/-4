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
    assert(meta.name=="demo.bin" && meta.total_size==4 && meta.piece_length==4);
    assert(meta.piece_hashes.size()==20 && meta.info_hash_hex=="4e348ea89cf9835c3f7eb450c931d9b3738ae8eb");
    std::vector<std::uint8_t> piece(4, 120);
    assert(hub::verify_torrent_piece(meta,0,piece));
    assert(!hub::verify_torrent_piece(meta,1,piece));
    auto bad=bytes(torrent); bad.pop_back();
    assert(!hub::parse_torrent_metainfo(bad,meta,&error));
    std::string unsafe="d4:infod6:lengthi4e4:name3:../12:piece lengthi4e6:pieces20:"+hash+"ee";
    assert(!hub::parse_torrent_metainfo(bytes(unsafe),meta,&error));
    std::string multi="d4:infod5:fileslee";
    assert(!hub::parse_torrent_metainfo(bytes(multi),meta,&error));
    std::vector<std::uint8_t> huge(2u*1024u*1024u+1u,'x');
    assert(!hub::parse_torrent_metainfo(huge,meta,&error));
}
