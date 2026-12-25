#pragma once
#include "torrent_metainfo.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace hub {
// A contiguous slice of a torrent piece that belongs to one payload file.
struct TorrentPieceFileSpan {
    std::size_t file_index = 0;
    std::uint64_t file_offset = 0;
    std::size_t piece_offset = 0;
    std::size_t length = 0;
};

// Maps a v1 piece in the concatenated multi-file byte stream onto file slices.
// Zero-length files produce no spans. The output is cleared on every failure.
bool map_torrent_piece_files(const TorrentMeta& meta, std::size_t piece_index,
                             std::vector<TorrentPieceFileSpan>& spans);
}
