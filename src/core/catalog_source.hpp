#pragma once
#include "catalog.hpp"
#include <cstddef>
#include <functional>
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

// Registry is configuration only; it does not open sockets.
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

// The platform layer supplies HTTPS GET. The callback must enforce TLS
// certificate validation, redirect policy, timeout and a bounded response.
using CatalogFetch = std::function<bool(const std::string& url, std::size_t max_response_bytes, std::string& body)>;
enum class CatalogRefreshError {
    none,
    source_disabled,
    invalid_source,
    unsupported_format,
    transport_failed,
    response_too_large,
    invalid_catalog
};

// Fetches and parses one source. The visible catalog is changed only after
// the entire response passes the v1 parser and catalog validation.
bool refresh_catalog_from_source(const CatalogSource& source,
                                 const CatalogFetch& fetch,
                                 Catalog& destination,
                                 CatalogRefreshError* error = nullptr);
}
