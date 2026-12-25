#include "queue_file.hpp"
#include "queue_store.hpp"
#include <cstdio>
#include <string>

namespace hub {
namespace {
constexpr std::size_t kMaxSnapshotBytes = 2u * 1024u * 1024u;
}

bool save_queue_file(const std::string& path, const Queue& queue) {
    if (path.empty()) return false;
    const std::string data = serialize_queue(queue);
    if (data.size() > kMaxSnapshotBytes) return false;

    const std::string temporary = path + ".tmp";
    std::FILE* out = std::fopen(temporary.c_str(), "wb");
    if (!out) return false;

    bool ok = std::fwrite(data.data(), 1, data.size(), out) == data.size();
    if (ok && std::fflush(out) != 0) ok = false;
    if (std::ferror(out)) ok = false;
    if (std::fclose(out) != 0) ok = false;

    if (!ok) {
        std::remove(temporary.c_str());
        return false;
    }
    if (std::rename(temporary.c_str(), path.c_str()) != 0) {
        std::remove(temporary.c_str());
        return false;
    }
    return true;
}

bool load_queue_file(const std::string& path, Queue& queue) {
    if (path.empty()) return false;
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
