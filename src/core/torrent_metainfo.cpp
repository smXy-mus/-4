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
    if (get(*info,"files")) return fail(error,"multi-file torrents are not supported yet");
    const Node* name=get(*info,"name");
    const Node* length=get(*info,"length");
    const Node* piece_len=get(*info,"piece length");
    const Node* pieces=get(*info,"pieces");
    if(!name||name->type!=Node::Type::string||!length||length->type!=Node::Type::integer||
       !piece_len||piece_len->type!=Node::Type::integer||!pieces||pieces->type!=Node::Type::string)
        return fail(error,"missing or invalid v1 fields");
    std::string filename(name->string);
    if(!safe_filename(filename)) return fail(error,"unsafe torrent filename");
    if(length->integer<0 || piece_len->integer<=0 || piece_len->integer>16*1024*1024)
        return fail(error,"invalid size or piece length");
    std::uint64_t total=std::uint64_t(length->integer);
    std::uint64_t count= total==0 ? 0 : (total+std::uint64_t(piece_len->integer)-1)/std::uint64_t(piece_len->integer);
    if(count>100000 || pieces->string.size()!=count*20u) return fail(error,"piece hash count mismatch or limit exceeded");
    const auto digest=sha1(bytes.data()+info->begin,info->end-info->begin);
    static const char hex[]="0123456789abcdef";
    TorrentMeta tmp; tmp.name=std::move(filename); tmp.total_size=total;
    tmp.piece_length=std::uint32_t(piece_len->integer);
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
