#pragma once
#include "torrent_metainfo.hpp"
#include <string>
#include <vector>

namespace hub {
// Writes only complete v1 pieces that pass their metainfo SHA-1 check.
class VerifiedPieceFile {
public:
    VerifiedPieceFile() = default;
    ~VerifiedPieceFile();
    VerifiedPieceFile(const VerifiedPieceFile&) = delete;
    VerifiedPieceFile& operator=(const VerifiedPieceFile&) = delete;

    bool open(const std::string& directory, const TorrentMeta& meta);
    // Opens an existing payload without truncation for restart recovery.
    bool open_existing(const std::string& path, const TorrentMeta& meta);
    bool write_piece(const TorrentMeta& meta, std::size_t piece_index,
                     const std::vector<std::uint8_t>& piece);
    bool read_piece(const TorrentMeta& meta, std::size_t piece_index,
                    std::vector<std::uint8_t>& piece) const;
    // Re-hashes every piece from disk. The returned byte vector is a verified
    // bitfield; persisted resume bits must never be trusted without this pass.
    bool recheck(const TorrentMeta& meta, std::vector<std::uint8_t>& verified_bits) const;
    bool flush();
    void close();
    bool is_open() const { return fd_ >= 0; }
    const std::string& path() const { return path_; }

private:
    int fd_ = -1;
    std::string path_;
    std::uint64_t total_size_ = 0;
};
}
