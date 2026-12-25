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
bool valid_game(const Game& g) {
    if (g.id.empty() || g.title.empty() || (g.kind != "ps4" && g.kind != "homebrew")) return false;
    if (!supported_url(g.download_url)) return false;
    if (!g.cover_url.empty() && g.cover_url.rfind("https://", 0) != 0) return false;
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
