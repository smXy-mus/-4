#include "torrent_metainfo_file.hpp"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include <unistd.h>

int main() {
    const std::string hash("\\x4a\\xd5\\x83\\xaf\\x22\\xc2\\xe7\\xd4\\x0c\\x1c\\x91\\x6b\\x29\\x20\\x29\\x91\\x55\\xa4\\x64\\x64", 20);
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
    const std::string link = std::string(path) + ".link";
    assert(::symlink(path, link.c_str()) == 0);
    assert(!hub::load_torrent_metainfo_file(link, meta, &error));
    assert(!error.empty());
    assert(::unlink(link.c_str()) == 0);
    assert(::unlink(path) == 0);
    assert(!hub::load_torrent_metainfo_file(path, meta, &error));
    return 0;
}
