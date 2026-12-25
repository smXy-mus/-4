#include "torrent_storage_session.hpp"
#include "torrent_resume.hpp"
#include <algorithm>

namespace hub {
bool TorrentStorageSession::create(const std::string& directory,
                                   const std::string& resume_path,
                                   const TorrentMeta& meta) {
    close();
    if (resume_path.empty() || !payload_.open(directory, meta)) return false;
    meta_ = meta;
    resume_path_ = resume_path;
    verified_bits_.assign((meta_.piece_hashes.size() / 20u + 7u) / 8u, 0);
    return true;
}

bool TorrentStorageSession::recover(const std::string& payload_path,
                                    const std::string& resume_path,
                                    const TorrentMeta& meta) {
    close();
    if (resume_path.empty() || !payload_.open_existing(payload_path, meta)) return false;
    meta_ = meta;
    resume_path_ = resume_path;
    std::vector<std::uint8_t> hints;
    // A missing or invalid sidecar does not make verified payload bytes unusable.
    // The full disk recheck below is authoritative in either case.
    load_torrent_resume(resume_path_, meta_, hints);
    if (!payload_.recheck(meta_, verified_bits_)) {
        close();
        return false;
    }
    return true;
}

bool TorrentStorageSession::accept_piece(std::size_t index,
                                         const std::vector<std::uint8_t>& bytes) {
    if (!payload_.is_open() || !payload_.write_piece(meta_, index, bytes)) return false;
    if (index / 8u >= verified_bits_.size()) return false;
    verified_bits_[index / 8u] |= static_cast<std::uint8_t>(1u << (index % 8u));
    return true;
}

bool TorrentStorageSession::checkpoint() {
    if (!payload_.is_open() || !payload_.flush()) return false;
    if (!payload_.recheck(meta_, verified_bits_)) return false;
    return save_torrent_resume(resume_path_, meta_, verified_bits_);
}

std::size_t TorrentStorageSession::verified_piece_count() const {
    std::size_t count = 0;
    for (std::uint8_t byte : verified_bits_)
        for (unsigned bit = 0; bit < 8; ++bit)
            count += (byte >> bit) & 1u;
    return count;
}

void TorrentStorageSession::close() {
    payload_.close();
    meta_ = TorrentMeta{};
    resume_path_.clear();
    verified_bits_.clear();
}
}
