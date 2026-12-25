#include "browser.hpp"
#include "download.hpp"
#include <iostream>
#include <string>
int main() {
    hub::Catalog catalog;
    catalog.replace({
        {"demo1","Homebrew demo","Local example; no network transfer","", "https://example.org/demo.pkg","homebrew"},
        {"demo2","PS4 demo","Local example; no network transfer","", "https://example.org/demo2.pkg","ps4"}
    });
    hub::Browser browser(catalog);
    hub::Queue queue;
    std::string command;
    for (;;) {
        std::cout << "\nCatalog (demo)\n";
        const auto& games = browser.games();
        for (std::size_t i=0; i<games.size(); ++i)
            std::cout << (i == browser.index() ? "> " : "  ") << games[i].title << "\n";
        std::cout << "u/d move, a queue selected, p pause, r resume, q quit\n";
        std::cout << "Queue:\n";
        for (const auto& d : queue.items()) {
            const char* state = d.state == hub::State::paused ? "paused" : "queued";
            std::cout << d.id << " " << d.filename << " " << state << "\n";
        }
        if (!std::getline(std::cin, command) || command == "q") break;
        if (command == "u") browser.up();
        else if (command == "d") browser.down();
        else if (command == "a") {
            if (const auto* g = browser.selected())
                if (!queue.add({g->id, g->download_url, g->id + ".pkg"}))
                    std::cout << "Already queued or invalid\n";
        } else if (command == "p" || command == "r") {
            std::string id;
            std::cout << "ID: ";
            if (!std::getline(std::cin,id)) break;
            bool ok = command == "p" ? queue.pause(id) : queue.resume(id);
            if (!ok) std::cout << "Invalid transition\n";
        }
    }
}
