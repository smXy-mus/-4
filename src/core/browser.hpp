#pragma once
#include "catalog.hpp"
#include <cstddef>
#include <utility>
namespace hub {
// Selection is clamped after filtering; empty lists have no selected game.
class Browser {
public:
    explicit Browser(const Catalog& catalog) : catalog_(catalog) { refresh(); }
    void filter(std::string query, std::string kind = "") {
        query_ = std::move(query); kind_ = std::move(kind); index_ = 0; refresh();
    }
    void refresh() {
        games_ = catalog_.search(query_, kind_);
        if (games_.empty()) index_ = 0;
        else if (index_ >= games_.size()) index_ = games_.size()-1;
    }
    void up() { if (index_ > 0) --index_; }
    void down() { if (index_+1 < games_.size()) ++index_; }
    const Game* selected() const { return games_.empty() ? nullptr : &games_[index_]; }
    std::size_t index() const { return index_; }
    const std::vector<Game>& games() const { return games_; }
private:
    const Catalog& catalog_;
    std::string query_, kind_;
    std::vector<Game> games_;
    std::size_t index_ = 0;
};
}
