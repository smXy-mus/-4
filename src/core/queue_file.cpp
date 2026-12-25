#include "queue_file.hpp"
#include "queue_store.hpp"
#include <cerrno>
#include <cstdio>
#include <string>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace hub {
namespace {
constexpr std::size_t kMaxSnapshotBytes = 2u * 1024u * 1024u;

bool write_all(int fd, const std::string& data) {
    std::size_t offset = 0;
    while (offset < data.size()) {
        const ssize_t count = ::write(fd, data.data() + offset, data.size() - offset);
        if (count < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (count == 0) {
            errno = EIO;
            return false;
        }
        offset += static_cast<std::size_t>(count);
    }
    return true;
}
}

bool save_queue_file(const std::string& path, const Queue& queue) {
    if (path.empty()) {
        errno = EINVAL;
        return false;
    }
    const std::string data = serialize_queue(queue);
    if (data.size() > kMaxSnapshotBytes) {
        errno = EFBIG;
        return false;
    }

    const std::string temporary = path + ".tmp";
    int flags = O_WRONLY | O_CREAT | O_TRUNC;
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
#ifdef O_NOFOLLOW
    flags |= O_NOFOLLOW;
#endif
    const int fd = ::open(temporary.c_str(), flags, 0600);
    if (fd < 0) return false;

    bool ok = write_all(fd, data);
    if (ok && ::fsync(fd) != 0) ok = false;
    const int write_error = errno;
    if (::close(fd) != 0 && ok) ok = false;
    if (!ok) {
        const int error = errno ? errno : write_error;
        ::unlink(temporary.c_str());
        errno = error;
        return false;
    }

    if (::rename(temporary.c_str(), path.c_str()) != 0) {
        const int error = errno;
        ::unlink(temporary.c_str());
        errno = error;
        return false;
    }

    // The file itself is already committed. Directory fsync is best-effort:
    // some console filesystems do not support syncing directory descriptors.
    std::string parent = ".";
    const auto slash = path.find_last_of('/');
    if (slash != std::string::npos)
        parent = slash == 0 ? "/" : path.substr(0, slash);
#ifdef O_DIRECTORY
    const int dirfd = ::open(parent.c_str(), O_RDONLY | O_DIRECTORY);
#else
    const int dirfd = ::open(parent.c_str(), O_RDONLY);
#endif
    if (dirfd >= 0) {
        (void)::fsync(dirfd);
        (void)::close(dirfd);
    }
    return true;
}

bool load_queue_file(const std::string& path, Queue& queue) {
    if (path.empty()) {
        errno = EINVAL;
        return false;
    }
    std::FILE* in = std::fopen(path.c_str(), "rb");
    if (!in) return false;

    std::string data;
    data.reserve(4096);
    char buffer[4096];
    bool ok = true;
    while (true) {
        const std::size_t count = std::fread(buffer, 1, sizeof(buffer), in);
        if (count > 0) {
            if (count > kMaxSnapshotBytes - data.size()) {
                errno = EFBIG;
                ok = false;
                break;
            }
            data.append(buffer, count);
        }
        if (count < sizeof(buffer)) {
            if (std::ferror(in)) ok = false;
            if (std::feof(in) || !ok) break;
        }
    }
    if (std::fclose(in) != 0) ok = false;
    if (!ok) return false;
    return deserialize_queue(data, queue);
}
}
