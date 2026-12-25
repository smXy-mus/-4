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
}
