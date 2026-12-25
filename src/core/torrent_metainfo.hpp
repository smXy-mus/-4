#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hub {
struct TorrentMeta {
    std::string name;
    std::uint64_t total_size = 0;
    std::uint32_t piece_length = 0;
    std::vector<std::uint8_t> piece_hashes;
    std::string info_hash_hex;
};

// Parses bounded BitTorrent v1, single-file metainfo. Multi-file and v2
// torrents are rejected until their path and hashing rules are implemented.
bool parse_torrent_metainfo(const std::vector<std::uint8_t>& bytes,
                            TorrentMeta& out,
                            std::string* error = nullptr);

// Verify one complete v1 piece against its metainfo SHA-1 digest.
bool verify_torrent_piece(const TorrentMeta& meta, std::size_t piece_index,
                          const std::vector<std::uint8_t>& piece);
}
