#pragma once
#include "../core/torrent_metainfo.hpp"
#include "../core/torrent_storage_session.hpp"
#include <array>
#include <string>

namespace hub {
class Ps4CatalogHttp;

// Tracker -> peer -> verified storage pipeline. Performs at most one complete
// piece per call so the application can yield to the UI between work cycles.
class Ps4TorrentDownloadWorker {
public:
    bool download_one_piece(Ps4CatalogHttp& network,
                            const TorrentMeta& meta,
                            TorrentStorageSession& storage,
                            const std::array<std::uint8_t,20>& local_peer_id,
                            std::string* error = nullptr);
private:
    bool started_announced_ = false;
};
}
