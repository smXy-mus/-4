#pragma once
#include "download.hpp"
#include <cstddef>
#include <string>

namespace hub {
// Imports regular .torrent files directly inside inbox_directory. Invalid files
// are skipped; the queue is updated only for successfully validated metainfo.
bool import_torrent_inbox(const std::string& inbox_directory,
                          const std::string& metainfo_directory,
                          Queue& queue, std::size_t& imported_count,
                          std::string* error = nullptr);
}
