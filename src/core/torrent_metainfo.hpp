#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hub {
struct TorrentFileEntry {
    // Relative path below the torrent root, using '/' separators.
    std::string path;
    std::uint64_t length = 0;
};

struct TorrentMeta {
    std::string name;
    std::vector<TorrentFileEntry> files;
    bool multi_file = false;
    std::vector<std::string> announce_urls;
    std::uint64_t total_size = 0;
    std::uint32_t piece_length = 0;
    std::vector<std::uint8_t> piece_hashes;
    std::string info_hash_hex;
};

// Parses bounded BitTorrent v1 single-file and multi-file metainfo. v2/hybrid
// torrents remain unsupported until their separate hashing rules are implemented.
bool parse_torrent_metainfo(const std::vector<std::uint8_t>& bytes,
                            TorrentMeta& out,
                            std::string* error = nullptr);

// Verify one complete v1 piece against its metainfo SHA-1 digest.
bool verify_torrent_piece(const TorrentMeta& meta, std::size_t piece_index,
                          const std::vector<std::uint8_t>& piece);
}
