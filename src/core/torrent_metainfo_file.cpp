#include "torrent_metainfo_file.hpp"
#include <cerrno>
#include <cstdint>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace hub {
namespace {
constexpr std::size_t kMaxMetainfoBytes = 2u * 1024u * 1024u;
void fail(std::string* error, const char* message) { if (error) *error = message; }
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
