#include "ps4_torrent_engine.hpp"
#include "ps4_torrent_download.hpp"
#include "../core/queue_file.hpp"
#include "../core/torrent_metainfo_file.hpp"
#include "../core/torrent_storage_session.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cerrno>
#include <chrono>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <utility>

namespace hub {
namespace {
constexpr std::size_t kWorkerCount = 2;
bool ensure_directory(const std::string& path) {
    if (path.empty()) return false;
    if (::mkdir(path.c_str(), 0700) == 0) return true;
    if (errno != EEXIST) return false;
    struct stat info {};
    return ::lstat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}
std::uint64_t verified_bytes(const TorrentMeta& meta, const std::vector<std::uint8_t>& bits) {
    const std::size_t count = meta.piece_hashes.size() / 20u;
    std::uint64_t total = 0;
    for (std::size_t i = 0; i < count; ++i) {
        if (i / 8u < bits.size() && (bits[i / 8u] & (1u << (i % 8u)))) {
            const std::uint64_t offset = static_cast<std::uint64_t>(i) * meta.piece_length;
            if (offset < meta.total_size)
                total += std::min<std::uint64_t>(meta.piece_length, meta.total_size - offset);
        }
    }
    return total;
}
std::array<std::uint8_t,20> make_peer_id() {
    // Peer IDs identify this client instance, not the torrent. Deriving the
    // suffix from the info-hash makes every client collide in tracker swarms.
    static std::atomic<std::uint64_t> sequence{0};
    std::uint64_t state =
        static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count()) ^
        (static_cast<std::uint64_t>(::getpid()) << 32u) ^
        (++sequence * 0x9e3779b97f4a7c15ull);
    if (state == 0) state = 0x2545f4914f6cdd1dull;

    std::array<std::uint8_t,20> id{};
    const char prefix[] = "-PH0100-";
    std::copy(prefix, prefix + 8, id.begin());
    for (std::size_t i = 0; i < 12; ++i) {
        // xorshift64*: a lightweight per-worker suffix; uniqueness is seeded
        // by monotonic time, process ID, and a process-local sequence.
        state ^= state >> 12u;
        state ^= state << 25u;
        state ^= state >> 27u;
        state *= 0x2545f4914f6cdd1dull;
        id[8 + i] = static_cast<std::uint8_t>(state >> 56u);
    }
    return id;
}
}

Ps4TorrentEngine::Ps4TorrentEngine(Queue& queue, std::mutex& queue_mutex,
                                   std::string queue_path, std::string metainfo_directory,
                                   std::string download_directory)
    : queue_(queue), queue_mutex_(queue_mutex), queue_path_(std::move(queue_path)),
      metainfo_directory_(std::move(metainfo_directory)),
      download_directory_(std::move(download_directory)) {}

Ps4TorrentEngine::~Ps4TorrentEngine() { stop(); }

bool Ps4TorrentEngine::start() {
    if (running_.load()) return true;
    if (!ensure_directory(download_directory_) || !network_.initialize()) return false;
    stop_requested_.store(false);
    try {
        for (std::size_t i = 0; i < kWorkerCount; ++i)
            threads_.emplace_back(&Ps4TorrentEngine::worker_loop, this);
    } catch (...) {
        stop_requested_.store(true);
        for (auto& thread : threads_) if (thread.joinable()) thread.join();
        threads_.clear();
        network_.shutdown();
        return false;
    }
    running_.store(true);
    return true;
}

void Ps4TorrentEngine::stop() {
    stop_requested_.store(true);
    for (auto& thread : threads_) if (thread.joinable()) thread.join();
    threads_.clear();
    network_.shutdown();
    running_.store(false);
}

bool Ps4TorrentEngine::claim_job(Download& job) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    for (const auto& item : queue_.items()) {
        if (item.state != State::queued || !is_torrent_job_url(item.url)) continue;
        job = item;
        if (!queue_.progress(item.id, item.received, item.total)) continue;
        (void)save_queue_file(queue_path_, queue_);
        return true;
    }
    return false;
}

bool Ps4TorrentEngine::job_is_active(const std::string& id) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    for (const auto& item : queue_.items())
        if (item.id == id) return item.state == State::active;
    return false;
}

void Ps4TorrentEngine::update_progress(const std::string& id, std::uint64_t received, std::uint64_t total) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    if (queue_.progress(id, received, total))
        (void)save_queue_file(queue_path_, queue_);
}

void Ps4TorrentEngine::fail_job(const std::string& id) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    if (queue_.fail(id)) (void)save_queue_file(queue_path_, queue_);
}

void Ps4TorrentEngine::worker_loop() {
    Ps4TorrentDownloadWorker worker;
    const auto peer_id = make_peer_id();
    while (!stop_requested_.load()) {
        Download job;
        if (!claim_job(job)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }
        process_job(job, worker, peer_id);
    }
}

void Ps4TorrentEngine::process_job(const Download& job, Ps4TorrentDownloadWorker& worker,
                                  const std::array<std::uint8_t,20>& peer_id) {
    const std::string hash = torrent_job_info_hash(job.url);
    if (hash.empty()) { fail_job(job.id); return; }
    const std::string metainfo_path = metainfo_directory_ + "/" + hash + ".torrent";
    TorrentMeta meta;
    if (!load_torrent_metainfo_file(metainfo_path, meta, nullptr) || meta.info_hash_hex != hash ||
        meta.total_size == 0 || meta.piece_hashes.empty() ||
        (job.total != 0 && job.total != meta.total_size) || job.received > meta.total_size) {
        fail_job(job.id);
        return;
    }
    const std::string job_directory = download_directory_ + "/" + hash;
    if (!ensure_directory(job_directory)) { fail_job(job.id); return; }
    const std::string resume_path = job_directory + "/resume.dat";
    TorrentStorageSession storage;
    bool opened = false;
    if (!meta.multi_file) {
        const std::string payload_path = job_directory + "/" + meta.name;
        struct stat payload_info {};
        if (::lstat(payload_path.c_str(), &payload_info) == 0)
            opened = storage.recover(payload_path, resume_path, meta);
        else if (errno == ENOENT)
            opened = storage.create(job_directory, resume_path, meta);
    } else {
        const std::string payload_root = job_directory + "/" + meta.name;
        if (ensure_directory(payload_root)) {
            struct stat root_info {};
            if (::lstat(payload_root.c_str(), &root_info) == 0 && S_ISDIR(root_info.st_mode)) {
                // A directory with every expected file is recoverable; a new
                // directory has no files yet and must be created instead.
                opened = storage.recover_multi(payload_root, resume_path, meta);
                if (!opened) {
                    bool any_expected = false;
                    for (const auto& file : meta.files) {
                        if (::access((payload_root + "/" + file.path).c_str(), F_OK) == 0) {
                            any_expected = true; break;
                        }
                    }
                    if (!any_expected) opened = storage.create_multi(payload_root, resume_path, meta);
                }
            }
        }
    }
    if (!opened) { fail_job(job.id); return; }
    std::uint64_t received = verified_bytes(meta, storage.verified_bits());
    update_progress(job.id, received, meta.total_size);
    if (received >= meta.total_size) return;
    while (!stop_requested_.load() && job_is_active(job.id)) {
        std::string error;
        const bool got_piece = worker.download_one_piece(network_, meta, storage, peer_id, &error);
        received = verified_bytes(meta, storage.verified_bits());
        update_progress(job.id, received, meta.total_size);
        if (received >= meta.total_size) return;
        if (!job_is_active(job.id) || stop_requested_.load()) return;
        if (!got_piece) std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}
}
