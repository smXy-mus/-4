#include "queue_store.hpp"
#include <charconv>
#include <limits>
#include <utility>
namespace hub {
namespace {
void field(std::string& out, const std::string& value) {
    out += std::to_string(value.size()); out.push_back('\n'); out += value;
}
bool number(const std::string& s, std::size_t& pos, std::uint64_t& value) {
    const auto end = s.find('\n', pos);
    if (end == std::string::npos || end == pos) return false;
    value = 0;
    const char* first = s.data() + pos;
    const char* last = s.data() + end;
    auto parsed = std::from_chars(first, last, value);
    if (parsed.ec != std::errc{} || parsed.ptr != last) return false;
    pos = end + 1; return true;
}
bool read_field(const std::string& s, std::size_t& pos, std::string& value) {
    std::uint64_t size;
    if (!number(s, pos, size) || size > 65536 || size > s.size() - pos) return false;
    value.assign(s.data() + pos, static_cast<std::size_t>(size));
    pos += static_cast<std::size_t>(size); return true;
}
}
std::string serialize_queue(const Queue& q) {
    std::string out = "HUBQ1\n" + std::to_string(q.items().size()) + "\n";
    for (const auto& d : q.items()) {
        field(out, d.id); field(out, d.url); field(out, d.filename);
        field(out, std::to_string(d.total)); field(out, std::to_string(d.received));
        const auto state = d.state == State::active ? State::queued : d.state;
        field(out, std::to_string(static_cast<unsigned>(state)));
    }
    return out;
}
bool deserialize_queue(const std::string& data, Queue& queue) {
    if (data.rfind("HUBQ1\n", 0) != 0) return false;
    std::size_t pos = 6;
    std::uint64_t count;
    // Match Queue::restore limits before reserving memory or parsing records.
    if (!number(data, pos, count) || count > 512) return false;
    std::vector<Download> items; items.reserve(static_cast<std::size_t>(count));
    for (std::uint64_t i = 0; i < count; ++i) {
        Download d; std::string total, received, state;
        if (!read_field(data,pos,d.id) || !read_field(data,pos,d.url) ||
            !read_field(data,pos,d.filename) || !read_field(data,pos,total) ||
            !read_field(data,pos,received) || !read_field(data,pos,state)) return false;
        auto parse = [](const std::string& s, std::uint64_t& v) {
            if (s.empty()) return false;
            auto r = std::from_chars(s.data(),s.data()+s.size(),v);
            return r.ec == std::errc{} && r.ptr == s.data()+s.size();
        };
        std::uint64_t st;
        if (!parse(total,d.total) || !parse(received,d.received) || !parse(state,st) ||
            st > static_cast<unsigned>(State::failed)) return false;
        d.state = static_cast<State>(st);
        items.push_back(std::move(d));
    }
    if (pos != data.size()) return false;
    return queue.restore(std::move(items));
}
}
