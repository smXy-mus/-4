#pragma once
#include <string>
#include <vector>
namespace hub {
struct Game {
    std::string id, title, description, cover_url, download_url, kind;
};
bool valid_game(const Game& game);
class Catalog {
public:
    // Atomic replacement: on invalid input the previous catalog remains intact.
    bool replace(std::vector<Game> games);
    std::vector<Game> search(const std::string& query, const std::string& kind = "") const;
    const std::vector<Game>& items() const { return games_; }
private:
    std::vector<Game> games_;
};
}
