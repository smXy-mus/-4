#pragma once
#include "torrent_metainfo.hpp"
#include <fstream>
#include <string>

namespace hub {
// A single-file sink that writes only pieces whose v1 SHA-1 matches metainfo.
// The destination directory must already exist and be writable.
class VerifiedPieceFile {
public:
    VerifiedPieceFile() = default;
    ~VerifiedPieceFile();
    VerifiedPieceFile(const VerifiedPieceFile&) = delete;
    VerifiedPieceFile& operator=(const VerifiedPieceFile&) = delete;

    bool open(const std::string& directory, const TorrentMeta& meta);
    bool write_piece(const TorrentMeta& meta, std::size_t piece_index,
                     const std::vector<std::uint8_t>& piece);
    bool flush();
    void close();
    bool is_open() const { return file_.is_open(); }
    const std::string& path() const { return path_; }

private:
    std::fstream file_;
    std::string path_;
    std::uint64_t total_size_ = 0;
};
}
