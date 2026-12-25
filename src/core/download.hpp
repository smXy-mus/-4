#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace hub {
enum class State { queued, active, paused, complete, failed };
struct Download {
    std::string id;
    std::string url;
    std::string filename;
    std::uint64_t total = 0;
    std::uint64_t received = 0;
    State state = State::queued;
};
bool safe_filename(const std::string& name);
bool supported_http_url(const std::string& url);
bool supported_url(const std::string& url);
// Internal queue reference to an imported v1 torrent, not a network URL.
bool is_torrent_job_url(const std::string& url);
std::string torrent_job_info_hash(const std::string& url);
class Queue {
public:
    bool add(Download item);
    bool remove(const std::string& id);
    bool pause(const std::string& id);
    bool resume(const std::string& id);
    bool fail(const std::string& id);
    bool finish(const std::string& id);
    bool progress(const std::string& id, std::uint64_t bytes, std::uint64_t total);
    const std::vector<Download>& items() const { return items_; }
    bool restore(std::vector<Download> snapshot);
private:
    std::vector<Download> items_;
    Download* find(const std::string& id);
};
}
