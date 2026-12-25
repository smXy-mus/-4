#include "download.hpp"
#include <algorithm>
#include <cctype>
#include <iterator>
#include <utility>

namespace hub {
bool safe_filename(const std::string& n) {
    if (n.empty() || n.size() > 200 || n == "." || n == "..") return false;
    for (unsigned char c : n)
        if (c < 32 || c == 127 || c == '/' || c == '\\' || c == ':') return false;
    return true;
}
bool supported_url(const std::string& u) {
    for (unsigned char c : u) if (c <= 32 || c == 127) return false;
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
    std::size_t pos;
    if (u.rfind("https://", 0) == 0) pos = 8;
    else if (u.rfind("http://", 0) == 0) pos = 7;
    else return false;
    auto end = u.find_first_of("/?#", pos);
    if (end == std::string::npos) end = u.size();
    return end > pos && u.find('@', pos) >= end && u.find(static_cast<char>(92), pos) == std::string::npos;
}
Download* Queue::find(const std::string& id) {
    auto it = std::find_if(items_.begin(), items_.end(), [&](const Download& d) { return d.id == id; });
    return it == items_.end() ? nullptr : &*it;
}
bool Queue::add(Download d) {
    if (d.id.empty() || find(d.id) || !safe_filename(d.filename) || !supported_url(d.url)) return false;
    for (const auto& x : items_) if (x.filename == d.filename) return false;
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
        bytes < d->received || (total && bytes > total) || (d->total && total != d->total)) return false;
    d->received = bytes; d->total = total;
    d->state = total && bytes == total ? State::complete : State::active;
    return true;
}
}
