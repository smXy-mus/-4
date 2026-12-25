#include "../src/core/queue_file.hpp"
#include "../src/core/queue_store.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>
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
    std::remove(path.c_str());
    std::remove(temp.c_str());
}
