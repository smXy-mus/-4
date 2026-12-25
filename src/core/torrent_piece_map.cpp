#include "torrent_piece_map.hpp"
#include <algorithm>
#include <limits>

namespace hub {
bool map_torrent_piece_files(const TorrentMeta& meta, std::size_t piece_index,
                             std::vector<TorrentPieceFileSpan>& spans) {
    spans.clear();
    if (meta.files.empty() || meta.total_size == 0 || meta.piece_length == 0 ||
        meta.piece_hashes.empty() || meta.piece_hashes.size() % 20u != 0)
        return false;

    std::uint64_t sum = 0;
    for (const auto& file : meta.files) {
        if (file.length > std::numeric_limits<std::uint64_t>::max() - sum)
            return false;
        sum += file.length;
    }
    if (sum != meta.total_size) return false;

    const std::size_t piece_count = meta.piece_hashes.size() / 20u;
    const std::uint64_t expected_piece_count =
        meta.total_size / meta.piece_length +
        ((meta.total_size % meta.piece_length) != 0u ? 1u : 0u);
    if (expected_piece_count != piece_count || piece_index >= piece_count ||
        piece_index > std::numeric_limits<std::uint64_t>::max() / meta.piece_length)
        return false;

    const std::uint64_t piece_start =
        static_cast<std::uint64_t>(piece_index) * meta.piece_length;
    if (piece_start >= meta.total_size) return false;
    const std::uint64_t piece_length =
        std::min<std::uint64_t>(meta.piece_length, meta.total_size - piece_start);
    const std::uint64_t piece_end = piece_start + piece_length;

    std::uint64_t file_start = 0;
    std::uint64_t covered = 0;
    for (std::size_t i = 0; i < meta.files.size(); ++i) {
        const std::uint64_t file_end = file_start + meta.files[i].length;
        const std::uint64_t begin = std::max(piece_start, file_start);
        const std::uint64_t end = std::min(piece_end, file_end);
        if (begin < end) {
            const std::uint64_t amount = end - begin;
            if (amount > std::numeric_limits<std::size_t>::max() ||
                begin - piece_start > std::numeric_limits<std::size_t>::max()) {
                spans.clear();
                return false;
            }
            spans.push_back({i, begin - file_start,
                             static_cast<std::size_t>(begin - piece_start),
                             static_cast<std::size_t>(amount)});
            covered += amount;
        }
        file_start = file_end;
        if (file_start >= piece_end) break;
    }
    if (covered != piece_length || spans.empty()) {
        spans.clear();
        return false;
    }
    return true;
}
}
