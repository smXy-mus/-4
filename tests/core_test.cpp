#include "../src/core/download.hpp"
#include <cassert>
int main() {
    using namespace hub;
    assert(!safe_filename("../x.pkg"));
    assert(!safe_filename("a\\b"));
    assert(safe_filename("game.pkg"));
    assert(!supported_url("file:///tmp/x"));
    assert(!supported_url("https://"));
    assert(!supported_url("https://example.org/" + std::string(4090, 'x')));
    assert(!supported_url("https://user@example.org/file"));
    assert(!supported_url("https://example.org:abc/file"));
    assert(!supported_url("https://example.org:65536/file"));
    assert(!supported_url("https://example.org:999999999999999999999/file"));
    assert(!supported_url("https://-bad.example/file"));
    assert(supported_url("https://example.org:443/file"));
    assert(supported_url("http://127.0.0.1:8080/file"));
    assert(supported_url("magnet:?xt=urn:btih:0123456789abcdef0123456789abcdef01234567"));
    const std::string torrent_job = "torrent://0123456789abcdef0123456789abcdef01234567";
    assert(supported_url(torrent_job));
    assert(is_torrent_job_url(torrent_job));
    assert(torrent_job_info_hash(torrent_job) == "0123456789abcdef0123456789abcdef01234567");
    const std::string uppercase_torrent_job = "torrent://0123456789ABCDEF0123456789ABCDEF01234567";
    assert(is_torrent_job_url(uppercase_torrent_job));
    assert(torrent_job_info_hash(uppercase_torrent_job) == "0123456789abcdef0123456789abcdef01234567");
    assert(!supported_url("torrent://0123456789abcdef0123456789abcdef0123456g"));
    assert(!is_torrent_job_url("torrent://0123456789abcdef0123456789abcdef01234567/extra"));
    Queue same_named_torrents;
    assert(same_named_torrents.add({"a","torrent://0123456789abcdef0123456789abcdef01234567","same-root"}));
    assert(same_named_torrents.add({"b","torrent://1123456789abcdef0123456789abcdef01234567","same-root"}));
    assert(!same_named_torrents.add({"c","https://example.org/file","same-root"}));
    Queue restored_torrents;
    assert(restored_torrents.restore(same_named_torrents.items()));
    Queue torrent_recheck;
    assert(torrent_recheck.add({"recheck","torrent://0123456789abcdef0123456789abcdef01234567","payload"}));
    assert(torrent_recheck.progress("recheck", 8, 16));
    assert(torrent_recheck.progress("recheck", 4, 16)); // Disk recheck may revoke previously recorded bytes.
    Queue http_monotonic;
    assert(http_monotonic.add({"http","https://example.org/file","file.bin"}));
    assert(http_monotonic.progress("http", 8, 16));
    assert(!http_monotonic.progress("http", 4, 16));
    Queue q;
    assert(q.add({"1","https://example.org/game.pkg","game.pkg"}));
    assert(!q.add({"2","https://example.org/other","game.pkg"}));
    assert(!q.add({std::string(201, 'i'),"https://example.org/long-id","long-id.pkg"}));
    assert(q.progress("1", 10, 100));
    assert(q.pause("1"));
    assert(!q.progress("1", 20, 100));
    assert(q.resume("1"));
    assert(!q.progress("1", 101, 100));
    assert(q.progress("1", 100, 100));
    assert(q.items()[0].state == State::complete);
    assert(!q.resume("1"));
    assert(q.add({"2","https://example.org/other","other.pkg"}));

    assert(q.progress("2", 12, 0));
    assert(!q.remove("2")); // active downloads cannot be removed
    assert(q.fail("2"));
    assert(!q.finish("2"));
    assert(q.resume("2"));
    assert(q.finish("2"));
    assert(q.items()[1].total == 12);
    assert(!q.fail("2"));
    assert(q.remove("2"));
    assert(!q.remove("2"));
    assert(q.remove("1"));

    Queue portable_names;
    assert(portable_names.add({"a","https://example.org/a","Game.pkg"}));
    assert(!portable_names.add({"b","https://example.org/b","game.PKG"}));
    assert(!portable_names.add({std::string("bad") + static_cast<char>(10),
                                "https://example.org/c","other.pkg"}));

    Queue bounded;
    for (int i = 0; i < 512; ++i) {
        const auto id = "item-" + std::to_string(i);
        const auto name = "item-" + std::to_string(i) + ".pkg";
        assert(bounded.add({id,"https://example.org/" + name,name}));
    }
    assert(!bounded.add({"overflow","https://example.org/overflow.pkg","overflow.pkg"}));
    auto invalid_snapshot = bounded.items();
    invalid_snapshot.push_back({"overflow","https://example.org/overflow.pkg","overflow.pkg"});
    Queue restored;
    assert(!restored.restore(invalid_snapshot));
    assert(restored.items().empty());
}
