#include "catalog_source.hpp"
#include "catalog_json.hpp"
#include "download.hpp"
#include <unordered_set>
#include <utility>

namespace hub {
namespace {
constexpr std::size_t kMaxCatalogResponseBytes = 1024u * 1024u;
void set_error(CatalogRefreshError* out, CatalogRefreshError value) {
    if (out) *out = value;
}
}

bool valid_catalog_source(const CatalogSource& s) {
    if (s.id.empty() || s.id.size() > 64 || s.name.empty() || s.name.size() > 128 ||
        s.endpoint.empty() || s.endpoint.size() > 2048) return false;
    for (unsigned char c : s.name)
        if (c < 0x20 || c == 0x7f) return false;
    for (unsigned char c : s.id) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
    }
    if (s.endpoint.rfind("https://", 0) != 0 || !supported_http_url(s.endpoint))
        return false;
    if (static_cast<unsigned>(s.format) >
        static_cast<unsigned>(SourceFormat::catalog_json_v1)) return false;
    if (static_cast<unsigned>(s.trust) >
        static_cast<unsigned>(SourceTrust::pinned)) return false;
    return true;
}

bool CatalogSourceRegistry::replace(std::vector<CatalogSource> sources) {
    if (sources.size() > 32) return false;
    std::unordered_set<std::string> ids;
    std::unordered_set<std::string> endpoints;
    for (const auto& source : sources) {
        if (!valid_catalog_source(source) || !ids.insert(source.id).second ||
            !endpoints.insert(source.endpoint).second) return false;
    }
    sources_ = std::move(sources);
    return true;
}

bool CatalogSourceRegistry::add(CatalogSource source) {
    if (sources_.size() >= 32 || !valid_catalog_source(source)) return false;
    for (const auto& current : sources_) {
        if (current.id == source.id || current.endpoint == source.endpoint)
            return false;
    }
    sources_.push_back(std::move(source));
    return true;
}

bool CatalogSourceRegistry::remove(const std::string& id) {
    for (auto it = sources_.begin(); it != sources_.end(); ++it) {
        if (it->id == id) {
            sources_.erase(it);
            return true;
        }
    }
    return false;
}

bool refresh_catalog_from_source(const CatalogSource& source,
                                 const CatalogFetch& fetch,
                                 Catalog& destination,
                                 CatalogRefreshError* error) {
    set_error(error, CatalogRefreshError::none);
    if (!source.enabled) {
        set_error(error, CatalogRefreshError::source_disabled);
        return false;
    }
    if (!valid_catalog_source(source)) {
        set_error(error, CatalogRefreshError::invalid_source);
        return false;
    }
    if (source.format != SourceFormat::catalog_json_v1) {
        set_error(error, CatalogRefreshError::unsupported_format);
        return false;
    }
    if (!fetch) {
        set_error(error, CatalogRefreshError::transport_failed);
        return false;
    }
    std::string body;
    if (!fetch(source.endpoint, kMaxCatalogResponseBytes, body)) {
        set_error(error, CatalogRefreshError::transport_failed);
        return false;
    }
    if (body.size() > kMaxCatalogResponseBytes) {
        set_error(error, CatalogRefreshError::response_too_large);
        return false;
    }
    if (!parse_catalog_json(body, destination)) {
        set_error(error, CatalogRefreshError::invalid_catalog);
        return false;
    }
    return true;
}
}
