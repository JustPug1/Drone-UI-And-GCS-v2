#include "sdl_controller.h"

SDL_Controller::SDL_Controller(SDL_Gamepad* attachedGamepad) : gamepad(attachedGamepad) {
    if (gamepad) {
        SDL_Log("[Controller] Attached: %s", SDL_GetGamepadName(gamepad));
    }
}

SDL_Controller::~SDL_Controller() {
    if (gamepad) {
        SDL_CloseGamepad(gamepad);
        SDL_Log("[Controller] Closed gamepad resource.");
    }
}

void SDL_Controller::update() {
    if (!gamepad || !SDL_GamepadConnected(gamepad)) return;

    // Buttons
    input.btn_A = SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_SOUTH);
    input.btn_B = SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_EAST);
    input.btn_X = SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_WEST);
    input.btn_Y = SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_NORTH);

    // Lambda for normalization and deadzone
    auto processAxis = [this](SDL_GamepadAxis axis) -> float {
        int16_t raw = SDL_GetGamepadAxis(gamepad, axis);
        if (SDL_abs(raw) < DEADZONE) return 0.0f;
        return static_cast<float>(raw) / 32767.0f;
    };

    input.axis_lX = processAxis(SDL_GAMEPAD_AXIS_LEFTX);
    input.axis_lY = processAxis(SDL_GAMEPAD_AXIS_LEFTY);
    input.axis_rX = processAxis(SDL_GAMEPAD_AXIS_RIGHTX);
    input.axis_rY = processAxis(SDL_GAMEPAD_AXIS_RIGHTY);

    input.tr_left  = static_cast<float>(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER)) / 32767.0f;
    input.tr_right = static_cast<float>(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) / 32767.0f;
}

bool SDL_Controller::isConnected() const {
    return gamepad != nullptr && SDL_GamepadConnected(gamepad);
}

const char* SDL_Controller::getName() const {
    if (!gamepad) return "None";
    const char* name = SDL_GetGamepadName(gamepad);
    return name ? name : "Unknown Controller";
}