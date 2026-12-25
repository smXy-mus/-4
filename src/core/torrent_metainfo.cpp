#include "torrent_metainfo.hpp"
#include "download.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <limits>
#include <map>
#include <string_view>
#include <utility>

namespace hub {
namespace {
constexpr std::size_t kMaxMetainfo = 2u * 1024u * 1024u;
constexpr std::size_t kMaxDepth = 32;
constexpr std::size_t kMaxString = 1024u * 1024u;

struct Node {
    enum class Type { integer, string, list, dict } type;
    std::int64_t integer = 0;
    std::string_view string;
    std::vector<Node> list;
    std::map<std::string, Node> dict;
    std::size_t begin = 0, end = 0;
};

class Parser {
public:
    explicit Parser(const std::vector<std::uint8_t>& b) : data_(b) {}
    bool parse(Node& n) { return value(n, 0) && pos_ == data_.size(); }
private:
    const std::vector<std::uint8_t>& data_;
    std::size_t pos_ = 0;
    bool value(Node& n, std::size_t depth) {
        if (depth > kMaxDepth || pos_ >= data_.size()) return false;
        n.begin = pos_;
        const auto c = data_[pos_];
        if (c == 'i') {
            ++pos_;
            const auto start = pos_;
            while (pos_ < data_.size() && data_[pos_] != 'e') ++pos_;
            if (pos_ == data_.size() || start == pos_) return false;
            std::string_view v(reinterpret_cast<const char*>(data_.data()+start), pos_-start);
            if (v == "-0" || (v.size() > 1 && v[0] == '0') ||
                (v.size() > 2 && v[0] == '-' && v[1] == '0')) return false;
            bool neg = v[0] == '-'; std::size_t i = neg ? 1 : 0;
            if (i == v.size()) return false;
            std::uint64_t x = 0, limit = neg ? (std::uint64_t)INT64_MAX + 1u : INT64_MAX;
            for (; i < v.size(); ++i) {
                if (v[i] < '0' || v[i] > '9') return false;
                unsigned d = unsigned(v[i]-'0');
                if (x > (limit-d)/10u) return false;
                x = x*10u+d;
            }
            n.type = Node::Type::integer;
            n.integer = neg ? (x == (std::uint64_t)INT64_MAX+1u ? INT64_MIN : -std::int64_t(x)) : std::int64_t(x);
            ++pos_; n.end = pos_; return true;
        }
        if (c >= '0' && c <= '9') {
            std::size_t len = 0;
            const std::size_t digits_begin = pos_;
            while (pos_ < data_.size() && data_[pos_] >= '0' && data_[pos_] <= '9') {
                unsigned d = unsigned(data_[pos_++]-'0');
                if (len > (kMaxString-d)/10u) return false;
                len = len*10u+d;
            }
            if ((pos_ - digits_begin > 1 && data_[digits_begin] == '0') ||
                pos_ >= data_.size() || data_[pos_++] != ':' ||
                len > kMaxString || len > data_.size()-pos_) return false;
            n.type = Node::Type::string;
            n.string = std::string_view(reinterpret_cast<const char*>(data_.data()+pos_), len);
            pos_ += len; n.end = pos_; return true;
        }
        if (c == 'l') {
            ++pos_; n.type = Node::Type::list;
            while (pos_ < data_.size() && data_[pos_] != 'e') {
                Node child; if (!value(child, depth+1) || n.list.size() >= 100000) return false;
                n.list.push_back(std::move(child));
            }
            if (pos_ >= data_.size()) return false;
            ++pos_; n.end = pos_; return true;
        }
        if (c == 'd') {
            ++pos_; n.type = Node::Type::dict;
            std::string previous;
            bool have_previous = false;
            while (pos_ < data_.size() && data_[pos_] != 'e') {
                Node key; if (!value(key, depth+1) || key.type != Node::Type::string) return false;
                std::string k(key.string);
                if (have_previous && k <= previous) return false;
                previous = k; have_previous = true;
                Node child; if (!value(child, depth+1)) return false;
                if (!n.dict.emplace(std::move(k), std::move(child)).second) return false;
                if (n.dict.size() > 10000) return false;
            }
            if (pos_ >= data_.size()) return false;
            ++pos_; n.end = pos_; return true;
        }
        return false;
    }
};

const Node* get(const Node& n, const char* key) {
    auto it = n.dict.find(key); return it == n.dict.end() ? nullptr : &it->second;
}

// Small self-contained SHA-1 implementation, used only for the v1 info hash.
std::array<std::uint8_t,20> sha1(const std::uint8_t* data, std::size_t size) {
    std::uint64_t bits = std::uint64_t(size)*8u;
    std::vector<std::uint8_t> msg(data, data+size);
    msg.push_back(0x80);
    while ((msg.size()%64)!=56) msg.push_back(0);
    for (int i=7;i>=0;--i) msg.push_back(std::uint8_t(bits>>(i*8)));
    std::uint32_t h0=0x67452301u,h1=0xEFCDAB89u,h2=0x98BADCFEu,h3=0x10325476u,h4=0xC3D2E1F0u;
    for (std::size_t off=0;off<msg.size();off+=64) {
        std::uint32_t w[80]{};
        for (int i=0;i<16;++i) w[i]=(std::uint32_t(msg[off+i*4])<<24)|(std::uint32_t(msg[off+i*4+1])<<16)|(std::uint32_t(msg[off+i*4+2])<<8)|msg[off+i*4+3];
        for (int i=16;i<80;++i) { auto x=w[i-3]^w[i-8]^w[i-14]^w[i-16]; w[i]=(x<<1)|(x>>31); }
        auto a=h0,b=h1,c=h2,d=h3,e=h4;
        for (int i=0;i<80;++i) {
            std::uint32_t f,k;
            if(i<20){f=(b&c)|((~b)&d);k=0x5A827999u;}
            else if(i<40){f=b^c^d;k=0x6ED9EBA1u;}
            else if(i<60){f=(b&c)|(b&d)|(c&d);k=0x8F1BBCDCu;}
            else{f=b^c^d;k=0xCA62C1D6u;}
            auto rot=(a<<5)|(a>>27); auto temp=rot+f+e+k+w[i];
            e=d;d=c;c=(b<<30)|(b>>2);b=a;a=temp;
        }
        h0+=a;h1+=b;h2+=c;h3+=d;h4+=e;
    }
    std::array<std::uint8_t,20> out{}; std::uint32_t hs[]={h0,h1,h2,h3,h4};
    for(int i=0;i<5;++i) for(int j=0;j<4;++j) out[i*4+j]=std::uint8_t(hs[i]>>(24-j*8));
    return out;
}
bool fail(std::string* e, const char* why) { if(e)*e=why; return false; }
}

bool parse_torrent_metainfo(const std::vector<std::uint8_t>& bytes, TorrentMeta& out, std::string* error) {
    if (bytes.empty() || bytes.size() > kMaxMetainfo) return fail(error,"metainfo size out of bounds");
    Node root;
    Parser parser(bytes);
    if (!parser.parse(root) || root.type != Node::Type::dict) return fail(error,"invalid bencode");
    const Node* info=get(root,"info");
    if (!info || info->type!=Node::Type::dict) return fail(error,"missing info dictionary");
    if (get(*info,"meta version") || get(*info,"file tree")) return fail(error,"BitTorrent v2 is unsupported");
    const Node* name=get(*info,"name");
    const Node* length=get(*info,"length");
    const Node* files=get(*info,"files");
    const Node* piece_len=get(*info,"piece length");
    const Node* pieces=get(*info,"pieces");
    if(!name||name->type!=Node::Type::string||
       !piece_len||piece_len->type!=Node::Type::integer||!pieces||pieces->type!=Node::Type::string)
        return fail(error,"missing or invalid v1 fields");
    std::string root_name(name->string);
    if(!safe_filename(root_name)) return fail(error,"unsafe torrent root name");
    if(piece_len->integer<=0 || piece_len->integer>16*1024*1024)
        return fail(error,"invalid piece length");
    TorrentMeta tmp;
    tmp.name=root_name;
    tmp.multi_file = files != nullptr;
    tmp.piece_length=std::uint32_t(piece_len->integer);
    auto add_tracker = [&](const std::string& url) {
        if (!supported_http_url(url)) return true; // UDP and unknown schemes are not supported yet.
        if (std::find(tmp.announce_urls.begin(), tmp.announce_urls.end(), url) == tmp.announce_urls.end()) {
            if (tmp.announce_urls.size() >= 32u) return false;
            tmp.announce_urls.push_back(url);
        }
        return true;
    };
    if (const Node* announce = get(root, "announce")) {
        if (announce->type != Node::Type::string ||
            !add_tracker(std::string(announce->string)))
            return fail(error, "invalid or excessive announce URL");
    }
    if (const Node* announce_list = get(root, "announce-list")) {
        if (announce_list->type != Node::Type::list || announce_list->list.size() > 32u)
            return fail(error, "invalid announce-list");
        for (const Node& tier : announce_list->list) {
            if (tier.type != Node::Type::list) return fail(error, "invalid announce-list tier");
            for (const Node& tracker : tier.list) {
                if (tracker.type != Node::Type::string ||
                    !add_tracker(std::string(tracker.string)))
                    return fail(error, "invalid or excessive announce URL");
            }
        }
    }
    std::uint64_t total=0;
    if (files) {
        if (files->type!=Node::Type::list || files->list.empty() || files->list.size()>4096)
            return fail(error,"invalid multi-file list or file-count limit exceeded");
        std::map<std::string,std::uint64_t> paths;
        for (const Node& entry : files->list) {
            if (entry.type!=Node::Type::dict) return fail(error,"invalid multi-file entry");
            const Node* file_length=get(entry,"length");
            const Node* path=get(entry,"path");
            if (!file_length || file_length->type!=Node::Type::integer || file_length->integer<0 ||
                !path || path->type!=Node::Type::list || path->list.empty() || path->list.size()>32)
                return fail(error,"invalid multi-file path or length");
            std::string relative;
            for (const Node& component : path->list) {
                if (component.type!=Node::Type::string) return fail(error,"non-string path component");
                std::string part(component.string);
                if (!safe_filename(part)) return fail(error,"unsafe multi-file path component");
                if (!relative.empty()) relative.push_back('/');
                relative += part;
            }
            const auto file_size=static_cast<std::uint64_t>(file_length->integer);
            if (file_size > 8ull*1024ull*1024ull*1024ull-total)
                return fail(error,"multi-file total size limit exceeded");
            total += file_size;
            if (!paths.emplace(relative,file_size).second)
                return fail(error,"duplicate multi-file path");
            tmp.files.push_back({std::move(relative),file_size});
        }
        for (const auto& item : paths) {
            std::string prefix=item.first;
            for (std::size_t slash=prefix.find('/'); slash!=std::string::npos;
                 slash=prefix.find('/',slash+1)) {
                if (paths.find(prefix.substr(0,slash))!=paths.end())
                    return fail(error,"multi-file path is both file and directory");
            }
        }
    } else {
        if (!length || length->type!=Node::Type::integer || length->integer<0)
            return fail(error,"missing or invalid single-file length");
        total=static_cast<std::uint64_t>(length->integer);
        if (total>8ull*1024ull*1024ull*1024ull) return fail(error,"torrent size limit exceeded");
        tmp.files.push_back({root_name,total});
    }
    const std::uint64_t piece_count= total==0 ? 0 : (total+tmp.piece_length-1)/tmp.piece_length;
    if(piece_count>100000 || pieces->string.size()!=piece_count*20u)
        return fail(error,"piece hash count mismatch or limit exceeded");
    const auto digest=sha1(bytes.data()+info->begin,info->end-info->begin);
    static const char hex[]="0123456789abcdef";
    tmp.total_size=total;
    tmp.piece_hashes.assign(pieces->string.begin(),pieces->string.end());
    for(auto b:digest){tmp.info_hash_hex.push_back(hex[b>>4]);tmp.info_hash_hex.push_back(hex[b&15]);}
    out=std::move(tmp); if(error)error->clear(); return true;
}

bool verify_torrent_piece(const TorrentMeta& meta, std::size_t piece_index,
                          const std::vector<std::uint8_t>& piece) {
    if (meta.piece_length == 0 || piece_index >= meta.piece_hashes.size()/20u ||
        meta.piece_hashes.size()%20u != 0) return false;
    const std::uint64_t offset = std::uint64_t(piece_index) * meta.piece_length;
    if (offset >= meta.total_size) return false;
    const std::uint64_t expected = std::min<std::uint64_t>(meta.piece_length, meta.total_size-offset);
    if (piece.size() != expected) return false;
    const auto digest = sha1(piece.data(), piece.size());
    const std::size_t hash_offset = piece_index*20u;
    return std::equal(digest.begin(), digest.end(), meta.piece_hashes.begin()+hash_offset);
}
}
