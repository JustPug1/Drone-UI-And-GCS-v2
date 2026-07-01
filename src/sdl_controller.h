#pragma once
#include <SDL3/SDL.h>
#include <iostream>

class SDL_Controller {
public:
    struct InputState {
        bool btn_A = false, btn_B = false, btn_X = false, btn_Y = false;
        float axis_rX = 0.0f, axis_rY = 0.0f, axis_lX = 0.0f, axis_lY = 0.0f;
        float tr_right = 0.0f, tr_left = 0.0f;
    };

    InputState input;

private:
    SDL_Gamepad* gamepad = nullptr;
    const int DEADZONE = 8000;

public:
    SDL_Controller(SDL_Gamepad* attachedGamepad);
    ~SDL_Controller(); // Handle gamepad closing here

    void update();
    bool isConnected() const;
    const char* getName() const;
};