#include "SDL_Engine.h"

SDL_Engine::SDL_Engine(const char* name, int w, int h) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        SDL_Log("[SDL] Init Failed: %s", SDL_GetError());
        return;
    }

    window = SDL_CreateWindow(name, w, h, SDL_WINDOW_RESIZABLE);
    if (!window) return;

    // VSync enabled for smoother drone simulation
    renderer = SDL_CreateRenderer(window, nullptr);
    if (!renderer) return;

    // Connect controller
    int count = 0;
    SDL_JoystickID* gamepads = SDL_GetGamepads(&count);
    if (count > 0) {
        SDL_Gamepad* gp = SDL_OpenGamepad(gamepads[0]);
        controller = std::make_unique<SDL_Controller>(gp);
    }
    SDL_free(gamepads);

    initialized = true;
}

SDL_Engine::~SDL_Engine() {
    for (auto& [name, tex] : textureMap) {
        SDL_DestroyTexture(tex.tex);
    }
    
    // unique_ptr handles 'controller' deletion automatically here
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
}

void SDL_Engine::RenderTexture(const std::string& name) {
    auto it = textureMap.find(name);
    if (it != textureMap.end()) {
        SDL_RenderTexture(renderer, it->second.tex, nullptr, &it->second.rect);
    }
}

void SDL_Engine::DrawHUDPanel(SDL_FRect rect, SDL_FColor bgColor, SDL_FColor borderColor) {
    // Background
    SDL_SetRenderDrawColorFloat(renderer, bgColor.r, bgColor.g, bgColor.b, bgColor.a);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderFillRect(renderer, &rect);

    // Border
    SDL_SetRenderDrawColorFloat(renderer, borderColor.r, borderColor.g, borderColor.b, borderColor.a);
    SDL_RenderRect(renderer, &rect);
}