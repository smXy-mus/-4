#include "torrent_queue.hpp"
#include "queue_store.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>
#include <vector>

int main() {
    const std::string hash(20, 'h');
    const std::string info = "d6:lengthi4e4:name8:demo.bin12:piece lengthi4e6:pieces20:" + hash + "e";
    const std::string torrent = "d4:info" + info + "e";
    char source_path[] = "/tmp/hub-torrent-queue-XXXXXX";
    const int fd = ::mkstemp(source_path);
    assert(fd >= 0);
    assert(::write(fd, torrent.data(), torrent.size()) == static_cast<ssize_t>(torrent.size()));
    assert(::close(fd) == 0);
    char store_path[] = "/tmp/hub-torrent-queue-store-XXXXXX";
    assert(::mkdtemp(store_path) != nullptr);
    hub::Queue queue; hub::TorrentMeta meta; std::string error;
    assert(hub::enqueue_torrent_file(source_path, store_path, queue, &meta, &error));
    assert(queue.items().size() == 1);
    assert(queue.items()[0].id == meta.info_hash_hex);
    assert(queue.items()[0].url == "torrent://" + meta.info_hash_hex);
    assert(queue.items()[0].filename == "demo.bin");
    hub::Queue restored;
    assert(hub::deserialize_queue(hub::serialize_queue(queue), restored));
    assert(restored.items().size() == 1 && hub::is_torrent_job_url(restored.items()[0].url));
    assert(hub::enqueue_torrent_file(source_path, store_path, queue, nullptr, &error));
    assert(queue.items().size() == 1);
    const std::string stored = std::string(store_path) + "/" + meta.info_hash_hex + ".torrent";
    assert(::unlink(stored.c_str()) == 0);
    assert(::rmdir(store_path) == 0);
    assert(::unlink(source_path) == 0);
    return 0;
}
