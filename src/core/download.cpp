#include "download.hpp"
#include <algorithm>
#include <cctype>
#include <utility>

namespace hub {
bool safe_filename(const std::string& n) {
    if (n.empty() || n.size() > 200 || n == "." || n == "..") return false;
    for (unsigned char c : n)
        if (c < 32 || c == 127 || c == '/' || c == '\\' || c == ':') return false;
    return true;
}
bool supported_url(const std::string& u) {
    const auto starts = [&](const char* p) { return u.rfind(p, 0) == 0; };
    if (starts("magnet:?xt=urn:btih:")) return u.size() > 19;
    if (!starts("https://") && !starts("http://")) return false;
    auto pos = u.find("://") + 3;
    auto end = u.find_first_of("/?#", pos);
    if (end == std::string::npos) end = u.size();
    return end > pos && u.find_first_of(" \t\r\n") == std::string::npos;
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
bool Queue::progress(const std::string& id, std::uint64_t bytes, std::uint64_t total) {
    auto* d = find(id);
    if (!d || (d->state != State::queued && d->state != State::active) ||
        bytes < d->received || (total && bytes > total) || (d->total && total != d->total)) return false;
    d->received = bytes; d->total = total;
    d->state = total && bytes == total ? State::complete : State::active;
    return true;
}
}
