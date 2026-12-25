#include "catalog_source.hpp"
#include "download.hpp"
#include <unordered_set>
#include <utility>

namespace hub {
bool valid_catalog_source(const CatalogSource& s) {
    if (s.id.empty() || s.id.size() > 64 || s.name.empty() || s.name.size() > 128)
        return false;
    for (unsigned char c : s.id) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
    }
    // Remote catalogs must use TLS. This is transport validation only;
    // publisher authenticity is represented separately by SourceTrust.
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
    for (const auto& source : sources) {
        if (!valid_catalog_source(source) || !ids.insert(source.id).second)
            return false;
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
}
