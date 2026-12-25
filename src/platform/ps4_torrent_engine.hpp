#pragma once
#include "../core/download.hpp"
#include "ps4_catalog_http.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace hub {
class Ps4TorrentDownloadWorker;
class Ps4TorrentEngine {
public:
    Ps4TorrentEngine(Queue& queue, std::mutex& queue_mutex,
                     std::string queue_path, std::string metainfo_directory,
                     std::string download_directory);
    ~Ps4TorrentEngine();
    Ps4TorrentEngine(const Ps4TorrentEngine&) = delete;
    Ps4TorrentEngine& operator=(const Ps4TorrentEngine&) = delete;
    bool start();
    void stop();
    bool is_running() const { return running_.load(); }
private:
    void worker_loop();
    bool claim_job(Download& job);
    bool job_is_active(const std::string& id);
    void update_progress(const std::string& id, std::uint64_t received, std::uint64_t total);
    void fail_job(const std::string& id);
    void process_job(const Download& job, Ps4TorrentDownloadWorker& worker,
                     const std::array<std::uint8_t,20>& peer_id);
    Queue& queue_;
    std::mutex& queue_mutex_;
    std::string queue_path_;
    std::string metainfo_directory_;
    std::string download_directory_;
    Ps4CatalogHttp network_;
    std::atomic<bool> stop_requested_{false};
    std::atomic<bool> running_{false};
    std::vector<std::thread> threads_;
};
}
