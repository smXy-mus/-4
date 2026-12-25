#include "verified_piece_file.hpp"
#include "download.hpp"
#include <cerrno>
#include <fcntl.h>
#include <limits>
#include <sys/types.h>
#include <unistd.h>

namespace hub {
namespace {
constexpr std::uint64_t kMaxStoredTorrentBytes = 8ull * 1024ull * 1024ull * 1024ull;
}

VerifiedPieceFile::~VerifiedPieceFile() { close(); }

bool VerifiedPieceFile::open(const std::string& directory, const TorrentMeta& meta) {
    close();
    if (directory.empty() || !safe_filename(meta.name) ||
        meta.total_size > kMaxStoredTorrentBytes ||
        meta.total_size > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max()) ||
        meta.piece_length == 0 || meta.piece_hashes.empty() ||
        meta.piece_hashes.size() % 20u != 0) return false;

    std::string base = directory;
    if (base.back() != '/') base.push_back('/');
    const std::string target = base + meta.name;
    const int fd = ::open(target.c_str(), O_CREAT | O_TRUNC | O_RDWR, 0600);
    if (fd < 0) return false;
    if (::ftruncate(fd, static_cast<off_t>(meta.total_size)) != 0) {
        ::close(fd);
        ::unlink(target.c_str());
        return false;
    }
    fd_ = fd;
    path_ = target;
    total_size_ = meta.total_size;
    return true;
}

bool VerifiedPieceFile::write_piece(const TorrentMeta& meta, std::size_t piece_index,
                                    const std::vector<std::uint8_t>& piece) {
    if (fd_ < 0 || meta.total_size != total_size_ ||
        !verify_torrent_piece(meta, piece_index, piece)) return false;
    if (piece_index > std::numeric_limits<std::uint64_t>::max() / meta.piece_length) return false;
    const std::uint64_t offset = static_cast<std::uint64_t>(piece_index) * meta.piece_length;
    if (offset > total_size_ || piece.size() > total_size_ - offset ||
        offset > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max())) return false;

    std::size_t written = 0;
    while (written < piece.size()) {
        const auto n = ::pwrite(fd_, piece.data() + written, piece.size() - written,
                                static_cast<off_t>(offset + written));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        written += static_cast<std::size_t>(n);
    }
    return true;
}

bool VerifiedPieceFile::flush() {
    return fd_ >= 0 && ::fsync(fd_) == 0;
}

void VerifiedPieceFile::close() {
    if (fd_ >= 0) ::close(fd_);
    fd_ = -1;
    path_.clear();
    total_size_ = 0;
}
}
