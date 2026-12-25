#include "torrent_inbox.hpp"
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <string>
#include <unistd.h>

int main() {
    char inbox[] = "/tmp/hub-inbox-XXXXXX";
    char store[] = "/tmp/hub-inbox-store-XXXXXX";
    assert(::mkdtemp(inbox) != nullptr);
    assert(::mkdtemp(store) != nullptr);
    const std::string hash(20, 'h');
    const std::string info = "d6:lengthi4e4:name8:demo.bin12:piece lengthi4e6:pieces20:" + hash + "e";
    const std::string torrent = "d4:info" + info + "e";
    { std::ofstream out(std::string(inbox) + "/valid.torrent", std::ios::binary); out.write(torrent.data(), torrent.size()); }
    { std::ofstream out(std::string(inbox) + "/ignore.txt"); out << "not a torrent"; }
    { std::ofstream out(std::string(inbox) + "/broken.torrent"); out << "broken"; }
    assert(::symlink((std::string(inbox) + "/valid.torrent").c_str(), (std::string(inbox) + "/linked.torrent").c_str()) == 0);
    hub::Queue queue; std::size_t count = 0; std::string error;
    assert(hub::import_torrent_inbox(inbox, store, queue, count, &error));
    assert(count == 1 && queue.items().size() == 1);
    assert(queue.items()[0].url.rfind("torrent://", 0) == 0);
    count = 0;
    assert(hub::import_torrent_inbox(inbox, store, queue, count, &error));
    assert(count == 0 && queue.items().size() == 1);
    assert(::unlink((std::string(inbox) + "/valid.torrent").c_str()) == 0);
    assert(::unlink((std::string(inbox) + "/ignore.txt").c_str()) == 0);
    assert(::unlink((std::string(inbox) + "/broken.torrent").c_str()) == 0);
    assert(::unlink((std::string(inbox) + "/linked.torrent").c_str()) == 0);
    assert(::rmdir(inbox) == 0);
    const std::string stored = std::string(store) + "/" + queue.items()[0].id + ".torrent";
    assert(::unlink(stored.c_str()) == 0);
    assert(::rmdir(store) == 0);
    return 0;
}
