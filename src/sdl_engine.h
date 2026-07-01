#pragma once

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <unordered_map>
#include <string>
#include <vector>
#include "sdl_controller.h"

class SDL_Engine {
public:
    // Structure to hold texture data and its destination rectangle
    struct Texture {
        SDL_Texture* tex = nullptr;
        SDL_FRect rect = { 0, 0, 0, 0 };
    };

private:
    // Window and Renderer properties
    const char* window_name;
    int width;
    int height;
    SDL_InitFlags init_flags;
    SDL_WindowFlags window_flags;

    // SDL Handles
    SDL_Window* window = nullptr;
    SDL_Gamepad* gamepad = nullptr;

    // Internal storage for loaded textures
    std::unordered_map<std::string, Texture> TextureMap;

    // Private helper to find and open the first available gamepad
    SDL_Gamepad* Connect_First_Controller();

public:
    // Public handles for external access (RenderEngine needs the renderer)
    SDL_Renderer* renderer = nullptr;
    SDL_Controller* controller = nullptr;

    // Constructor & Destructor
    SDL_Engine(const char* window_name, int w, int h, 
               SDL_InitFlags init_flags = SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD, 
               SDL_WindowFlags window_flags = SDL_WINDOW_RESIZABLE);
    ~SDL_Engine();

    // Texture Management
    void CreateTexture(const std::string& name, const char* path, SDL_FRect initialRect);
    void TexturePosition(const std::string& name, float x, float y, float w, float h);
    void RenderTexture(const std::string& name);

    // UI Rendering
    // Returns the usable content rect inside the panel (below the accent bar,
    // with padding already applied) so callers don't duplicate this inset math.
    SDL_FRect drawPanel(SDL_Renderer* renderer, SDL_FRect rect, SDL_FColor bgColor, SDL_FColor borderColor, SDL_FColor accent);
};