#include "torrent_metainfo_file.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <unistd.h>

int main() {
    const std::string hash(20, 'h');
    const std::string info = "d6:lengthi4e4:name8:demo.bin12:piece lengthi4e6:pieces20:" + hash + "e";
    const std::string torrent = "d4:info" + info + "e";
    char path[] = "/tmp/hub-torrent-XXXXXX";
    const int fd = ::mkstemp(path);
    assert(fd >= 0);
    assert(::write(fd, torrent.data(), torrent.size()) == static_cast<ssize_t>(torrent.size()));
    assert(::close(fd) == 0);
    hub::TorrentMeta meta; std::string error;
    assert(hub::load_torrent_metainfo_file(path, meta, &error));
    assert(meta.name == "demo.bin" && meta.total_size == 4);
    char directory[] = "/tmp/hub-torrent-store-XXXXXX";
    assert(::mkdtemp(directory) != nullptr);
    hub::TorrentMeta imported; std::string stored;
    assert(hub::import_torrent_metainfo_file(path, directory, imported, stored, &error));
    assert(imported.info_hash_hex == meta.info_hash_hex);
    assert(stored == std::string(directory) + "/" + meta.info_hash_hex + ".torrent");
    hub::TorrentMeta imported_again; std::string stored_again;
    assert(hub::import_torrent_metainfo_file(path, directory, imported_again, stored_again, &error));
    assert(stored_again == stored);
    assert(::unlink(stored.c_str()) == 0);
    assert(::rmdir(directory) == 0);
    const std::string link = std::string(path) + ".link";
    assert(::symlink(path, link.c_str()) == 0);
    assert(!hub::load_torrent_metainfo_file(link, meta, &error));
    assert(!error.empty());
    assert(::unlink(link.c_str()) == 0);
    assert(::unlink(path) == 0);
    assert(!hub::load_torrent_metainfo_file(path, meta, &error));
    return 0;
}
