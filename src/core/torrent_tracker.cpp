#include "torrent_tracker.hpp"
#include "download.hpp"
#include <algorithm>
#include <limits>
#include <unordered_set>

namespace hub {
namespace {
constexpr std::size_t kMaxResponse = 256u * 1024u;
constexpr std::size_t kMaxPeers = 512u;
void set_error(std::string* out, const char* value) { if (out) *out = value; }
std::string decimal(std::uint64_t value) { return std::to_string(value); }
std::string escape_binary(const std::uint8_t* bytes, std::size_t size) {
    static const char hex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(size * 3u);
    for (std::size_t i = 0; i < size; ++i) {
        out.push_back('%');
        out.push_back(hex[bytes[i] >> 4]);
        out.push_back(hex[bytes[i] & 15u]);
    }
    return out;
}
class Reader {
public:
    explicit Reader(const std::vector<std::uint8_t>& data) : data_(data) {}
    bool top(TorrentTrackerResponse& out) {
        if (!take('d')) return false;
        bool got_peers = false;
        std::unordered_set<std::string> keys;
        while (peek() != 'e') {
            if (++nodes_ > 4096u) return false;
            std::string key;
            if (!string(key) || !keys.insert(key).second) return false;
            if (key == "interval" || key == "min interval" ||
                key == "complete" || key == "incomplete") {
                std::uint64_t value = 0;
                if (!integer(value) || value > 86400u * 30u) return false;
                if (key == "interval") out.interval = static_cast<std::uint32_t>(value);
                else if (key == "min interval") out.min_interval = static_cast<std::uint32_t>(value);
                else if (key == "complete") out.complete = static_cast<std::uint32_t>(value);
                else out.incomplete = static_cast<std::uint32_t>(value);
            } else if (key == "failure reason") {
                if (!string(out.failure_reason) || out.failure_reason.size() > 1024u) return false;
            } else if (key == "peers") {
                out.peers.clear();
                if (peek() >= '0' && peek() <= '9') {
                    // BEP 3 compact IPv4 peer list.
                    std::string compact;
                    if (!string(compact) || compact.size() % 6u != 0 ||
                        compact.size() / 6u > kMaxPeers) return false;
                    for (std::size_t i = 0; i < compact.size(); i += 6u) {
                        TorrentTrackerPeer peer;
                        for (std::size_t b = 0; b < 4; ++b)
                            peer.address[b] = static_cast<std::uint8_t>(compact[i + b]);
                        peer.port = static_cast<std::uint16_t>(
                            (static_cast<unsigned char>(compact[i + 4]) << 8) |
                             static_cast<unsigned char>(compact[i + 5]));
                        if (peer.port == 0) return false;
                        out.peers.push_back(peer);
                    }
                } else if (!peer_dictionary_list(out.peers)) {
                    return false;
                }
                got_peers = true;
            } else {
                if (!skip(0)) return false;
            }
        }
        if (!take('e') || pos_ != data_.size() || !got_peers) return false;
        return out.failure_reason.empty() && out.interval >= 1u;
    }
private:
    bool parse_ipv4(const std::string& text, std::array<std::uint8_t,4>& address) {
        std::size_t pos = 0;
        for (std::size_t part = 0; part < 4; ++part) {
            if (pos >= text.size()) return false;
            unsigned value = 0;
            std::size_t digits = 0;
            while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') {
                value = value * 10u + static_cast<unsigned>(text[pos++] - '0');
                if (++digits > 3u || value > 255u) return false;
            }
            if (digits == 0) return false;
            address[part] = static_cast<std::uint8_t>(value);
            if (part != 3) {
                if (pos >= text.size() || text[pos++] != '.') return false;
            }
        }
        return pos == text.size();
    }
    bool peer_dictionary_list(std::vector<TorrentTrackerPeer>& peers) {
        if (!take('l')) return false;
        while (peek() != 'e') {
            if (pos_ >= data_.size() || peers.size() >= kMaxPeers || ++nodes_ > 4096u)
                return false;
            if (!take('d')) return false;
            std::unordered_set<std::string> keys;
            std::string ip;
            std::uint64_t port = 0;
            bool got_ip = false, got_port = false;
            while (peek() != 'e') {
                std::string key;
                if (pos_ >= data_.size() || !string(key) || !keys.insert(key).second)
                    return false;
                if (key == "ip") {
                    if (!string(ip) || ip.size() > 64u) return false;
                    got_ip = true;
                } else if (key == "port") {
                    if (!integer(port) || port == 0 || port > 65535u) return false;
                    got_port = true;
                } else if (key == "peer id") {
                    std::string ignored;
                    if (!string(ignored) || ignored.size() != 20u) return false;
                } else if (!skip(0)) {
                    return false;
                }
            }
            if (!take('e') || !got_ip || !got_port) return false;
            TorrentTrackerPeer peer;
            if (!parse_ipv4(ip, peer.address)) continue; // IPv6/hostnames are not supported by this transport.
            peer.port = static_cast<std::uint16_t>(port);
            peers.push_back(peer);
        }
        return take('e');
    }
    char peek() const { return pos_ < data_.size() ? static_cast<char>(data_[pos_]) : '\0'; }
    bool take(char c) {
        if (peek() != c) return false;
        ++pos_;
        return true;
    }
    bool string(std::string& out) {
        if (pos_ >= data_.size() || data_[pos_] < '0' || data_[pos_] > '9') return false;
        std::size_t length = 0;
        if (data_[pos_] == '0') {
            ++pos_;
            if (peek() == ':') ++pos_;
            else return false;
        } else {
            while (pos_ < data_.size() && data_[pos_] >= '0' && data_[pos_] <= '9') {
                const unsigned digit = data_[pos_++] - '0';
                if (length > (kMaxResponse - digit) / 10u) return false;
                length = length * 10u + digit;
            }
            if (!take(':')) return false;
        }
        if (length > data_.size() - pos_) return false;
        out.assign(reinterpret_cast<const char*>(data_.data() + pos_), length);
        pos_ += length;
        return true;
    }
    bool integer(std::uint64_t& out) {
        if (!take('i')) return false;
        bool negative = false;
        if (peek() == '-') { negative = true; ++pos_; }
        if (pos_ >= data_.size() || data_[pos_] < '0' || data_[pos_] > '9') return false;
        if (data_[pos_] == '0') {
            ++pos_;
            if (negative || !take('e')) return false;
            out = 0;
            return true;
        }
        std::uint64_t value = 0;
        while (pos_ < data_.size() && data_[pos_] >= '0' && data_[pos_] <= '9') {
            const unsigned digit = data_[pos_++] - '0';
            if (value > (std::numeric_limits<std::uint64_t>::max() - digit) / 10u) return false;
            value = value * 10u + digit;
        }
        if (!take('e') || negative) return false;
        out = value;
        return true;
    }
    bool skip(unsigned depth) {
        if (depth > 16u || pos_ >= data_.size()) return false;
        if (peek() == 'i') { std::uint64_t ignored = 0; return integer_any(ignored); }
        if (peek() >= '0' && peek() <= '9') { std::string ignored; return string(ignored); }
        if (peek() == 'l') {
            ++pos_;
            while (peek() != 'e') { if (pos_ >= data_.size() || !skip(depth + 1u)) return false; }
            return take('e');
        }
        if (peek() == 'd') {
            ++pos_;
            std::unordered_set<std::string> keys;
            while (peek() != 'e') {
                if (pos_ >= data_.size() || ++nodes_ > 4096u) return false;
                std::string key;
                if (!string(key) || !keys.insert(key).second || !skip(depth + 1u)) return false;
            }
            return take('e');
        }
        return false;
    }
    bool integer_any(std::uint64_t& out) {
        if (!take('i')) return false;
        bool negative = false;
        if (peek() == '-') { negative = true; ++pos_; }
        if (pos_ >= data_.size() || data_[pos_] < '0' || data_[pos_] > '9') return false;
        if (data_[pos_] == '0') {
            ++pos_;
            if (negative || !take('e')) return false;
            out = 0;
            return true;
        }
        std::uint64_t value = 0;
        while (pos_ < data_.size() && data_[pos_] >= '0' && data_[pos_] <= '9') {
            const unsigned digit = data_[pos_++] - '0';
            if (value > (std::numeric_limits<std::uint64_t>::max() - digit) / 10u) return false;
            value = value * 10u + digit;
        }
        if (!take('e')) return false;
        out = negative ? 0 : value;
        return true;
    }
    const std::vector<std::uint8_t>& data_;
    std::size_t pos_ = 0;
    std::size_t nodes_ = 0;
};
}
bool build_torrent_tracker_announce_url(
    const std::string& tracker_url,
    const std::array<std::uint8_t, 20>& info_hash,
    const std::array<std::uint8_t, 20>& peer_id,
    std::uint16_t listen_port,
    std::uint64_t uploaded, std::uint64_t downloaded, std::uint64_t left,
    bool started, std::string& announce_url) {
    announce_url.clear();
    if (!supported_http_url(tracker_url) || tracker_url.find('#') != std::string::npos) return false;
    announce_url = tracker_url;
    announce_url += tracker_url.find('?') == std::string::npos ? "?" : "&";
    announce_url += "info_hash=" + escape_binary(info_hash.data(), info_hash.size());
    announce_url += "&peer_id=" + escape_binary(peer_id.data(), peer_id.size());
    announce_url += "&port=" + decimal(listen_port);
    announce_url += "&uploaded=" + decimal(uploaded);
    announce_url += "&downloaded=" + decimal(downloaded);
    announce_url += "&left=" + decimal(left);
    announce_url += "&compact=1&numwant=50";
    if (started) announce_url += "&event=started";
    if (announce_url.size() > 4096u) { announce_url.clear(); return false; }
    return true;
}
bool parse_torrent_tracker_response(const std::vector<std::uint8_t>& bytes,
                                    TorrentTrackerResponse& out, std::string* error) {
    out = TorrentTrackerResponse{};
    if (bytes.empty() || bytes.size() > kMaxResponse) {
        set_error(error, "tracker response size invalid");
        return false;
    }
    Reader reader(bytes);
    if (!reader.top(out)) {
        out = TorrentTrackerResponse{};
        set_error(error, "invalid or unsupported tracker bencode");
        return false;
    }
    if (error) error->clear();
    return true;
}
}
