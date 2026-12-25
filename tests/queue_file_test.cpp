#include "../src/core/queue_file.hpp"
#include "../src/core/queue_store.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>
#include <unistd.h>
int main() {
    const std::string path = "queue_file_test.snapshot";
    const std::string temp = path + ".tmp";
    std::remove(path.c_str());
    std::remove(temp.c_str());
    hub::Queue source;
    assert(source.add({"file-a", "https://example.org/a.pkg", "a.pkg"}));
    assert(source.progress("file-a", 128, 512));
    assert(source.pause("file-a"));
    assert(hub::save_queue_file(path, source));
    hub::Queue loaded;
    assert(hub::load_queue_file(path, loaded));
    assert(loaded.items().size() == 1);
    assert(loaded.items()[0].received == 128);
    assert(loaded.items()[0].state == hub::State::paused);
    const auto before = hub::serialize_queue(loaded);

    // Oversized snapshots must not replace the last valid file.
    hub::Queue large;
    const std::string long_url = "https://example.org/" + std::string(4076, 'x');
    for (int i = 0; i < 512; ++i) {
        const auto suffix = std::to_string(i);
        assert(large.add({"large-" + suffix, long_url, "large-" + suffix + ".pkg"}));
    }
    assert(!hub::save_queue_file(path, large));
    hub::Queue on_disk;
    assert(hub::load_queue_file(path, on_disk));
    assert(hub::serialize_queue(on_disk) == before);
    {
        std::ofstream corrupt(path, std::ios::binary | std::ios::trunc);
        corrupt << "not a queue";
    }
    assert(!hub::load_queue_file(path, loaded));
    assert(hub::serialize_queue(loaded) == before);
    {
        std::ofstream oversized(path, std::ios::binary | std::ios::trunc);
        oversized.seekp(2 * 1024 * 1024);
        oversized.put('x');
    }
    assert(!hub::load_queue_file(path, loaded));
    assert(hub::serialize_queue(loaded) == before);
    assert(!hub::save_queue_file("", source));
    assert(!hub::load_queue_file("", loaded));
    // A pre-existing symlink at the temporary path must not be followed or truncated.
    const std::string sentinel = "queue_file_test.sentinel";
    {
        std::ofstream keep(sentinel, std::ios::binary | std::ios::trunc);
        keep << "preserve";
    }
    std::remove(temp.c_str());
    if (::symlink(sentinel.c_str(), temp.c_str()) == 0) {
        assert(!hub::save_queue_file(path, source));
        std::ifstream keep(sentinel, std::ios::binary);
        std::string contents;
        keep >> contents;
        assert(contents == "preserve");
        std::remove(temp.c_str());
    }
    std::remove(sentinel.c_str());
    // A failed atomic write must not leave a temporary snapshot behind.
    assert(!hub::save_queue_file("missing-queue-dir/queue.snapshot", source));
    assert(std::fopen("missing-queue-dir/queue.snapshot.tmp", "rb") == nullptr);
    std::remove(path.c_str());
    std::remove(temp.c_str());
}
