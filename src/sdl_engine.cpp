#include "sdl_engine.h"
#include <iostream>

SDL_Engine::SDL_Engine(const char* window_name, int w, int h, SDL_InitFlags init_flags, SDL_WindowFlags window_flags) {
    this->window_name = window_name;
    this->width = w;
    this->height = h;
    this->init_flags = init_flags;
    this->window_flags = window_flags;

    // Initialize SDL
    if (!SDL_Init(this->init_flags)) {
        std::cerr << "[SDL] Failed to initialize SDL: " << SDL_GetError() << std::endl;
        return;
    }
    std::cout << "[SDL] SDL Initialized Successfully!" << std::endl;

    // Create Window
    this->window = SDL_CreateWindow(this->window_name, this->width, this->height, this->window_flags);
    if (this->window == nullptr) {
        std::cerr << "[SDL] Failed to create a window: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return;
    }

    // Create Renderer
    this->renderer = SDL_CreateRenderer(this->window, nullptr);
    if (this->renderer == nullptr) {
        std::cerr << "[SDL] Failed to create renderer: " << SDL_GetError() << std::endl;
        SDL_DestroyWindow(window);
        SDL_Quit();
        return;
    }

    // Initialize Controller
    this->controller = new SDL_Controller(Connect_First_Controller());
    if (this->controller == nullptr) {
        std::cerr << "[SDL] Warning: No controller detected or failed to init controller." << std::endl;
    }
}

SDL_Engine::~SDL_Engine() {
    std::cout << "[SDL] Starting SDL_Engine cleanup..." << std::endl;

    // Clean up textures
    for (auto const& [name, tex] : TextureMap) {
        SDL_DestroyTexture(tex.tex);
    }
    TextureMap.clear();

    // NOTE: `gamepad` and `controller`'s internal handle are the SAME SDL_Gamepad*
    // (this->gamepad is handed to `new SDL_Controller(...)` in the constructor).
    // SDL_Controller owns and closes it; closing it here too would be a double-close
    // on an already-freed handle.
    if (controller) {
        delete controller;
        std::cout << "[SDL] SDL_Controller object deleted." << std::endl;
    }
    gamepad = nullptr;

    if (renderer) {
        SDL_DestroyRenderer(renderer);
        std::cout << "[SDL] Renderer destroyed." << std::endl;
    }

    if (window) {
        SDL_DestroyWindow(window);
        std::cout << "[SDL] Window destroyed." << std::endl;
    }

    SDL_Quit();
    std::cout << "[SDL] SDL Shutdown complete." << std::endl;
}

SDL_Gamepad* SDL_Engine::Connect_First_Controller() {
    int count = 0;
    SDL_JoystickID* gamepads = SDL_GetGamepads(&count);
   
    if (count > 0) {
        this->gamepad = SDL_OpenGamepad(gamepads[0]);
        if (this->gamepad) {
            SDL_Log("[SDL] Successfully connected to: %s", SDL_GetGamepadName(this->gamepad));
        }
    }
    
    SDL_free(gamepads); // Clean up the list returned by SDL
    return this->gamepad;
}

void SDL_Engine::CreateTexture(const std::string& name, const char* path, SDL_FRect initialRect) {
    if (TextureMap.find(name) != TextureMap.end()) return;

    // Load surface using SDL_image
    SDL_Surface* surf = IMG_Load(path);
    if (!surf) {
        std::cerr << "[SDL] Failed to load image " << path << ": " << SDL_GetError() << std::endl;
        return;
    }

    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surf);
    SDL_DestroySurface(surf);

    if (!tex) {
        std::cerr << "[SDL] Failed to create texture from surface: " << SDL_GetError() << std::endl;
        return;
    }

    TextureMap[name] = { tex, initialRect };
    std::cout << "[SDL] Successfully loaded texture: " << name << std::endl;
}

void SDL_Engine::TexturePosition(const std::string& name, float x, float y, float w, float h) {
    if (TextureMap.contains(name)) {
        TextureMap[name].rect = { x, y, w, h };
    }
}

void SDL_Engine::RenderTexture(const std::string& name) {
    if (TextureMap.contains(name)) {
        const auto& tex = TextureMap[name];
        SDL_RenderTexture(renderer, tex.tex, nullptr, &tex.rect);
    } else {
        std::cout << "[SDL] Texture not found: " << name << std::endl;
    }
}

SDL_FRect SDL_Engine::drawPanel(SDL_Renderer* renderer, SDL_FRect rect, SDL_FColor bgColor, SDL_FColor borderColor, SDL_FColor accent) {
    // 1. Apply a 6-pixel gap so panels don't touch each other
    rect.x += 6; rect.y += 6;
    rect.w -= 12; rect.h -= 12;
    
    // 2. Draw the filled background of the panel (with alpha transparency)
    SDL_SetRenderDrawColor(renderer, 
        (Uint8)(bgColor.r * 255), (Uint8)(bgColor.g * 255), (Uint8)(bgColor.b * 255), 200);
    SDL_RenderFillRect(renderer, &rect);

    // // 2. Draw a bright border
    // SDL_SetRenderDrawColor(renderer, 
    //     (Uint8)(borderColor.r * 255), (Uint8)(borderColor.g * 255), (Uint8)(borderColor.b * 255), 255);
    // SDL_RenderRect(renderer, &rect);

    SDL_FRect accentRect = {rect.x, rect.y, rect.w, 3.0f};
    SDL_SetRenderDrawColor(renderer, (Uint8)(accent.r * 255), (Uint8)(accent.g * 255), (Uint8)(accent.b * 255), 255);
    SDL_RenderFillRect(renderer, &accentRect);

    // 3. Hand back the usable content area (below the accent bar, with padding)
    // so callers don't have to re-derive this panel's internal inset math.
    const float pad = 16.0f;
    return SDL_FRect{ rect.x + pad, rect.y + accentRect.h + 10.0f, rect.w - 2.0f * pad, rect.h - accentRect.h - 10.0f - pad };
}