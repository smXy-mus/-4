#include "multi_file_torrent_storage.hpp"
#include "torrent_piece_map.hpp"
#include "download.hpp"
#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <limits>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace hub {
namespace {
constexpr std::uint64_t kMaxStoredTorrentBytes = 8ull * 1024ull * 1024ull * 1024ull;
bool valid_layout(const TorrentMeta& meta) {
    if (meta.files.empty() || meta.files.size() > 4096 || meta.total_size == 0 ||
        meta.total_size > kMaxStoredTorrentBytes || meta.piece_length == 0 ||
        meta.piece_hashes.empty() || meta.piece_hashes.size() % 20u != 0) return false;
    std::uint64_t total = 0;
    for (const auto& file : meta.files) {
        if (file.path.empty() || file.path.front() == '/' || file.path.back() == '/' ||
            file.path.find("//") != std::string::npos ||
            file.length > std::numeric_limits<std::uint64_t>::max() - total)
            return false;
        total += file.length;
        std::size_t start = 0;
        while (start < file.path.size()) {
            const auto slash = file.path.find('/', start);
            const auto end = slash == std::string::npos ? file.path.size() : slash;
            const std::string component = file.path.substr(start, end - start);
            if (!safe_filename(component)) return false;
            start = end + 1;
        }
    }
    const std::uint64_t expected = total / meta.piece_length +
        ((total % meta.piece_length) != 0u ? 1u : 0u);
    return total == meta.total_size && expected == meta.piece_hashes.size() / 20u;
}

bool open_parent(int root_fd, const std::string& relative, bool create_dirs,
                 int& parent_fd, std::string& leaf) {
    parent_fd = -1;
    leaf.clear();
    int current = ::dup(root_fd);
    if (current < 0) return false;
    std::size_t start = 0;
    for (;;) {
        const auto slash = relative.find('/', start);
        if (slash == std::string::npos) {
            leaf = relative.substr(start);
            if (!safe_filename(leaf)) { ::close(current); return false; }
            parent_fd = current;
            return true;
        }
        const std::string component = relative.substr(start, slash - start);
        if (!safe_filename(component)) { ::close(current); return false; }
        if (create_dirs) {
            if (::mkdirat(current, component.c_str(), 0700) == 0) {
                if (::fsync(current) != 0) { ::close(current); return false; }
            } else if (errno != EEXIST) {
                ::close(current);
                return false;
            }
        }
        int flags = O_RDONLY;
#ifdef O_DIRECTORY
        flags |= O_DIRECTORY;
#endif
#ifdef O_NOFOLLOW
        flags |= O_NOFOLLOW;
#endif
#ifdef O_CLOEXEC
        flags |= O_CLOEXEC;
#endif
        const int next = ::openat(current, component.c_str(), flags);
        ::close(current);
        if (next < 0) return false;
        struct stat st {};
        if (::fstat(next, &st) != 0 || !S_ISDIR(st.st_mode)) {
            ::close(next);
            return false;
        }
        current = next;
        start = slash + 1;
        if (start >= relative.size()) { ::close(current); return false; }
    }
}
bool write_at(int fd, const std::uint8_t* data, std::size_t size, std::uint64_t offset) {
    std::size_t done = 0;
    while (done < size) {
        const auto n = ::pwrite(fd, data + done, size - done,
                                static_cast<off_t>(offset + done));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        done += static_cast<std::size_t>(n);
    }
    return true;
}
bool read_at(int fd, std::uint8_t* data, std::size_t size, std::uint64_t offset) {
    std::size_t done = 0;
    while (done < size) {
        const auto n = ::pread(fd, data + done, size - done,
                               static_cast<off_t>(offset + done));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        done += static_cast<std::size_t>(n);
    }
    return true;
}
}
MultiFileTorrentStorage::~MultiFileTorrentStorage() { close(); }

bool MultiFileTorrentStorage::create(const std::string& root_directory, const TorrentMeta& meta) {
    close();
    if (root_directory.empty() || !valid_layout(meta)) return false;
    int flags = O_RDONLY;
#ifdef O_DIRECTORY
    flags |= O_DIRECTORY;
#endif
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    root_fd_ = ::open(root_directory.c_str(), flags);
    if (root_fd_ < 0) return false;
    files_.reserve(meta.files.size());
    for (const auto& entry : meta.files) {
        int parent = -1;
        std::string leaf;
        if (!open_parent(root_fd_, entry.path, true, parent, leaf)) { close(); return false; }
        int file_flags = O_CREAT | O_EXCL | O_RDWR;
#ifdef O_NOFOLLOW
        file_flags |= O_NOFOLLOW;
#endif
#ifdef O_CLOEXEC
        file_flags |= O_CLOEXEC;
#endif
        int fd = ::openat(parent, leaf.c_str(), file_flags, 0600);
        bool created = fd >= 0;
        if (fd < 0 && errno == EEXIST) {
            // Recover a partially-created multi-file payload without truncating
            // files that were already created by an earlier interrupted run.
            int existing_flags = O_RDWR;
#ifdef O_NOFOLLOW
            existing_flags |= O_NOFOLLOW;
#endif
#ifdef O_CLOEXEC
            existing_flags |= O_CLOEXEC;
#endif
            fd = ::openat(parent, leaf.c_str(), existing_flags);
            struct stat existing_info {};
            if (fd >= 0 && (::fstat(fd, &existing_info) != 0 ||
                !S_ISREG(existing_info.st_mode) ||
                existing_info.st_size != static_cast<off_t>(entry.length))) {
                ::close(fd);
                fd = -1;
            }
        }
        const bool parent_synced = fd >= 0 && (!created || ::fsync(parent) == 0);
        ::close(parent);
        if (fd < 0 || !parent_synced) {
            if (fd >= 0) ::close(fd);
            close();
            return false;
        }
        if (created &&
            (entry.length > static_cast<std::uint64_t>(std::numeric_limits<off_t>::max()) ||
             ::ftruncate(fd, static_cast<off_t>(entry.length)) != 0)) {
            ::close(fd); close(); return false;
        }
        files_.push_back(fd);
    }
    total_size_ = meta.total_size;
    piece_length_ = meta.piece_length;
    info_hash_ = meta.info_hash_hex;
    return true;
}

bool MultiFileTorrentStorage::open_existing(const std::string& root_directory, const TorrentMeta& meta) {
    close();
    if (root_directory.empty() || !valid_layout(meta)) return false;
    int flags = O_RDONLY;
#ifdef O_DIRECTORY
    flags |= O_DIRECTORY;
#endif
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    root_fd_ = ::open(root_directory.c_str(), flags);
    if (root_fd_ < 0) return false;
    files_.reserve(meta.files.size());
    for (const auto& entry : meta.files) {
        int parent = -1;
        std::string leaf;
        if (!open_parent(root_fd_, entry.path, false, parent, leaf)) { close(); return false; }
        int file_flags = O_RDWR;
#ifdef O_NOFOLLOW
        file_flags |= O_NOFOLLOW;
#endif
#ifdef O_CLOEXEC
        file_flags |= O_CLOEXEC;
#endif
        const int fd = ::openat(parent, leaf.c_str(), file_flags);
        ::close(parent);
        if (fd < 0) { close(); return false; }
        struct stat st {};
        if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) ||
            st.st_size != static_cast<off_t>(entry.length)) {
            ::close(fd); close(); return false;
        }
        files_.push_back(fd);
    }
    total_size_ = meta.total_size;
    piece_length_ = meta.piece_length;
    info_hash_ = meta.info_hash_hex;
    return true;
}

bool MultiFileTorrentStorage::write_piece(const TorrentMeta& meta, std::size_t index,
                                          const std::vector<std::uint8_t>& piece) {
    if (!is_open() || meta.total_size != total_size_ || meta.piece_length != piece_length_ ||
        meta.info_hash_hex != info_hash_ || files_.size() != meta.files.size() ||
        !verify_torrent_piece(meta, index, piece)) return false;
    std::vector<TorrentPieceFileSpan> spans;
    if (!map_torrent_piece_files(meta, index, spans)) return false;
    for (const auto& span : spans) {
        if (span.file_index >= files_.size() ||
            !write_at(files_[span.file_index], piece.data() + span.piece_offset,
                      span.length, span.file_offset)) return false;
    }
    return true;
}

bool MultiFileTorrentStorage::read_piece(const TorrentMeta& meta, std::size_t index,
                                         std::vector<std::uint8_t>& piece) const {
    piece.clear();
    if (!is_open() || meta.total_size != total_size_ || meta.piece_length != piece_length_ ||
        meta.info_hash_hex != info_hash_ || files_.size() != meta.files.size()) return false;
    std::vector<TorrentPieceFileSpan> spans;
    if (!map_torrent_piece_files(meta, index, spans)) return false;
    const std::uint64_t start = static_cast<std::uint64_t>(index) * meta.piece_length;
    const std::size_t length = static_cast<std::size_t>(
        std::min<std::uint64_t>(meta.piece_length, meta.total_size - start));
    piece.assign(length, 0);
    for (const auto& span : spans) {
        if (span.file_index >= files_.size() ||
            !read_at(files_[span.file_index], piece.data() + span.piece_offset,
                     span.length, span.file_offset)) { piece.clear(); return false; }
    }
    return true;
}

bool MultiFileTorrentStorage::recheck(const TorrentMeta& meta,
                                      std::vector<std::uint8_t>& bits) const {
    bits.clear();
    if (!is_open() || meta.total_size != total_size_ || meta.piece_length != piece_length_ ||
        meta.info_hash_hex != info_hash_ || files_.size() != meta.files.size()) return false;
    const std::size_t count = meta.piece_hashes.size() / 20u;
    bits.assign((count + 7u) / 8u, 0);
    for (std::size_t i = 0; i < count; ++i) {
        std::vector<std::uint8_t> piece;
        if (!read_piece(meta, i, piece)) return false;
        if (verify_torrent_piece(meta, i, piece))
            bits[i / 8u] |= static_cast<std::uint8_t>(1u << (i % 8u));
    }
    return true;
}

bool MultiFileTorrentStorage::flush() {
    if (!is_open()) return false;
    for (int fd : files_) if (::fsync(fd) != 0) return false;
    return ::fsync(root_fd_) == 0;
}

void MultiFileTorrentStorage::close() {
    for (int fd : files_) if (fd >= 0) ::close(fd);
    files_.clear();
    if (root_fd_ >= 0) ::close(root_fd_);
    root_fd_ = -1;
    total_size_ = 0;
    piece_length_ = 0;
    info_hash_.clear();
}
}
