#include "torrent_resume.hpp"
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <cstdio>
#include <limits>
#include <string>

namespace hub {
namespace {
constexpr char kMagic[8] = {'H','U','B','R','S','M','1','\0'};
constexpr std::size_t kHeaderSize = 64;
constexpr std::size_t kMaxPieces = 100000;

void put_u32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v >> 24));
    out.push_back(static_cast<std::uint8_t>(v >> 16));
    out.push_back(static_cast<std::uint8_t>(v >> 8));
    out.push_back(static_cast<std::uint8_t>(v));
}
void put_u64(std::vector<std::uint8_t>& out, std::uint64_t v) {
    for (int shift = 56; shift >= 0; shift -= 8)
        out.push_back(static_cast<std::uint8_t>(v >> shift));
}
std::uint32_t get_u32(const std::uint8_t* p) {
    return (static_cast<std::uint32_t>(p[0]) << 24) |
           (static_cast<std::uint32_t>(p[1]) << 16) |
           (static_cast<std::uint32_t>(p[2]) << 8) | p[3];
}
std::uint64_t get_u64(const std::uint8_t* p) {
    std::uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v = (v << 8) | p[i];
    return v;
}
std::uint32_t crc32(const std::uint8_t* data, std::size_t size) {
    std::uint32_t crc = 0xffffffffu;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}
bool write_all(int fd, const std::uint8_t* data, std::size_t size) {
    std::size_t done = 0;
    while (done < size) {
        const auto n = ::write(fd, data + done, size - done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        done += static_cast<std::size_t>(n);
    }
    return true;
}
bool valid_meta(const TorrentMeta& meta, std::size_t& count, std::size_t& bytes) {
    if (meta.info_hash_hex.size() != 40 || meta.piece_hashes.empty() ||
        meta.piece_hashes.size() % 20u != 0) return false;
    count = meta.piece_hashes.size() / 20u;
    if (count == 0 || count > kMaxPieces) return false;
    bytes = (count + 7u) / 8u;
    for (char c : meta.info_hash_hex)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}
}

bool save_torrent_resume(const std::string& path, const TorrentMeta& meta,
                         const std::vector<std::uint8_t>& verified_bits) {
    std::size_t count = 0, bit_bytes = 0;
    if (path.empty() || !valid_meta(meta, count, bit_bytes) ||
        verified_bits.size() != bit_bytes) return false;
    if ((count % 8u) != 0u) {
        const std::uint8_t allowed = static_cast<std::uint8_t>((1u << (count % 8u)) - 1u);
        if ((verified_bits.back() & static_cast<std::uint8_t>(~allowed)) != 0) return false;
    }

    std::vector<std::uint8_t> data;
    data.reserve(kHeaderSize + bit_bytes + 4u);
    data.insert(data.end(), kMagic, kMagic + sizeof(kMagic));
    for (std::size_t i = 0; i < 40; ++i)
        data.push_back(static_cast<std::uint8_t>(meta.info_hash_hex[i]));
    put_u64(data, meta.total_size);
    put_u32(data, meta.piece_length);
    put_u32(data, static_cast<std::uint32_t>(count));
    data.insert(data.end(), verified_bits.begin(), verified_bits.end());
    put_u32(data, crc32(data.data(), data.size()));

    // Never truncate a predictable temporary path: it could be a symlink to
    // an unrelated file. A process-specific O_EXCL name makes collisions fail
    // closed; O_NOFOLLOW adds defense in depth where the platform supports it.
    const std::string temporary = path + ".tmp-" + std::to_string(::getpid());
    int flags = O_CREAT | O_EXCL | O_WRONLY;
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    const int fd = ::open(temporary.c_str(), flags, 0600);
    if (fd < 0) return false;
    const bool ok = write_all(fd, data.data(), data.size()) && ::fsync(fd) == 0;
    const int close_result = ::close(fd);
    if (!ok || close_result != 0 || ::rename(temporary.c_str(), path.c_str()) != 0) {
        ::unlink(temporary.c_str());
        return false;
    }

    // Persist the directory entry update as well as the file contents.
    const auto slash = path.find_last_of('/');
    const std::string directory = slash == std::string::npos ? "." :
        (slash == 0 ? "/" : path.substr(0, slash));
    int dir_flags = O_RDONLY;
#ifdef O_DIRECTORY
    dir_flags |= O_DIRECTORY;
#endif
#ifdef O_CLOEXEC
    dir_flags |= O_CLOEXEC;
#endif
    const int dir_fd = ::open(directory.c_str(), dir_flags);
    if (dir_fd < 0) return false;
    const bool directory_synced = ::fsync(dir_fd) == 0;
    const int dir_close = ::close(dir_fd);
    return directory_synced && dir_close == 0;
}

bool load_torrent_resume(const std::string& path, const TorrentMeta& meta,
                         std::vector<std::uint8_t>& resume_hints) {
    resume_hints.clear();
    std::size_t count = 0, bit_bytes = 0;
    if (path.empty() || !valid_meta(meta, count, bit_bytes)) return false;
    int flags = O_RDONLY;
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    const int fd = ::open(path.c_str(), flags);
    if (fd < 0) return false;
    struct stat st {};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) ||
        st.st_size != static_cast<off_t>(kHeaderSize + bit_bytes + 4u)) {
        ::close(fd);
        return false;
    }
    std::vector<std::uint8_t> data(static_cast<std::size_t>(st.st_size));
    std::size_t done = 0;
    while (done < data.size()) {
        const auto n = ::read(fd, data.data() + done, data.size() - done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { ::close(fd); return false; }
        done += static_cast<std::size_t>(n);
    }
    if (::close(fd) != 0) return false;

    for (std::size_t i = 0; i < sizeof(kMagic); ++i)
        if (data[i] != static_cast<std::uint8_t>(kMagic[i])) return false;
    for (std::size_t i = 0; i < 40; ++i)
        if (data[8 + i] != static_cast<std::uint8_t>(meta.info_hash_hex[i])) return false;
    if (get_u64(data.data() + 48) != meta.total_size ||
        get_u32(data.data() + 56) != meta.piece_length ||
        get_u32(data.data() + 60) != count ||
        get_u32(data.data() + kHeaderSize + bit_bytes) != crc32(data.data(), kHeaderSize + bit_bytes))
        return false;

    resume_hints.assign(data.begin() + static_cast<std::ptrdiff_t>(kHeaderSize),
                        data.begin() + static_cast<std::ptrdiff_t>(kHeaderSize + bit_bytes));
    if ((count % 8u) != 0u) {
        const std::uint8_t allowed = static_cast<std::uint8_t>((1u << (count % 8u)) - 1u);
        if ((resume_hints.back() & static_cast<std::uint8_t>(~allowed)) != 0) {
            resume_hints.clear();
            return false;
        }
    }
    return true;
}
}
