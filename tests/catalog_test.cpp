#include "../src/core/catalog.hpp"
#include <cassert>
int main() {
    hub::Catalog c;
    hub::Game a{"a","Demo Game","","","https://example.org/demo.pkg","ps4"};
    hub::Game b{"b","Homebrew Demo","","","magnet:?xt=urn:btih:012345","homebrew"};
    assert(c.replace({a,b}));
    assert(c.search("demo").size() == 2);
    assert(c.search("DEMO","homebrew").size() == 1);
    assert(!c.replace({a,a}));
    assert(c.items().size() == 2);
    b.download_url = "file:///tmp/x";
    assert(!c.replace({b}));
    assert(c.items().size() == 2);
    assert(c.replace({}));
    assert(c.items().empty());
}
