#pragma once
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <unordered_map>
#include <string>
#include <memory>
#include "SDL_Controller.h"

class SDL_Engine {
public:
    struct Texture {
        SDL_Texture* tex = nullptr;
        SDL_FRect rect = {0, 0, 0, 0};
    };

private:
    std::unordered_map<std::string, Texture> textureMap;
    bool initialized = false;

public:
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    std::unique_ptr<SDL_Controller> controller; // RAII management

    SDL_Engine(const char* name, int w, int h);
    ~SDL_Engine();

    void CreateTexture(const std::string& name, const char* path, SDL_FRect rect);
    void RenderTexture(const std::string& name);
    void DrawHUDPanel(SDL_FRect rect, SDL_FColor bgColor, SDL_FColor borderColor);
    
    // Check if engine is actually running
    bool isRunning() const { return initialized; }
};