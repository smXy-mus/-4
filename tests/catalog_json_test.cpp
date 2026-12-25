#include "../src/core/catalog_json.hpp"
#include <cassert>
#include <string>

int main() {
    hub::Catalog catalog;
    const std::string valid = R"json({
      "schema_version": 1,
      "games": [
        {"id":"homebrew-demo","title":"Homebrew Demo","description":"A \"safe\" test","cover_url":"","download_url":"https://example.org/demo.pkg","kind":"homebrew"},
        {"id":"ps4-demo","title":"Pripyat \u041f\u0440\u043e\u0431\u0430 \ud83d\ude80","download_url":"magnet:?xt=urn:btih:0123456789abcdef0123456789abcdef01234567","kind":"ps4"}
      ]
    })json";
    assert(hub::parse_catalog_json(valid, catalog));
    assert(catalog.items().size() == 2);
    assert(catalog.items()[0].description == "A \"safe\" test");
    assert(catalog.items()[1].title.find("\xd0\x9f") != std::string::npos);
    assert(catalog.items()[1].title.find("\xf0\x9f\x9a\x80") != std::string::npos);

    const auto original_size = catalog.items().size();
    assert(!hub::parse_catalog_json(R"({"schema_version":2,"games":[]})", catalog));
    assert(!hub::parse_catalog_json(R"({"schema_version":1,"games":[{"id":"x","id":"y"}]})", catalog));
    assert(!hub::parse_catalog_json(R"({"schema_version":1,"games":[{"id":"x","title":"X","download_url":"file:///tmp/x","kind":"ps4"}]})", catalog));
    assert(!hub::parse_catalog_json(R"({"schema_version":1,"games":[],"extra":true})", catalog));
    assert(!hub::parse_catalog_json(R"({"schema_version":1,"games":[]} trailing)", catalog));
    assert(!hub::parse_catalog_json(R"({"schema_version":1.0,"games":[]})", catalog));
    assert(!hub::parse_catalog_json(R"({"schema_version":1,"games":[{"id":"x","title":"bad \ud800","download_url":"https://example.org/x","kind":"ps4"}]})", catalog));
    assert(!hub::parse_catalog_json(R"({"schema_version":1,"games":[{"id":"x","download_url":"https://example.org/x","kind":"ps4"}]})", catalog));
    assert(!hub::parse_catalog_json(R"({"schema_version":1,"games":[{"id":"x","title":"X","download_url":"https://example.org/x","kind":"ps4","unknown":1}]})", catalog));
    assert(catalog.items().size() == original_size);

    // JSON text is UTF-8: reject overlong forms, isolated continuation bytes,
    // truncated sequences and UTF-8 encodings of surrogate code points.
    const std::string json_prefix = R"({"schema_version":1,"games":[{"id":"x","title":")";
    const std::string json_suffix = R"(","download_url":"https://example.org/x","kind":"ps4"}]})";
    const std::string invalid_utf8[] = {
        std::string("\\xc0\\xaf", 2),
        std::string("\\x80", 1),
        std::string("\\xe2\\x82", 2),
        std::string("\\xed\\xa0\\x80", 3),
        std::string("\\xf4\\x90\\x80\\x80", 4)
    };
    for (const auto& bytes : invalid_utf8)
        assert(!hub::parse_catalog_json(json_prefix + bytes + json_suffix, catalog));
    assert(catalog.items().size() == original_size);

    std::string too_many = R"({"schema_version":1,"games":[)";
    for (int i = 0; i < 501; ++i) {
        if (i) too_many += ",";
        too_many += R"({"id":"x","title":"X","download_url":"https://example.org/x","kind":"ps4"})";
    }
    too_many += "]}";
    assert(!hub::parse_catalog_json(too_many, catalog));

    std::string too_large(1024u * 1024u + 1u, ' ');
    assert(!hub::parse_catalog_json(too_large, catalog));
    assert(hub::parse_catalog_json(R"({"schema_version":1,"games":[]})", catalog));
    assert(catalog.items().empty());
}
