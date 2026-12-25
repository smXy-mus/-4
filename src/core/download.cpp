#include "download.hpp"
#include <algorithm>
#include <cctype>
#include <iterator>
#include <utility>
#include <unordered_set>
#include <unordered_map>

namespace hub {
namespace {
std::string filename_key(const std::string& value) {
    std::string key = value;
    for (char& c : key)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return key;
}
bool valid_queue_id(const std::string& id) {
    if (id.empty() || id.size() > 200) return false;
    for (unsigned char c : id)
        if (c < 0x20 || c == 0x7f) return false;
    return true;
}
constexpr std::size_t kMaxQueueItems = 512;
}
bool safe_filename(const std::string& n) {
    if (n.empty() || n.size() > 200 || n == "." || n == "..") return false;
    for (unsigned char c : n)
        if (c < 32 || c == 127 || c == '/' || c == '\\' || c == ':') return false;
    return true;
}
bool supported_http_url(const std::string& u) {
    if (u.empty() || u.size() > 4096) return false;
    for (unsigned char c : u) if (c <= 32 || c == 127) return false;
    std::size_t pos;
    if (u.rfind("https://", 0) == 0) pos = 8;
    else if (u.rfind("http://", 0) == 0) pos = 7;
    else return false;
    const auto end = u.find_first_of("/?#", pos);
    const std::string authority = u.substr(pos, end == std::string::npos ? end : end - pos);
    if (authority.empty() || authority.find('@') != std::string::npos ||
        u.find(static_cast<char>(92), pos) != std::string::npos) return false;
    std::string host, port;
    if (authority[0] == '[') {
        const auto close = authority.find(']');
        if (close == std::string::npos) return false;
        host = authority.substr(1, close - 1);
        if (host.empty() || host.find(':') == std::string::npos) return false;
        for (unsigned char c : host)
            if (!std::isxdigit(c) && c != ':' && c != '.') return false;
        if (close + 1 < authority.size()) {
            if (authority[close + 1] != ':') return false;
            port = authority.substr(close + 2);
        }
    } else {
        const auto colon = authority.rfind(':');
        if (colon != std::string::npos) {
            if (authority.find(':') != colon) return false;
            host = authority.substr(0, colon);
            port = authority.substr(colon + 1);
        } else host = authority;
        if (host.empty() || host.front() == '.' || host.back() == '.') return false;
        std::size_t label_start = 0;
        while (label_start < host.size()) {
            const auto dot = host.find('.', label_start);
            const auto label_end = dot == std::string::npos ? host.size() : dot;
            if (label_end == label_start || host[label_start] == '-' || host[label_end - 1] == '-') return false;
            for (std::size_t i = label_start; i < label_end; ++i) {
                const unsigned char c = static_cast<unsigned char>(host[i]);
                if (!std::isalnum(c) && c != '-') return false;
            }
            if (dot == std::string::npos) break;
            label_start = dot + 1;
        }
    }
    if (!port.empty()) {
        unsigned value = 0;
        for (unsigned char c : port) {
            if (!std::isdigit(c)) return false;
            const unsigned digit = static_cast<unsigned>(c - '0');
            if (value > (65535u - digit) / 10u) return false;
            value = value * 10u + digit;
        }
        if (value == 0) return false;
    } else if ((!authority.empty() && authority.back() == ':') ||
               (authority[0] == '[' && authority.find("]:") != std::string::npos)) return false;
    return true;
}
bool is_torrent_job_url(const std::string& u) {
    const std::string prefix = "torrent://";
    if (u.rfind(prefix, 0) != 0 || u.size() != prefix.size() + 40u) return false;
    return std::all_of(u.begin() + static_cast<std::ptrdiff_t>(prefix.size()), u.end(),
        [](unsigned char c) { return std::isxdigit(c) != 0; });
}
std::string torrent_job_info_hash(const std::string& u) {
    if (!is_torrent_job_url(u)) return {};
    std::string hash = u.substr(10);
    std::transform(hash.begin(), hash.end(), hash.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return hash;
}
bool supported_url(const std::string& u) {
    if (u.empty() || u.size() > 4096) return false;
    if (is_torrent_job_url(u)) return true;
    const std::string prefix = "magnet:?xt=urn:btih:";
    if (u.rfind(prefix, 0) == 0) {
        const auto end = u.find('&', prefix.size());
        const auto hash = u.substr(prefix.size(), end == std::string::npos ? end : end - prefix.size());
        if (hash.size() == 40)
            return std::all_of(hash.begin(), hash.end(), [](unsigned char c) { return std::isxdigit(c) != 0; });
        if (hash.size() == 32)
            return std::all_of(hash.begin(), hash.end(), [](unsigned char c) {
                c = static_cast<unsigned char>(std::toupper(c));
                return (c >= 'A' && c <= 'Z') || (c >= '2' && c <= '7');
            });
        return false;
    }
    return supported_http_url(u);
}
bool Queue::restore(std::vector<Download> snapshot) {
    if (snapshot.size() > kMaxQueueItems) return false;
    std::unordered_set<std::string> ids;
    std::unordered_map<std::string, bool> names_are_torrent_jobs;
    for (auto& d : snapshot) {
        if (!valid_queue_id(d.id) || !safe_filename(d.filename) ||
            !supported_url(d.url) || (d.total && d.received > d.total) ||
            static_cast<unsigned>(d.state) > static_cast<unsigned>(State::failed)) return false;
        if (!ids.insert(d.id).second) return false;
        const auto key = filename_key(d.filename);
        const auto name = names_are_torrent_jobs.find(key);
        if (name != names_are_torrent_jobs.end()) {
            if (!name->second || !is_torrent_job_url(d.url)) return false;
        } else {
            names_are_torrent_jobs.emplace(key, is_torrent_job_url(d.url));
        }
        if (d.state == State::active) d.state = State::queued;
        if (d.state == State::complete && d.total && d.received != d.total) return false;
    }
    items_ = std::move(snapshot);
    return true;
}
Download* Queue::find(const std::string& id) {
    auto it = std::find_if(items_.begin(), items_.end(), [&](const Download& d) { return d.id == id; });
    return it == items_.end() ? nullptr : &*it;
}
bool Queue::add(Download d) {
    if (items_.size() >= kMaxQueueItems || !valid_queue_id(d.id) || find(d.id) ||
        !safe_filename(d.filename) || !supported_url(d.url)) return false;
    const auto key = filename_key(d.filename);
    for (const auto& x : items_)
        if (filename_key(x.filename) == key &&
            !(is_torrent_job_url(x.url) && is_torrent_job_url(d.url))) return false;
    d.received = 0; d.total = 0; d.state = State::queued;
    items_.push_back(std::move(d)); return true;
}
bool Queue::remove(const std::string& id) {
    auto it = std::find_if(items_.begin(), items_.end(),
        [&](const Download& d) { return d.id == id; });
    if (it == items_.end() || it->state == State::active) return false;
    items_.erase(it);
    return true;
}
bool Queue::pause(const std::string& id) {
    auto* d = find(id);
    if (!d || (d->state != State::queued && d->state != State::active)) return false;
    d->state = State::paused; return true;
}
bool Queue::resume(const std::string& id) {
    auto* d = find(id);
    if (!d || (d->state != State::paused && d->state != State::failed)) return false;
    d->state = State::queued; return true;
}
bool Queue::fail(const std::string& id) {
    auto* d = find(id);
    if (!d || (d->state != State::active && d->state != State::queued)) return false;
    d->state = State::failed; return true;
}
bool Queue::finish(const std::string& id) {
    auto* d = find(id);
    if (!d || (d->state != State::active && d->state != State::queued) ||
        (d->total && d->received != d->total)) return false;
    d->total = d->received; d->state = State::complete; return true;
}
bool Queue::progress(const std::string& id, std::uint64_t bytes, std::uint64_t total) {
    auto* d = find(id);
    if (!d || (d->state != State::queued && d->state != State::active) ||
        (bytes < d->received && !is_torrent_job_url(d->url)) ||
        (total && bytes > total) || (d->total && total != d->total)) return false;
    d->received = bytes; d->total = total;
    d->state = total && bytes == total ? State::complete : State::active;
    return true;
}
}
