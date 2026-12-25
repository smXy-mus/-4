#include "../src/core/queue_store.hpp"
#include <cassert>
int main() {
    hub::Queue q;
    assert(q.add({"a","https://example.org/a","a.pkg"}));
    assert(q.progress("a",25,100));
    assert(q.pause("a"));
    assert(q.add({"b","magnet:?xt=urn:btih:0123456789abcdef0123456789abcdef01234567","b.pkg"}));
    assert(q.fail("b"));
    const auto saved = hub::serialize_queue(q);
    hub::Queue restored;
    assert(hub::deserialize_queue(saved,restored));
    assert(restored.items().size()==2);
    assert(restored.items()[0].received==25 && restored.items()[0].state==hub::State::paused);
    assert(restored.items()[1].state==hub::State::failed);
    const auto before=hub::serialize_queue(restored);
    assert(!hub::deserialize_queue("HUBQ9\n",restored));
    assert(!hub::deserialize_queue(saved+"garbage",restored));
    assert(hub::serialize_queue(restored)==before);
    assert(!hub::deserialize_queue("HUBQ1\n10001\n",restored));
    auto invalid = restored.items();
    invalid.push_back({"", "https://example.org/x", "x.pkg"});
    assert(!restored.restore(invalid));
    assert(hub::serialize_queue(restored)==before);
    hub::Queue empty;
    assert(hub::deserialize_queue(hub::serialize_queue(empty),restored));
    assert(restored.items().empty());
}
