#include "../src/core/catalog.hpp"
#include <cassert>
int main() {
    hub::Catalog c;
    hub::Game a{"a","Demo Game","","","https://example.org/demo.pkg","ps4"};
    hub::Game b{"b","Homebrew Demo","","","magnet:?xt=urn:btih:0123456789abcdef0123456789abcdef01234567","homebrew"};
    assert(c.replace({a,b}));
    auto bad_cover = a; bad_cover.cover_url = "https://";
    assert(!c.replace({bad_cover}));
    assert(c.search("demo").size() == 2);
    assert(c.search("DEMO","homebrew").size() == 1);
    assert(!c.replace({a,a}));
    auto long_title = a; long_title.title = std::string(257, 't');
    assert(!c.replace({long_title}));
    auto long_description = a; long_description.description = std::string(4097, 'd');
    assert(!c.replace({long_description}));
    auto control_id = a; control_id.id = std::string("bad") + static_cast<char>(0) + "id";
    assert(!c.replace({control_id}));
    auto control_title = a; control_title.title = std::string("Bad") + static_cast<char>(10) + "Title";
    assert(!c.replace({control_title}));
    auto delete_title = a; delete_title.title = std::string("Bad") + static_cast<char>(127) + "Title";
    assert(!c.replace({delete_title}));
    assert(c.items().size() == 2);
    b.download_url = "file:///tmp/x";
    assert(!c.replace({b}));
    assert(c.items().size() == 2);
    assert(c.replace({}));
    assert(c.items().empty());
}
