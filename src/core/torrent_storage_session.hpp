#pragma once
#include "torrent_metainfo.hpp"
#include "verified_piece_file.hpp"
#include "multi_file_torrent_storage.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hub {
// Local storage lifecycle only; this class does not discover peers or transfer data.
class TorrentStorageSession {
public:
    bool create(const std::string& directory, const std::string& resume_path,
                const TorrentMeta& meta);
    bool recover(const std::string& payload_path, const std::string& resume_path,
                 const TorrentMeta& meta);
    bool create_multi(const std::string& root_directory, const std::string& resume_path,
                      const TorrentMeta& meta);
    bool recover_multi(const std::string& root_directory, const std::string& resume_path,
                       const TorrentMeta& meta);
    bool accept_piece(std::size_t index, const std::vector<std::uint8_t>& bytes);
    bool checkpoint();
    void close();
    bool is_open() const { return payload_.is_open() || multi_payload_.is_open(); }
    std::size_t verified_piece_count() const;
    const std::vector<std::uint8_t>& verified_bits() const { return verified_bits_; }
    const std::string& payload_path() const { return payload_.path(); }

private:
    TorrentMeta meta_;
    VerifiedPieceFile payload_;
    MultiFileTorrentStorage multi_payload_;
    std::string resume_path_;
    std::vector<std::uint8_t> verified_bits_;
};
}
