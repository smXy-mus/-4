#include "verified_piece_file.hpp"
#include "download.hpp"
#include <cerrno>
#include <fcntl.h>
#include <limits>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>

namespace hub {
namespace {
constexpr std::uint64_t kMaxStoredTorrentBytes = 8ull * 1024ull * 1024ull * 1024ull;
}

VerifiedPieceFile::~VerifiedPieceFile() { close(); }

bool VerifiedPieceFile::open(const std::string& directory, const TorrentMeta& meta) {
    close();
    if (directory.empty() || meta.files.size() != 1 || !safe_filename(meta.name) ||
        meta.total_size > kMaxStoredTorrentBytes ||
        meta.total_size > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max()) ||
        meta.piece_length == 0 || meta.piece_hashes.empty() ||
        meta.piece_hashes.size() % 20u != 0) return false;

    std::string base = directory;
    if (base.back() != '/') base.push_back('/');
    const std::string target = base + meta.name;
    // A new torrent must never silently truncate an existing file or follow
    // a symlink planted at the target path. Existing downloads use open_existing().
    int flags = O_CREAT | O_EXCL | O_RDWR;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    const int fd = ::open(target.c_str(), flags, 0600);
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

bool VerifiedPieceFile::open_existing(const std::string& path, const TorrentMeta& meta) {
    close();
    if (path.empty() || meta.files.size() != 1 || meta.total_size > kMaxStoredTorrentBytes ||
        meta.total_size > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max()) ||
        meta.piece_length == 0 || meta.piece_hashes.empty() ||
        meta.piece_hashes.size() % 20u != 0) return false;
    int flags = O_RDWR;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    const int fd = ::open(path.c_str(), flags);
    if (fd < 0) return false;
    struct stat st {};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) ||
        st.st_size != static_cast<off_t>(meta.total_size)) {
        ::close(fd);
        return false;
    }
    fd_ = fd;
    path_ = path;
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

bool VerifiedPieceFile::read_piece(const TorrentMeta& meta, std::size_t piece_index,
                                   std::vector<std::uint8_t>& piece) const {
    piece.clear();
    if (fd_ < 0 || meta.total_size != total_size_ || meta.piece_length == 0 ||
        meta.piece_hashes.size() % 20u != 0 ||
        piece_index >= meta.piece_hashes.size() / 20u ||
        piece_index > std::numeric_limits<std::uint64_t>::max() / meta.piece_length) return false;
    const std::uint64_t offset = static_cast<std::uint64_t>(piece_index) * meta.piece_length;
    if (offset >= total_size_ || offset > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max())) return false;
    const std::uint64_t remaining = total_size_ - offset;
    const std::size_t expected = static_cast<std::size_t>(
        std::min<std::uint64_t>(meta.piece_length, remaining));
    piece.resize(expected);
    std::size_t read = 0;
    while (read < expected) {
        const auto n = ::pread(fd_, piece.data() + read, expected - read,
                               static_cast<off_t>(offset + read));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { piece.clear(); return false; }
        read += static_cast<std::size_t>(n);
    }
    return true;
}

bool VerifiedPieceFile::recheck(const TorrentMeta& meta,
                                std::vector<std::uint8_t>& verified_bits) const {
    verified_bits.clear();
    if (fd_ < 0 || meta.total_size != total_size_ || meta.piece_length == 0 ||
        meta.piece_hashes.empty() || meta.piece_hashes.size() % 20u != 0) return false;
    const std::size_t count = meta.piece_hashes.size() / 20u;
    verified_bits.assign((count + 7u) / 8u, 0);
    for (std::size_t i = 0; i < count; ++i) {
        std::vector<std::uint8_t> piece;
        if (!read_piece(meta, i, piece)) return false;
        if (verify_torrent_piece(meta, i, piece))
            verified_bits[i / 8u] |= static_cast<std::uint8_t>(1u << (i % 8u));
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
