#include "../src/core/catalog_source.hpp"
#include <cassert>
#include <string>
#include <vector>

int main() {
    using namespace hub;
    CatalogSourceRegistry registry;
    CatalogSource source{"community-homebrew", "Community Homebrew",
                          "https://catalog.example.org/v1/catalog.json"};
    assert(valid_catalog_source(source));
    assert(source.trust == SourceTrust::unverified);
    assert(registry.add(source));
    assert(!registry.add(source));
    assert(!registry.add({"bad id", "Bad", "https://catalog.example.org/catalog.json"}));
    assert(!registry.add({"plain-http", "Insecure", "http://catalog.example.org/catalog.json"}));
    assert(!registry.add({"file-url", "Local", "file:///etc/passwd"}));
    assert(!registry.remove("missing"));
    assert(registry.remove("community-homebrew"));
    assert(registry.items().empty());

    std::vector<CatalogSource> too_many;
    for (int i = 0; i < 33; ++i) {
        too_many.push_back({"source-" + std::to_string(i), "Source",
                            "https://catalog" + std::to_string(i) + ".example.org/catalog.json"});
    }
    assert(!registry.replace(too_many));
    assert(registry.items().empty());

    assert(registry.add(source));
    auto duplicate_endpoint = source;
    duplicate_endpoint.id = "second";
    assert(!registry.add(duplicate_endpoint));
    auto duplicate_id = source;
    duplicate_id.name = "Changed name";
    assert(!registry.replace({source, duplicate_id}));
    assert(registry.items().size() == 1); // failed replace is atomic
}
