#pragma once
#include "torrent_metainfo.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace hub {
// Resume bits are hints only. Call VerifiedPieceFile::recheck before using them.
bool save_torrent_resume(const std::string& path, const TorrentMeta& meta,
                         const std::vector<std::uint8_t>& verified_bits);
bool load_torrent_resume(const std::string& path, const TorrentMeta& meta,
                         std::vector<std::uint8_t>& resume_hints);
}
