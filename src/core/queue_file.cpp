#include "queue_file.hpp"
#include "queue_store.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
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
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
        out.flush();
        if (!out) { out.close(); std::remove(temporary.c_str()); return false; }
    }
    if (std::rename(temporary.c_str(), path.c_str()) != 0) {
        std::remove(temporary.c_str());
        return false;
    }
    return true;
}
bool load_queue_file(const std::string& path, Queue& queue) {
    if (path.empty()) return false;
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::string data;
    data.reserve(4096);
    char buffer[4096];
    while (in) {
        in.read(buffer, sizeof(buffer));
        const auto count = in.gcount();
        if (count > 0) {
            if (data.size() > kMaxSnapshotBytes - static_cast<std::size_t>(count)) return false;
            data.append(buffer, static_cast<std::size_t>(count));
        }
    }
    if (!in.eof()) return false;
    return deserialize_queue(data, queue);
}
}
