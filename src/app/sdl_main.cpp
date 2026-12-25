#include "browser.hpp"
#include "download.hpp"
#include "pixel_text.hpp"
#include <SDL.h>
#include <cstdio>
#include <string>

int main(int, char**) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) return 1;
    SDL_Window* w = SDL_CreateWindow("PS4 Game Hub", SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED, 1280, 720, SDL_WINDOW_SHOWN);
    SDL_Renderer* r = w ? SDL_CreateRenderer(w, -1, SDL_RENDERER_ACCELERATED) : nullptr;
    if (!r) { if (w) SDL_DestroyWindow(w); SDL_Quit(); return 1; }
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
        if (d.state==hub::State::paused || d.state==hub::State::failed) queue.resume(d.id);
        else if (d.state==hub::State::queued || d.state==hub::State::active) queue.pause(d.id);
    };
    auto erase_selected = [&]() {
        if (!queue_focus || queue_index>=queue.items().size()) return;
        const auto id=queue.items()[queue_index].id;
        if (queue.remove(id) && queue_index>=queue.items().size() && queue_index>0) --queue_index;
    };
    auto switch_focus = [&]() { queue_focus=!queue_focus; };
    auto enqueue = [&]() {
        if (auto* g=browser.selected()) queue.add({g->id,g->download_url,g->id+".pkg"});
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
        SDL_RenderPresent(r); SDL_Delay(16);
    }
    if (pad) SDL_GameControllerClose(pad);
    SDL_DestroyRenderer(r); SDL_DestroyWindow(w); SDL_Quit(); return 0;
}
