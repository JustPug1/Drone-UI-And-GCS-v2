#include <SDL3/SDL.h>
#include <iostream>
#include <cmath>
#include <exception>
#include "render_engine.h"
#include "sdl_engine.h"
#include "python_manager.h"
#include "hud_renderer.h"

const int FPS = 120;
const int RADIO_HZ = 150;
const int INIT_WIDTH = 1920;
const int INIT_HEIGHT = 1080;

// Maps -1.0 to 1.0 (Axes) or 0.0 to 1.0 (Throttle) into 1000-2000 PWM
int floatToPWM(float val, bool isBipolar = true) {
    if (isBipolar) {
        // Standard mapping for Roll/Pitch/Yaw (Center = 1500)
        return (int)(1500.0f + (val * 500.0f));
    } else {
        // Corrected mapping for Gamepad Throttle (Bottom = 1000, Top = 2000)
        // We flip 'val' because SDL -1.0 is Up.
        float normalized = (-val + 1.0f) / 2.0f; // Maps -1..1 to 0..1
        return (int)(1000.0f + (normalized * 1000.0f));
    }
}

int main(int argc, char* argv[]) {
    DroneTelemetry data;
    int w, h;

    // BUG FIX: Set delta_x to 0 so the drone is actually centered!
    float delta_x = 0.0f, delta_y = 0.0f, delta_z = 2.0f;

    bool running = true, isArmed = false;

    const Uint64 nsPerFrame = 1000000000 / FPS;
    const Uint64 nsPerRadio = 1000000000 / RADIO_HZ;

    Uint64 lastRenderTime = SDL_GetTicksNS();
    Uint64 lastRadioTime = SDL_GetTicksNS();
    Uint64 currentTime = SDL_GetTicksNS();

    SDL_Engine* sdl = new SDL_Engine("GCS Visualizer", INIT_WIDTH, INIT_HEIGHT);
    RenderEngine* engine = new RenderEngine(INIT_WIDTH, INIT_HEIGHT, sdl->renderer);

    // The CRSF link needs real hardware (a radio on a serial/COM port). Don't let a
    // missing radio take the whole GCS down with it - fall back to a "NO SIGNAL"
    // state in the UI so the app is still usable (and testable) without hardware.
    PythonManager* py = nullptr;
    try {
        py = new PythonManager("crsf_radio");
    } catch (const std::exception& ex) {
        std::cerr << "[GCS] Radio link unavailable: " << ex.what() << std::endl;
        std::cerr << "[GCS] Continuing without telemetry/control link." << std::endl;
    }

    // --- Custom Color Palette ---

    // 042142 (Deep Navy) - Perfect for the main background
    SDL_FColor panelBg = {37.0f / 255.0f, 40.0f / 255.0f, 80.0f / 255.0f, 1.0f};
    // 153C6A (Dark Blue) - Great for subtle inner borders
    SDL_FColor panelBorder = {37.0f / 255.0f, 40.0f / 255.0f, 80.0f / 255.0f, 1.0f};

    // 3DE0FC (Bright Cyan) - The high-tech accent header
    SDL_FColor accentColor = {139.0f / 255.0f, 140.0f / 255.0f, 122.0f / 255.0f, 1.0f};

    // 2475AC (Medium Blue) - telemetry graphs / gauge tracks
    SDL_FColor graphColor = {36.0f/255.0f, 117.0f/255.0f, 172.0f/255.0f, 1.0f};

    // 733E85 (Deep Purple) - "Disarmed" state
    SDL_FColor colorDisarmed = {115.0f/255.0f, 62.0f/255.0f, 133.0f/255.0f, 1.0f};

    // E977F5 (Neon Pink) - "Armed" active state
    SDL_FColor colorArmed = {233.0f/255.0f, 119.0f/255.0f, 245.0f/255.0f, 1.0f};

    HudTheme theme;
    theme.accent       = accentColor;
    theme.graph        = graphColor;
    theme.armed        = colorArmed;
    theme.disarmed     = colorDisarmed;
    theme.textPrimary  = {0.92f, 0.94f, 0.98f, 1.0f};
    theme.textDim      = {0.55f, 0.60f, 0.72f, 1.0f};
    theme.ok           = {0.25f, 0.85f, 0.45f, 1.0f};
    theme.warn         = {0.95f, 0.75f, 0.20f, 1.0f};
    theme.danger       = {0.92f, 0.25f, 0.25f, 1.0f};

    HudRenderer* hud = new HudRenderer(sdl->renderer, theme);

    SDL_Event e;

    // Variable to track button state so we don't toggle arm/disarm every single millisecond
    bool lastBtnA = false;

    while (running) {
        currentTime = SDL_GetTicksNS();
        SDL_GetRenderOutputSize(sdl->renderer, &w, &h);

        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) running = false;
        }

        // 1. RADIO UPDATE LOOP (150Hz)
        if (currentTime - lastRadioTime >= nsPerRadio) {
            sdl->controller->update();

            // --- Arming Sequence Logic ---
            bool currentBtnA = sdl->controller->input.btn_A;

            // Detect "Rising Edge" (button just pressed down)
            if (currentBtnA && !lastBtnA) {
                isArmed = !isArmed; // Toggle the state

                if (isArmed) {
                    std::cout << "[GCS] SYSTEM ARMED - PROPS SPINNING" << std::endl;
                } else {
                    std::cout << "[GCS] SYSTEM DISARMED - MOTORS OFF" << std::endl;
                }
            }
            lastBtnA = currentBtnA;

            // --- Control Data Processing ---
            if (py) {
                if (isArmed) {
                    // Convert controller axes to PWM
                    // Assuming: Left Stick Y = Throttle, Left Stick X = Yaw, Right Stick = Roll/Pitch
                    int pwm_roll  = floatToPWM(sdl->controller->input.axis_rX);
                    int pwm_pitch = floatToPWM(sdl->controller->input.axis_rY);
                    int pwm_yaw   = floatToPWM(sdl->controller->input.axis_lX);
                    int pwm_thr   = floatToPWM(sdl->controller->input.axis_lY, false); // Unipolar

                    py->sendControlData(pwm_roll, pwm_pitch, pwm_yaw, pwm_thr, isArmed);
                } else {
                    // If disarmed, send "Idle" values (Throttle 1000, others 1500)
                    py->sendControlData(1500, 1500, 1500, 1000, isArmed);
                }
            }

            lastRadioTime = currentTime;
        }

        // 2. RENDER UPDATE LOOP (120 FPS)
        if (currentTime - lastRenderTime >= nsPerFrame) {
            // Clear to deep blue palette
            SDL_SetRenderDrawColor(sdl->renderer, 10, 10, 15, 255);
            SDL_RenderClear(sdl->renderer);

            float fw = (float)w;
            float fh = (float)h;

            // Draw panel backgrounds - each call returns the panel's inner content rect
            SDL_FRect leftContent = sdl->drawPanel(sdl->renderer, {0, 0, fw * 0.25f, fh * 0.80f}, panelBg, panelBorder, accentColor);
            sdl->drawPanel(sdl->renderer, {fw * 0.25f, 0, fw * 0.50f, fh * 0.80f}, panelBg, panelBorder, accentColor);
            SDL_FRect rightContent = sdl->drawPanel(sdl->renderer, {fw * 0.75f, 0, fw * 0.25f, fh * 0.80f}, panelBg, panelBorder, accentColor);
            SDL_FRect bottomContent = sdl->drawPanel(sdl->renderer, {0, fh * 0.80f, fw, fh * 0.20f}, panelBg, panelBorder, accentColor);

            // Telemetry Update
            data = py ? py->getTelemetry() : DroneTelemetry{};

            // Left panel: telemetry readout
            hud->drawTelemetryPanel(leftContent, data, py != nullptr);

            // Right panel: live joystick input (buttons + axes)
            hud->drawControlPanel(rightContent, sdl->controller->input, sdl->controller->isConnected(), sdl->controller->getName());

            // Bottom bar: armed/disarmed status
            hud->drawStatusBar(bottomContent, isArmed);

            // Drone Rendering
            SDL_Rect centerVP = {(int)(fw * 0.25f), 0, (int)(fw * 0.50f), (int)(fh * 0.80f)};
            SDL_SetRenderViewport(sdl->renderer, &centerVP);
            engine->update_size(centerVP.w, centerVP.h);

            // If Disarmed, maybe make the drone wireframe #A03472 (Plum/Magenta)
            // as we discussed earlier to visually show it's safe!
            // Explicitly name the variables so order doesn't matter
            engine->draw_drone({
                .roll   = (float)data.roll,
                .pitch  = (float)data.pitch,
                .yaw    = (float)data.yaw,
                .dx     = delta_x,
                .dy     = delta_y,
                .dz     = delta_z,      // This is now correctly 2.0f
                .aspect = (fw * 0.5f) / (fh * 0.80f) // Calculate aspect ratio for the center viewport!
            });

            SDL_SetRenderViewport(sdl->renderer, nullptr);
            engine->update_size(w, h);

            SDL_RenderPresent(sdl->renderer);
            lastRenderTime = currentTime;
        }
        SDL_DelayNS(1);
    }

    delete hud;
    delete py;
    delete engine;
    delete sdl;
    return 0; // yes
}
