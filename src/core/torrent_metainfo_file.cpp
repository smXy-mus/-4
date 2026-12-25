#include "torrent_metainfo_file.hpp"
#include <cerrno>
#include <cstdint>
#include <fcntl.h>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace hub {
namespace {
constexpr std::size_t kMaxMetainfoBytes = 2u * 1024u * 1024u;
void fail(std::string* error, const char* message) { if (error) *error = message; }
bool write_all(int fd, const std::vector<std::uint8_t>& bytes) {
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        const auto count = ::write(fd, bytes.data() + offset, bytes.size() - offset);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) return false;
        offset += static_cast<std::size_t>(count);
    }
    return true;
}

bool import_torrent_metainfo_file(const std::string& source_path,
                                  const std::string& destination_directory,
                                  TorrentMeta& out, std::string& stored_path,
                                  std::string* error) {
    stored_path.clear();
    if (error) error->clear();
    TorrentMeta parsed;
    if (!load_torrent_metainfo_file(source_path, parsed, error)) return false;
    if (destination_directory.empty() || destination_directory.size() > 3500u) {
        fail(error, "invalid torrent storage directory");
        return false;
    }
    const std::string destination = destination_directory + "/" + parsed.info_hash_hex + ".torrent";
    TorrentMeta existing;
    if (::access(destination.c_str(), F_OK) == 0) {
        if (!load_torrent_metainfo_file(destination, existing, nullptr) ||
            existing.info_hash_hex != parsed.info_hash_hex) {
            fail(error, "hash-addressed torrent entry already exists but is invalid");
            return false;
        }
        out = std::move(existing);
        stored_path = destination;
        return true;
    }

    int flags = O_RDONLY;
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    const int input = ::open(source_path.c_str(), flags);
    if (input < 0) { fail(error, "cannot reopen source torrent"); return false; }
    struct stat source_info {};
    if (::fstat(input, &source_info) != 0 || !S_ISREG(source_info.st_mode) ||
        source_info.st_size <= 0 ||
        static_cast<std::uint64_t>(source_info.st_size) > kMaxMetainfoBytes) {
        ::close(input);
        fail(error, "source torrent changed during import");
        return false;
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(source_info.st_size));
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        const auto count = ::read(input, bytes.data() + offset, bytes.size() - offset);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) { ::close(input); fail(error, "source torrent read failed"); return false; }
        offset += static_cast<std::size_t>(count);
    }
    std::uint8_t extra = 0;
    ssize_t tail;
    do { tail = ::read(input, &extra, 1); } while (tail < 0 && errno == EINTR);
    const int input_close = ::close(input);
    TorrentMeta copied;
    if (tail != 0 || input_close != 0 ||
        !parse_torrent_metainfo(bytes, copied, error) ||
        copied.info_hash_hex != parsed.info_hash_hex) {
        fail(error, "source torrent changed during import");
        return false;
    }

    int output_flags = O_WRONLY | O_CREAT | O_EXCL;
#ifdef O_CLOEXEC
    output_flags |= O_CLOEXEC;
#endif
#ifdef O_NOFOLLOW
    output_flags |= O_NOFOLLOW;
#endif
    const int output = ::open(destination.c_str(), output_flags, 0600);
    if (output < 0) {
        // A concurrent importer may have won the create race. Reuse only if
        // its completed file parses to the same info hash.
        if (errno == EEXIST && load_torrent_metainfo_file(destination, existing, nullptr) &&
            existing.info_hash_hex == parsed.info_hash_hex) {
            out = std::move(existing);
            stored_path = destination;
            return true;
        }
        fail(error, "cannot create imported torrent entry");
        return false;
    }
    bool ok = write_all(output, bytes);
    if (ok && ::fsync(output) != 0) ok = false;
    const int close_result = ::close(output);
    if (!ok || close_result != 0) {
        ::unlink(destination.c_str());
        fail(error, "cannot commit imported torrent entry");
        return false;
    }
    out = std::move(parsed);
    stored_path = destination;
    return true;
}
}

bool load_torrent_metainfo_file(const std::string& path, TorrentMeta& out, std::string* error) {
    if (error) error->clear();
    if (path.empty() || path.size() > 4096u) { fail(error, "invalid torrent file path"); return false; }
    int flags = O_RDONLY;
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    const int fd = ::open(path.c_str(), flags);
    if (fd < 0) { fail(error, "cannot open torrent file"); return false; }
    struct stat info {};
    if (::fstat(fd, &info) != 0 || !S_ISREG(info.st_mode) || info.st_size <= 0 ||
        static_cast<std::uint64_t>(info.st_size) > kMaxMetainfoBytes) {
        ::close(fd); fail(error, "torrent file type or size is invalid"); return false;
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(info.st_size));
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        const auto count = ::read(fd, bytes.data() + offset, bytes.size() - offset);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) { ::close(fd); fail(error, "torrent file read failed"); return false; }
        offset += static_cast<std::size_t>(count);
    }
    std::uint8_t extra = 0;
    ssize_t tail;
    do { tail = ::read(fd, &extra, 1); } while (tail < 0 && errno == EINTR);
    const int close_result = ::close(fd);
    if (tail != 0 || close_result != 0) { fail(error, "torrent file changed or close failed"); return false; }
    TorrentMeta parsed;
    if (!parse_torrent_metainfo(bytes, parsed, error)) return false;
    out = std::move(parsed);
    return true;
}
}
