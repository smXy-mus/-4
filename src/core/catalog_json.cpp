#include "catalog_json.hpp"
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace hub {
namespace {
constexpr std::size_t kMaxDocumentBytes = 1024u * 1024u;
constexpr std::size_t kMaxGames = 500;
constexpr unsigned kMaxDepth = 16;

struct Value {
    enum class Type { string, number, boolean, null_value, array, object } type;
    std::string text;
    std::vector<Value> array;
    std::vector<std::pair<std::string, Value>> object;
};

class Parser {
public:
    explicit Parser(const std::string& input) : input_(input) {}
    bool parse(Value& out) {
        if (input_.size() > kMaxDocumentBytes) return false;
        skip();
        if (!value(out, 0)) return false;
        skip();
        return pos_ == input_.size();
    }
private:
    const std::string& input_;
    std::size_t pos_ = 0;
    std::size_t nodes_ = 0;

    void skip() {
        while (pos_ < input_.size() &&
               (input_[pos_] == ' ' || input_[pos_] == '\t' ||
                input_[pos_] == '\r' || input_[pos_] == '\n')) ++pos_;
    }
    bool take(char c) {
        skip();
        if (pos_ >= input_.size() || input_[pos_] != c) return false;
        ++pos_;
        return true;
    }
    static void utf8(std::string& out, std::uint32_t cp) {
        if (cp <= 0x7f) out.push_back(static_cast<char>(cp));
        else if (cp <= 0x7ff) {
            out.push_back(static_cast<char>(0xc0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
        } else if (cp <= 0xffff) {
            out.push_back(static_cast<char>(0xe0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
        } else {
            out.push_back(static_cast<char>(0xf0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3f)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
        }
    }
    bool hex4(std::uint32_t& cp) {
        if (input_.size() - pos_ < 4) return false;
        cp = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = input_[pos_++];
            cp <<= 4;
            if (c >= '0' && c <= '9') cp |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') cp |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') cp |= static_cast<unsigned>(c - 'A' + 10);
            else return false;
        }
        return true;
    }
    static bool valid_utf8(const std::string& s) {
        for (std::size_t i = 0; i < s.size();) {
            const unsigned char c = static_cast<unsigned char>(s[i]);
            if (c <= 0x7f) { ++i; continue; }
            std::uint32_t cp = 0;
            std::size_t count = 0;
            if (c >= 0xc2 && c <= 0xdf) { cp = c & 0x1f; count = 1; }
            else if (c >= 0xe0 && c <= 0xef) { cp = c & 0x0f; count = 2; }
            else if (c >= 0xf0 && c <= 0xf4) { cp = c & 0x07; count = 3; }
            else return false;
            if (s.size() - i <= count) return false;
            for (std::size_t j = 1; j <= count; ++j) {
                const unsigned char next = static_cast<unsigned char>(s[i + j]);
                if ((next & 0xc0) != 0x80) return false;
                cp = (cp << 6) | (next & 0x3f);
            }
            if ((count == 1 && cp < 0x80) || (count == 2 && cp < 0x800) ||
                (count == 3 && cp < 0x10000) || cp > 0x10ffff ||
                (cp >= 0xd800 && cp <= 0xdfff)) return false;
            i += count + 1;
        }
        return true;
    }
    bool string(std::string& out) {
        if (!take('"')) return false;
        out.clear();
        while (pos_ < input_.size()) {
            const unsigned char c = static_cast<unsigned char>(input_[pos_++]);
            if (c == '"') return valid_utf8(out);
            if (c < 0x20) return false;
            if (c != '\\') { out.push_back(static_cast<char>(c)); continue; }
            if (pos_ >= input_.size()) return false;
            const char e = input_[pos_++];
            switch (e) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    std::uint32_t cp = 0;
                    if (!hex4(cp)) return false;
                    if (cp >= 0xd800 && cp <= 0xdbff) {
                        if (input_.size() - pos_ < 2 || input_[pos_] != '\\' || input_[pos_ + 1] != 'u') return false;
                        pos_ += 2;
                        std::uint32_t low = 0;
                        if (!hex4(low) || low < 0xdc00 || low > 0xdfff) return false;
                        cp = 0x10000 + ((cp - 0xd800) << 10) + (low - 0xdc00);
                    } else if (cp >= 0xdc00 && cp <= 0xdfff) return false;
                    utf8(out, cp);
                    break;
                }
                default: return false;
            }
        }
        return false;
    }
    bool value(Value& out, unsigned depth) {
        if (depth > kMaxDepth || ++nodes_ > 6000) return false;
        skip();
        if (pos_ >= input_.size()) return false;
        if (input_[pos_] == '"') {
            out.type = Value::Type::string;
            return string(out.text);
        }
        if (input_[pos_] == '[') {
            out.type = Value::Type::array;
            ++pos_; skip();
            if (take(']')) return true;
            while (true) {
                if (out.array.size() >= kMaxGames) return false;
                Value item;
                if (!value(item, depth + 1)) return false;
                out.array.push_back(std::move(item));
                skip();
                if (take(']')) return true;
                if (!take(',')) return false;
            }
        }
        if (input_[pos_] == '{') {
            out.type = Value::Type::object;
            ++pos_; skip();
            if (take('}')) return true;
            while (true) {
                if (out.object.size() >= 16) return false;
                std::string key;
                if (!string(key) || !take(':')) return false;
                for (const auto& member : out.object) if (member.first == key) return false;
                Value item;
                if (!value(item, depth + 1)) return false;
                out.object.emplace_back(std::move(key), std::move(item));
                skip();
                if (take('}')) return true;
                if (!take(',')) return false;
            }
        }
        if (input_.compare(pos_, 4, "true") == 0) {
            pos_ += 4; out.type = Value::Type::boolean; out.text = "true"; return true;
        }
        if (input_.compare(pos_, 5, "false") == 0) {
            pos_ += 5; out.type = Value::Type::boolean; out.text = "false"; return true;
        }
        if (input_.compare(pos_, 4, "null") == 0) {
            pos_ += 4; out.type = Value::Type::null_value; return true;
        }
        if (input_[pos_] == '-' || (input_[pos_] >= '0' && input_[pos_] <= '9')) {
            const std::size_t start = pos_;
            if (input_[pos_] == '-') ++pos_;
            if (pos_ >= input_.size()) return false;
            if (input_[pos_] == '0') ++pos_;
            else {
                if (input_[pos_] < '1' || input_[pos_] > '9') return false;
                while (pos_ < input_.size() && input_[pos_] >= '0' && input_[pos_] <= '9') ++pos_;
            }
            if (pos_ < input_.size() && (input_[pos_] == '.' || input_[pos_] == 'e' || input_[pos_] == 'E')) return false;
            out.type = Value::Type::number;
            out.text = input_.substr(start, pos_ - start);
            return true;
        }
        return false;
    }
};

const Value* member(const Value& object, const std::string& key) {
    if (object.type != Value::Type::object) return nullptr;
    for (const auto& entry : object.object) if (entry.first == key) return &entry.second;
    return nullptr;
}
bool string_field(const Value& object, const char* key, std::string& out, bool required) {
    const Value* v = member(object, key);
    if (!v) { out.clear(); return !required; }
    if (v->type != Value::Type::string) return false;
    out = v->text;
    return true;
}
bool only_keys(const Value& object, const std::vector<std::string>& allowed) {
    if (object.type != Value::Type::object) return false;
    for (const auto& entry : object.object) {
        bool found = false;
        for (const auto& key : allowed) if (entry.first == key) { found = true; break; }
        if (!found) return false;
    }
    return true;
}
}

bool parse_catalog_json(const std::string& json, Catalog& catalog) {
    Value root;
    if (!Parser(json).parse(root) || root.type != Value::Type::object ||
        !only_keys(root, {"schema_version", "games"})) return false;
    const Value* version = member(root, "schema_version");
    const Value* games = member(root, "games");
    if (!version || version->type != Value::Type::number || version->text != "1" ||
        !games || games->type != Value::Type::array || games->array.size() > kMaxGames) return false;

    std::vector<Game> parsed;
    parsed.reserve(games->array.size());
    for (const auto& item : games->array) {
        if (!only_keys(item, {"id", "title", "description", "cover_url", "download_url", "kind"})) return false;
        Game game;
        if (!string_field(item, "id", game.id, true) ||
            !string_field(item, "title", game.title, true) ||
            !string_field(item, "description", game.description, false) ||
            !string_field(item, "cover_url", game.cover_url, false) ||
            !string_field(item, "download_url", game.download_url, true) ||
            !string_field(item, "kind", game.kind, true) ||
            !valid_game(game)) return false;
        parsed.push_back(std::move(game));
    }
    return catalog.replace(std::move(parsed));
}
}
