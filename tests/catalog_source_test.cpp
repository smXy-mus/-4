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
    assert(!registry.add({"linebreak", "Bad\nName", "https://catalog.example.org/catalog.json"}));
    assert(!registry.add({"oversized", "Oversized", "https://catalog.example.org/" + std::string(2050, 'a')}));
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
    auto same_endpoint = source;
    same_endpoint.id = "different-id";
    assert(!registry.replace({source, same_endpoint}));
    assert(registry.items().size() == 1);
    std::vector<CatalogSource> exactly_limit;
    for (int i = 0; i < 32; ++i) {
        exactly_limit.push_back({"allowed-" + std::to_string(i), "Allowed",
                                 "https://allowed" + std::to_string(i) + ".example.org/catalog.json"});
    }
    assert(registry.replace(exactly_limit));
    assert(registry.items().size() == 32);
    assert(!registry.add(source));
    assert(registry.replace({source}));

    Catalog catalog;
    assert(catalog.replace({{"old-entry", "Old entry", "", "", 
                             "https://downloads.example.org/old.pkg", "homebrew"}}));
    const std::string valid = R"json({"schema_version":1,"games":[
      {"id":"demo","title":"Authorized demo","description":"Example entry",
       "cover_url":"https://catalog.example.org/demo.jpg",
       "download_url":"https://downloads.example.org/demo.pkg","kind":"homebrew"}
    ]})json";

    bool requested = false;
    CatalogFetch good_fetch = [&](const std::string& url, std::size_t limit, std::string& body) {
        requested = true;
        assert(url == source.endpoint);
        assert(limit == 1024u * 1024u);
        body = valid;
        return true;
    };
    CatalogRefreshError error = CatalogRefreshError::invalid_catalog;
    assert(refresh_catalog_from_source(source, good_fetch, catalog, &error));
    assert(requested && error == CatalogRefreshError::none);
    assert(catalog.items().size() == 1 && catalog.items()[0].id == "demo");

    CatalogFetch malformed = [](const std::string&, std::size_t, std::string& body) {
        body = R"({"schema_version":2,"games":[]})";
        return true;
    };
    assert(!refresh_catalog_from_source(source, malformed, catalog, &error));
    assert(error == CatalogRefreshError::invalid_catalog);
    assert(catalog.items().size() == 1 && catalog.items()[0].id == "demo");

    CatalogFetch failed = [](const std::string&, std::size_t, std::string&) { return false; };
    assert(!refresh_catalog_from_source(source, failed, catalog, &error));
    assert(error == CatalogRefreshError::transport_failed);

    CatalogFetch huge = [](const std::string&, std::size_t limit, std::string& body) {
        assert(limit == 1024u * 1024u);
        body.assign(limit + 1u, ' ');
        return true;
    };
    assert(!refresh_catalog_from_source(source, huge, catalog, &error));
    assert(error == CatalogRefreshError::response_too_large);

    source.enabled = false;
    bool should_not_fetch = false;
    CatalogFetch forbidden = [&](const std::string&, std::size_t, std::string&) {
        should_not_fetch = true;
        return true;
    };
    assert(!refresh_catalog_from_source(source, forbidden, catalog, &error));
    assert(error == CatalogRefreshError::source_disabled && !should_not_fetch);
}
