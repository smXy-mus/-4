#pragma once
#include "../core/catalog_source.hpp"
#include <cstddef>
#include <string>
#include <mutex>

namespace hub {

// PS4 OpenOrbis HTTPS transport. TLS verification fails closed when the
// platform reports any certificate verification error.
class Ps4CatalogHttp {
public:
    Ps4CatalogHttp() = default;
    ~Ps4CatalogHttp();
    Ps4CatalogHttp(const Ps4CatalogHttp&) = delete;
    Ps4CatalogHttp& operator=(const Ps4CatalogHttp&) = delete;

    bool initialize();
    void shutdown();
    int network_pool_id() const { return net_pool_id_; }
    bool fetch(const std::string& url, std::size_t max_response_bytes,
               std::string& body);
    CatalogFetch callback();

private:
    int net_pool_id_ = -1;
    int ssl_context_id_ = -1;
    int http_context_id_ = -1;
    bool net_initialized_ = false;
    std::recursive_mutex init_mutex_;
    std::mutex fetch_mutex_;
};

} // namespace hub
