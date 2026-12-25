#pragma once
#include <string>
#include <vector>

namespace hub {
enum class SourceTrust { unverified, pinned };
enum class SourceFormat { catalog_json_v1 };
struct CatalogSource {
    std::string id;
    std::string name;
    std::string endpoint;
    SourceFormat format = SourceFormat::catalog_json_v1;
    SourceTrust trust = SourceTrust::unverified;
    bool enabled = true;
};

// Registry is a configuration model only. It does not fetch remote content.
// A source becomes pinned only after the user verifies and pins its publisher key.
bool valid_catalog_source(const CatalogSource& source);
class CatalogSourceRegistry {
public:
    bool replace(std::vector<CatalogSource> sources);
    bool add(CatalogSource source);
    bool remove(const std::string& id);
    const std::vector<CatalogSource>& items() const { return sources_; }
private:
    std::vector<CatalogSource> sources_;
};
}
