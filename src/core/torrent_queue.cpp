#include "torrent_queue.hpp"
#include "torrent_metainfo_file.hpp"
#include <utility>

namespace hub {
bool enqueue_torrent_file(const std::string& source_path,
                          const std::string& metainfo_directory,
                          Queue& queue, TorrentMeta* imported,
                          std::string* error) {
    if (error) error->clear();
    TorrentMeta meta;
    std::string stored_path;
    if (!import_torrent_metainfo_file(source_path, metainfo_directory, meta, stored_path, error))
        return false;
    const std::string id = meta.info_hash_hex;
    const std::string reference = "torrent://" + meta.info_hash_hex;
    for (const auto& item : queue.items()) {
        if (item.id == id) {
            if (!is_torrent_job_url(item.url) || torrent_job_info_hash(item.url) != meta.info_hash_hex) {
                if (error) *error = "queue ID is already used by another download";
                return false;
            }
            if (imported) *imported = std::move(meta);
            return true;
        }
    }
    if (!queue.add({id, reference, meta.name})) {
        if (error) *error = "torrent conflicts with queue limit or an existing filename";
        return false;
    }
    if (imported) *imported = std::move(meta);
    return true;
}
}
