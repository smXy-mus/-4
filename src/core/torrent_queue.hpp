#pragma once
#include "download.hpp"
#include "torrent_metainfo.hpp"
#include <string>

namespace hub {
// Validate, persist and enqueue a user-supplied v1 .torrent. The queue stores
// a stable torrent://<info-hash> reference; metainfo lives in the hash store.
bool enqueue_torrent_file(const std::string& source_path,
                          const std::string& metainfo_directory,
                          Queue& queue, TorrentMeta* imported = nullptr,
                          std::string* error = nullptr);
}
