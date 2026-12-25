#pragma once
#include "torrent_metainfo.hpp"
#include <string>

namespace hub {
// Safely read and parse a user-provided .torrent file. The file must be a
// regular, non-symlink file no larger than the metainfo parser's 2 MiB limit.
bool load_torrent_metainfo_file(const std::string& path, TorrentMeta& out,
                                std::string* error = nullptr);
}
