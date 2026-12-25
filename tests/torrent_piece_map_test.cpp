#include "torrent_piece_map.hpp"
#include <cassert>
#include <cstdint>
#include <vector>

int main() {
    hub::TorrentMeta meta;
    meta.total_size = 11;
    meta.piece_length = 4;
    meta.piece_hashes.resize(60); // three pieces
    meta.files = {{"alpha.bin", 3}, {"empty.dat", 0},
                  {"nested/beta.bin", 5}, {"gamma.bin", 3}};

    std::vector<hub::TorrentPieceFileSpan> spans;
    assert(hub::map_torrent_piece_files(meta, 0, spans));
    assert(spans.size() == 2);
    assert(spans[0].file_index == 0 && spans[0].file_offset == 0 &&
           spans[0].piece_offset == 0 && spans[0].length == 3);
    assert(spans[1].file_index == 2 && spans[1].file_offset == 0 &&
           spans[1].piece_offset == 3 && spans[1].length == 1);

    assert(hub::map_torrent_piece_files(meta, 1, spans));
    assert(spans.size() == 1);
    assert(spans[0].file_index == 2 && spans[0].file_offset == 1 &&
           spans[0].piece_offset == 0 && spans[0].length == 4);

    assert(hub::map_torrent_piece_files(meta, 2, spans));
    assert(spans.size() == 1);
    assert(spans[0].file_index == 3 && spans[0].file_offset == 0 &&
           spans[0].piece_offset == 0 && spans[0].length == 3);

    assert(!hub::map_torrent_piece_files(meta, 3, spans));
    assert(spans.empty());

    meta.total_size = 12; // inconsistent file table
    assert(!hub::map_torrent_piece_files(meta, 0, spans));
    assert(spans.empty());

    meta.total_size = 11;
    meta.piece_hashes.resize(40); // incomplete hash table for this payload
    assert(!hub::map_torrent_piece_files(meta, 0, spans));
    assert(spans.empty());
}
