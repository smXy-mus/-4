#pragma once
#include "torrent_metainfo.hpp"
#include <string>

namespace hub {
// Safely read and parse a user-provided .torrent file. The file must be a
// regular, non-symlink file no larger than the metainfo parser's 2 MiB limit.
bool load_torrent_metainfo_file(const std::string& path, TorrentMeta& out,
                                std::string* error = nullptr);
// Copy a validated .torrent into a hash-addressed private directory entry.
// Existing matching entries are reused; unrelated files are never overwritten.
bool import_torrent_metainfo_file(const std::string& source_path,
                                  const std::string& destination_directory,
                                  TorrentMeta& out, std::string& stored_path,
                                  std::string* error = nullptr);
}
