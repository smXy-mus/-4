#pragma once
#include "torrent_metainfo.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hub {
// Secure multi-file payload storage. All torrent paths are resolved relative
// to one already-existing root directory; symlink traversal is rejected.
class MultiFileTorrentStorage {
public:
    MultiFileTorrentStorage() = default;
    ~MultiFileTorrentStorage();
    MultiFileTorrentStorage(const MultiFileTorrentStorage&) = delete;
    MultiFileTorrentStorage& operator=(const MultiFileTorrentStorage&) = delete;

    bool create(const std::string& root_directory, const TorrentMeta& meta);
    bool open_existing(const std::string& root_directory, const TorrentMeta& meta);
    bool write_piece(const TorrentMeta& meta, std::size_t piece_index,
                     const std::vector<std::uint8_t>& piece);
    bool read_piece(const TorrentMeta& meta, std::size_t piece_index,
                    std::vector<std::uint8_t>& piece) const;
    bool recheck(const TorrentMeta& meta, std::vector<std::uint8_t>& verified_bits) const;
    bool flush();
    void close();
    bool is_open() const { return root_fd_ >= 0; }

private:
    int root_fd_ = -1;
    std::vector<int> files_;
    std::uint64_t total_size_ = 0;
    std::uint32_t piece_length_ = 0;
    std::string info_hash_;
};
}
