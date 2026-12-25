#include "catalog.hpp"
#include "download.hpp"
#include <algorithm>
#include <cctype>
#include <unordered_set>
#include <utility>
namespace hub {
static std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
static bool has_display_control(const std::string& value) {
    for (unsigned char c : value)
        if (c < 0x20 || c == 0x7f) return true;
    return false;
}
bool valid_game(const Game& g) {
    if (g.id.empty() || g.id.size() > 200 || g.title.empty() || g.title.size() > 256 ||
        g.description.size() > 4096 || has_display_control(g.id) ||
        has_display_control(g.title) || (g.kind != "ps4" && g.kind != "homebrew")) return false;
    if (!supported_url(g.download_url)) return false;
    if (!g.cover_url.empty() && !supported_http_url(g.cover_url)) return false;
    return true;
}
bool Catalog::replace(std::vector<Game> games) {
    std::unordered_set<std::string> ids;
    for (const auto& g : games) if (!valid_game(g) || !ids.insert(g.id).second) return false;
    games_ = std::move(games);
    return true;
}
std::vector<Game> Catalog::search(const std::string& query, const std::string& kind) const {
    std::vector<Game> result;
    const auto needle = lower(query);
    for (const auto& g : games_) {
        if ((!kind.empty() && g.kind != kind) || lower(g.title).find(needle) == std::string::npos) continue;
        result.push_back(g);
    }
    return result;
}
}
