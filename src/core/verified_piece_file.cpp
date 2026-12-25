#include "verified_piece_file.hpp"
#include "download.hpp"
#include <limits>

namespace hub {
namespace {
constexpr std::uint64_t kMaxStoredTorrentBytes = 8ull * 1024ull * 1024ull * 1024ull;
}

VerifiedPieceFile::~VerifiedPieceFile() { close(); }

bool VerifiedPieceFile::open(const std::string& directory, const TorrentMeta& meta) {
    close();
    if (directory.empty() || !safe_filename(meta.name) ||
        meta.total_size > kMaxStoredTorrentBytes ||
        meta.total_size > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max()) ||
        meta.piece_length == 0 || meta.piece_hashes.size() % 20u != 0) return false;

    std::string base = directory;
    if (base.back() != '/' && base.back() != '\\') base.push_back('/');
    const std::string target = base + meta.name;

    file_.open(target, std::ios::binary | std::ios::in | std::ios::out | std::ios::trunc);
    if (!file_) {
        file_.clear();
        file_.open(target, std::ios::binary | std::ios::out | std::ios::trunc);
        file_.close();
        file_.clear();
        file_.open(target, std::ios::binary | std::ios::in | std::ios::out);
    }
    if (!file_) {
        file_.clear();
        return false;
    }

    if (meta.total_size > 0) {
        file_.seekp(static_cast<std::streamoff>(meta.total_size - 1));
        const char zero = 0;
        file_.write(&zero, 1);
        file_.flush();
        if (!file_) {
            close();
            return false;
        }
    }
    path_ = target;
    total_size_ = meta.total_size;
    return true;
}

bool VerifiedPieceFile::write_piece(const TorrentMeta& meta, std::size_t piece_index,
                                    const std::vector<std::uint8_t>& piece) {
    if (!file_.is_open() || meta.name.empty() || meta.total_size != total_size_ ||
        !verify_torrent_piece(meta, piece_index, piece)) return false;
    const std::uint64_t offset = static_cast<std::uint64_t>(piece_index) * meta.piece_length;
    if (offset > total_size_ || piece.size() > total_size_ - offset ||
        offset > static_cast<std::uint64_t>(std::numeric_limits<std::streamoff>::max())) return false;
    file_.clear();
    file_.seekp(static_cast<std::streamoff>(offset));
    if (!file_) return false;
    if (!piece.empty()) file_.write(reinterpret_cast<const char*>(piece.data()),
                                    static_cast<std::streamsize>(piece.size()));
    return static_cast<bool>(file_);
}

bool VerifiedPieceFile::flush() {
    if (!file_.is_open()) return false;
    file_.flush();
    return static_cast<bool>(file_);
}

void VerifiedPieceFile::close() {
    if (file_.is_open()) file_.close();
    file_.clear();
    path_.clear();
    total_size_ = 0;
}
}
