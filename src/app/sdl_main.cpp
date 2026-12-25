#include "browser.hpp"
#include "download.hpp"
#include "pixel_text.hpp"
#include "queue_file.hpp"
#include <SDL.h>
#include <cstdio>
#include <string>

int main(int argc, char** argv) {
    const std::string queue_path = argc > 1 ? argv[1] : "queue.snapshot";
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\\n", SDL_GetError());
        return 1;
    }
    SDL_Window* w = SDL_CreateWindow("PS4 Game Hub", SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED, 1280, 720, SDL_WINDOW_SHOWN);
    if (!w) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_Renderer* r = nullptr;
#if defined(__ORBIS__) || defined(PS4)
    // The official OpenOrbis SDL2 sample uses a software renderer over the
    // window surface; do the same instead of assuming an accelerated backend.
    SDL_Surface* screen = SDL_GetWindowSurface(w);
    if (screen) r = SDL_CreateSoftwareRenderer(screen);
#else
    r = SDL_CreateRenderer(w, -1, SDL_RENDERER_ACCELERATED);
    if (!r) r = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
#endif
    if (!r) {
        std::fprintf(stderr, "SDL renderer creation failed: %s\\n", SDL_GetError());
        SDL_DestroyWindow(w);
        SDL_Quit();
        return 1;
    }
    SDL_RenderSetLogicalSize(r, 1280, 720);
    SDL_GameController* pad = nullptr;
    auto open_pad = [&]() {
        if (pad) return;
        for (int i=0; i<SDL_NumJoysticks(); ++i)
            if (SDL_IsGameController(i) && (pad=SDL_GameControllerOpen(i))) break;
    };
    open_pad();
    hub::Catalog catalog;
    catalog.replace({
        {"demo1","Homebrew demo","","","https://example.org/demo.pkg","homebrew"},
        {"demo2","PS4 demo","","","https://example.org/demo2.pkg","ps4"}
    });
    hub::Browser browser(catalog);
    hub::Queue queue;
    const bool restored = hub::load_queue_file(queue_path, queue);
    bool storage_warning = false;
    auto persist = [&]() {
        if (!hub::save_queue_file(queue_path, queue)) storage_warning = true;
    };
    bool running=true;
    bool queue_focus=false;
    std::size_t queue_index=0;
    auto move = [&](int delta) {
        if (!queue_focus) { if (delta<0) browser.up(); else browser.down(); return; }
        if (delta<0 && queue_index>0) --queue_index;
        if (delta>0 && queue_index+1<queue.items().size()) ++queue_index;
    };
    auto toggle = [&]() {
        if (!queue_focus || queue_index>=queue.items().size()) return;
        const auto d=queue.items()[queue_index];
        bool changed = false;
        if (d.state==hub::State::paused || d.state==hub::State::failed) changed = queue.resume(d.id);
        else if (d.state==hub::State::queued || d.state==hub::State::active) changed = queue.pause(d.id);
        if (changed) persist();
    };
    auto erase_selected = [&]() {
        if (!queue_focus || queue_index>=queue.items().size()) return;
        const auto id=queue.items()[queue_index].id;
        if (queue.remove(id)) {
            if (queue_index>=queue.items().size() && queue_index>0) --queue_index;
            persist();
        }
    };
    auto switch_focus = [&]() { queue_focus=!queue_focus; };
    auto enqueue = [&]() {
        if (auto* g=browser.selected()) {
            if (queue.add({g->id,g->download_url,g->id+".pkg"})) persist();
        }
    };
    auto button = [&](int b) {
        if (b==SDL_CONTROLLER_BUTTON_DPAD_UP) move(-1);
        if (b==SDL_CONTROLLER_BUTTON_DPAD_DOWN) move(1);
        if (b==SDL_CONTROLLER_BUTTON_A) { if (queue_focus) toggle(); else enqueue(); }
        if (b==SDL_CONTROLLER_BUTTON_X) erase_selected();
        if (b==SDL_CONTROLLER_BUTTON_DPAD_LEFT || b==SDL_CONTROLLER_BUTTON_DPAD_RIGHT) switch_focus();
        if (b==SDL_CONTROLLER_BUTTON_B) running=false;
    };
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type==SDL_QUIT) running=false;
            if (e.type==SDL_CONTROLLERDEVICEADDED) open_pad();
            if (e.type==SDL_CONTROLLERDEVICEREMOVED && pad &&
                SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))==e.cdevice.which) {
                SDL_GameControllerClose(pad); pad=nullptr; open_pad();
            }
            if (e.type==SDL_CONTROLLERBUTTONDOWN && pad &&
                SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))==e.cbutton.which)
                button(e.cbutton.button);
            if (e.type==SDL_KEYDOWN && !e.key.repeat) {
                if (e.key.keysym.sym==SDLK_UP) move(-1);
                if (e.key.keysym.sym==SDLK_DOWN) move(1);
                if (e.key.keysym.sym==SDLK_RETURN) { if (queue_focus) toggle(); else enqueue(); }
                if (e.key.keysym.sym==SDLK_DELETE) erase_selected();
                if (e.key.keysym.sym==SDLK_LEFT || e.key.keysym.sym==SDLK_RIGHT) switch_focus();
                if (e.key.keysym.sym==SDLK_ESCAPE) running=false;
            }
        }
        SDL_SetRenderDrawColor(r,18,22,30,255); SDL_RenderClear(r);
        const auto& games=browser.games();
        SDL_SetRenderDrawColor(r,235,240,248,255);
        hubui::text(r,80,30,"PS4 GAME HUB",4);
        hubui::text(r,850,45,"QUEUE",3);
        if (games.empty()) hubui::text(r,105,125,"NO GAMES IN CATALOG",2);
        if (queue.items().empty()) hubui::text(r,850,105,"QUEUE EMPTY",2);
        if (restored) hubui::text(r,850,75,"QUEUE RESTORED",2);
        if (storage_warning) hubui::text(r,850,600,"SAVE FAILED",2);
        for (std::size_t i=0;i<games.size();++i) {
            SDL_Rect row{80,100+int(i)*90,700,70};
            if (!queue_focus && i==browser.index()) SDL_SetRenderDrawColor(r,52,115,180,255);
            else SDL_SetRenderDrawColor(r,42,49,60,255);
            SDL_RenderFillRect(r,&row);
            SDL_SetRenderDrawColor(r,245,245,245,255);
            hubui::text(r,105,row.y+23,games[i].title,3);
        }
        // Queue entries are displayed as labels.
        SDL_SetRenderDrawColor(r,90,175,125,255);
        for (std::size_t i=0;i<queue.items().size() && i<10;++i) {
            if (queue_focus && i==queue_index) SDL_SetRenderDrawColor(r,52,115,180,255);
            if (!(queue_focus && i==queue_index)) SDL_SetRenderDrawColor(r,90,175,125,255);
            SDL_Rect bar{850,100+int(i)*40,300,32}; SDL_RenderFillRect(r,&bar);
            SDL_SetRenderDrawColor(r,18,22,30,255);
            hubui::text(r,860,108+int(i)*40,queue.items()[i].id + " " + (queue.items()[i].state==hub::State::queued ? "QUEUED" : queue.items()[i].state==hub::State::active ? "DOWNLOADING" : queue.items()[i].state==hub::State::paused ? "PAUSED" : queue.items()[i].state==hub::State::complete ? "COMPLETE" : "FAILED"),2);
            SDL_SetRenderDrawColor(r,90,175,125,255);
        }
        SDL_SetRenderDrawColor(r,235,240,248,255);
        hubui::text(r,80,650,"LEFT RIGHT FOCUS A ADD/TOGGLE X REMOVE DELETE BACK",3);
        SDL_RenderPresent(r);
#if defined(__ORBIS__) || defined(PS4)
        if (SDL_UpdateWindowSurface(w) != 0)
            std::fprintf(stderr, "SDL_UpdateWindowSurface failed: %s\\n", SDL_GetError());
#endif
        SDL_Delay(16);
    }
    persist();
    if (pad) SDL_GameControllerClose(pad);
    SDL_DestroyRenderer(r); SDL_DestroyWindow(w); SDL_Quit(); return 0;
}
