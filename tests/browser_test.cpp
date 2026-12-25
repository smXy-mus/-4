#include "browser.hpp"
#include <cassert>
int main() {
    hub::Catalog c;
    hub::Browser b(c);
    assert(!b.selected());
    assert(c.replace({{"a","Alpha","","","","ps4"},{"b","Beta","","","","homebrew"}}));
    b.refresh();
    assert(b.selected() && b.selected()->id == "a");
    b.up(); b.down(); b.down();
    assert(b.selected()->id == "b");
    b.filter("Alpha");
    assert(b.selected() && b.selected()->id == "a");
    b.filter("missing");
    assert(!b.selected());
}
