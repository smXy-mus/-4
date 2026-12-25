#pragma once
#include "../core/torrent_metainfo.hpp"
#include "../core/torrent_storage_session.hpp"
#include "../core/torrent_tracker.hpp"
#include <array>
#include <chrono>
#include <cstddef>
#include <string>
#include <vector>

namespace hub {
class Ps4CatalogHttp;

// Tracker -> peer -> verified storage pipeline. Performs at most one complete
// piece per call so the application can yield to the UI between work cycles.
// Peer addresses are cached between calls instead of announcing on every piece.
class Ps4TorrentDownloadWorker {
public:
    bool download_one_piece(Ps4CatalogHttp& network,
                            const TorrentMeta& meta,
                            TorrentStorageSession& storage,
                            const std::array<std::uint8_t,20>& local_peer_id,
                            std::string* error = nullptr);
    void reset();
private:
    std::string active_info_hash_;
    bool started_announced_ = false;
    std::vector<TorrentTrackerPeer> peers_;
    std::size_t next_peer_ = 0;
    std::chrono::steady_clock::time_point next_announce_{};
};
}
