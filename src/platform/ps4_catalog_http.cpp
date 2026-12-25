#include "ps4_catalog_http.hpp"

#include "../core/download.hpp"
#include <orbis/Http.h>
#include <orbis/Net.h>
#include <orbis/Ssl.h>
#include <orbis/Sysmodule.h>
#include <algorithm>
#include <cstdint>
#include <limits>

namespace hub {
namespace {
constexpr std::size_t kNetPoolBytes = 64u * 1024u;
constexpr std::uint32_t kConnectTimeoutUs = 10u * 1000u * 1000u;
constexpr std::uint32_t kResolveTimeoutUs = 10u * 1000u * 1000u;
constexpr std::uint32_t kSendTimeoutUs = 10u * 1000u * 1000u;
constexpr std::size_t kReadChunkBytes = 8u * 1024u;
constexpr const char* kUserAgent = "PS4-Game-Hub/0.1";

std::int32_t verify_tls_certificate(std::int32_t, std::uint32_t verify_error,
                                    void* const[], std::int32_t, void*) {
    // Never override a certificate verification failure.
    return verify_error == 0 ? 1 : 0;
}

bool load_internal_module(OrbisSysModuleInternal module) {
    const auto result = sceSysmoduleLoadModuleInternal(module);
    return static_cast<std::int32_t>(result) >= 0;
}
}

Ps4CatalogHttp::~Ps4CatalogHttp() {
    shutdown();
}

bool Ps4CatalogHttp::initialize() {
    std::lock_guard<std::recursive_mutex> lock(init_mutex_);
    if (http_context_id_ >= 0) return true;

    if (!load_internal_module(ORBIS_SYSMODULE_INTERNAL_NET) ||
        !load_internal_module(ORBIS_SYSMODULE_INTERNAL_SSL) ||
        !load_internal_module(ORBIS_SYSMODULE_INTERNAL_HTTP)) {
        shutdown();
        return false;
    }

    if (sceNetInit() < 0) {
        shutdown();
        return false;
    }
    net_initialized_ = true;

    net_pool_id_ = sceNetPoolCreate("GameHubNet", static_cast<std::int32_t>(kNetPoolBytes), 0);
    if (net_pool_id_ < 0) {
        shutdown();
        return false;
    }

    ssl_context_id_ = sceSslInit(SSL_POOLSIZE);
    if (ssl_context_id_ < 0) {
        shutdown();
        return false;
    }

    http_context_id_ = sceHttpInit(net_pool_id_, ssl_context_id_, LIBHTTP_POOLSIZE);
    if (http_context_id_ < 0) {
        shutdown();
        return false;
    }
    return true;
}

void Ps4CatalogHttp::shutdown() {
    std::lock_guard<std::recursive_mutex> lock(init_mutex_);
    if (http_context_id_ >= 0) {
        sceHttpTerm(http_context_id_);
        http_context_id_ = -1;
    }
    if (ssl_context_id_ >= 0) {
        sceSslTerm();
        ssl_context_id_ = -1;
    }
    if (net_pool_id_ >= 0) {
        sceNetPoolDestroy(net_pool_id_);
        net_pool_id_ = -1;
    }
    if (net_initialized_) {
        sceNetTerm();
        net_initialized_ = false;
    }
}

bool Ps4CatalogHttp::fetch(const std::string& url, std::size_t max_response_bytes,
                           std::string& body) {
    std::lock_guard<std::mutex> request_lock(fetch_mutex_);
    body.clear();
    if (max_response_bytes == 0 || max_response_bytes > 1024u * 1024u ||
        !supported_http_url(url) || !initialize()) {
        return false;
    }

    int template_id = -1;
    int connection_id = -1;
    int request_id = -1;
    bool success = false;

    template_id = sceHttpCreateTemplate(http_context_id_, kUserAgent,
                                        ORBIS_HTTP_VERSION_1_1, 1);
    if (template_id < 0) goto cleanup;

    // Tracker announces may use HTTP or HTTPS. Catalog callers independently
    // require HTTPS; when HTTPS is used, certificate errors remain fatal.
    if (url.rfind("https://", 0) == 0 &&
        sceHttpsSetSslCallback(template_id, verify_tls_certificate, nullptr) < 0)
        goto cleanup;
    if (sceHttpSetConnectTimeOut(template_id, kConnectTimeoutUs) < 0 ||
        sceHttpSetResolveTimeOut(template_id, kResolveTimeoutUs) < 0 ||
        sceHttpSetSendTimeOut(template_id, kSendTimeoutUs) < 0) goto cleanup;

    connection_id = sceHttpCreateConnectionWithURL(template_id, url.c_str(), 0);
    if (connection_id < 0) goto cleanup;

    request_id = sceHttpCreateRequestWithURL(connection_id, ORBIS_METHOD_GET,
                                              url.c_str(), 0);
    if (request_id < 0 || sceHttpSendRequest(request_id, nullptr, 0) < 0)
        goto cleanup;

    {
        std::int32_t status_code = 0;
        if (sceHttpGetStatusCode(request_id, &status_code) < 0 || status_code != 200)
            goto cleanup;
    }

    {
        std::int32_t length_type = ORBIS_HTTP_CONTENTLEN_NOT_FOUND;
        std::size_t content_length = 0;
        if (sceHttpGetResponseContentLength(request_id, &length_type, &content_length) >= 0 &&
            length_type == ORBIS_HTTP_CONTENTLEN_EXIST &&
            content_length > max_response_bytes) goto cleanup;
    }

    {
        std::uint8_t buffer[kReadChunkBytes];
        for (;;) {
            const int read = sceHttpReadData(request_id, buffer,
                                             static_cast<std::uint32_t>(sizeof(buffer)));
            if (read < 0) goto cleanup;
            if (read == 0) {
                success = true;
                break;
            }
            const auto count = static_cast<std::size_t>(read);
            if (count > max_response_bytes - body.size()) goto cleanup;
            body.append(reinterpret_cast<const char*>(buffer), count);
        }
    }

cleanup:
    if (request_id >= 0) sceHttpDeleteRequest(request_id);
    if (connection_id >= 0) sceHttpDeleteConnection(connection_id);
    if (template_id >= 0) sceHttpDeleteTemplate(template_id);
    if (!success) body.clear();
    return success;
}

CatalogFetch Ps4CatalogHttp::callback() {
    return [this](const std::string& url, std::size_t limit, std::string& body) {
        return fetch(url, limit, body);
    };
}
} // namespace hub
