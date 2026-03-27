#include <SDL3/SDL.h>
#include <iostream> 
#include <cmath>
#include <numbers>
#include <iomanip>
#include "render_engine.h"
#include "sdl_engine.h"
#include "python_manager.h"

const int FPS = 120;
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

// NEW: Modern UI Panel Drawer
// You can put this in sdl_engine.h later, but it is here for easy testing!
void draw_modern_panel(SDL_Renderer* renderer, SDL_FRect rect, SDL_FColor bg, SDL_FColor border, SDL_FColor accent) {
    // 1. Apply a 6-pixel gap so panels don't touch each other
    rect.x += 6; rect.y += 6;
    rect.w -= 12; rect.h -= 12;

    // 2. Background (Dark and transparent)
    SDL_SetRenderDrawColor(renderer, (Uint8)(bg.r * 255), (Uint8)(bg.g * 255), (Uint8)(bg.b * 255), 240);
    SDL_RenderFillRect(renderer, &rect);

    // // 3. Main Border
    // SDL_SetRenderDrawColor(renderer, (Uint8)(border.r * 255), (Uint8)(border.g * 255), (Uint8)(border.b * 255), 255);
    // SDL_RenderRect(renderer, &rect);

    // 4. "Sci-Fi" Accent Header (A bright 3-pixel line at the top of the panel)
    SDL_FRect accentRect = {rect.x, rect.y, rect.w, 3.0f};
    SDL_SetRenderDrawColor(renderer, (Uint8)(accent.r * 255), (Uint8)(accent.g * 255), (Uint8)(accent.b * 255), 255);
    SDL_RenderFillRect(renderer, &accentRect);
}

void draw_drone_with_engine(RenderEngine& engine, float delta_x, float delta_y, float delta_z, float rad_pitch, float rad_yaw, float rad_roll) {
    float width = (float)engine.get_width();
    float height = (float)engine.get_height();
    float aspect = width / height;
    
    // Scale is now perfectly relative to the viewport height!
    float screen_scale = height / 1000.0f; 

    auto transform = [&](RenderEngine::Point_3D p) {
        RenderEngine::Point_3D r = engine.rotate_roll(p, rad_roll);
        r = engine.rotate_pitch(r, rad_pitch);
        r = engine.rotate_yaw(r, rad_yaw);
        
        r.x += delta_x;
        r.y += delta_y;
        r.z += delta_z; 

        RenderEngine::Point_2D projected = engine.project(r);
        projected.x /= aspect; 

        return engine.screen(projected);
    };

    static const float base = 0.15f; 
    static const float bw = base * 0.5f, bh = base * 0.3f, bl = base * 1.2f;
    
    RenderEngine::Point_3D body_local[8] = {
        {bw,bh,bl}, {bw,-bh,bl}, {-bw,bh,bl}, {-bw,-bh,bl},
        {bw,bh,-bl}, {bw,-bh,-bl}, {-bw,bh,-bl}, {-bw,-bh,-bl}
    };
    
    RenderEngine::Point_2D body_screen[8];
    for (int i=0; i<8; i++) body_screen[i] = transform(body_local[i]);

    float body_thickness = 2.0f * screen_scale;
    float arm_thickness = 15.0f * screen_scale;
    float arrow_thickness = 6.0f * screen_scale; 
    float ring_thickness = 1.5f * screen_scale;

    static const int b_edges[12][2] = {{0,1},{2,3},{4,5},{6,7},{0,2},{2,6},{6,4},{4,0},{1,3},{3,7},{7,5},{5,1}};
    for (const auto& e : b_edges) 
        engine.draw_thick_line(body_screen[e[0]], body_screen[e[1]], body_thickness);

    RenderEngine::Point_2D arrow_base = transform({0.0f, 0.0f, bl});
    RenderEngine::Point_2D arrow_tip  = transform({0.0f, 0.0f, bl + (base * 1.5f)});
    RenderEngine::Point_2D arrow_left  = transform({-base * 0.4f, 0.0f, bl + (base * 0.8f)});
    RenderEngine::Point_2D arrow_right = transform({base * 0.4f, 0.0f, bl + (base * 0.8f)});

    engine.draw_thick_line(arrow_base, arrow_tip, arrow_thickness);
    engine.draw_thick_line(arrow_tip, arrow_left, arrow_thickness);
    engine.draw_thick_line(arrow_tip, arrow_right, arrow_thickness);

    RenderEngine::Point_2D center_screen = transform({0.0f, 0.0f, 0.0f});
    static const RenderEngine::Point_3D motors[4] = {
        {base*5, 0, base*3.5}, {-base*5, 0, base*3.5}, 
        {base*5, 0, -base*3.5}, {-base*5, 0, -base*3.5}
    };

    for (int i=0; i<4; i++) {
        RenderEngine::Point_2D m_pos = transform(motors[i]);
        engine.draw_thick_line(center_screen, m_pos, arm_thickness);

        for (int s=0; s<16; s++) {
            float a1 = (float)s * (2.0f * std::numbers::pi_v<float> / 16.0f);
            float a2 = (float)(s+1) * (2.0f * std::numbers::pi_v<float> / 16.0f);
            auto get_ring_pt = [&](float angle, float h) {
                return transform({
                    motors[i].x + std::cos(angle) * (base * 0.5f), 
                    motors[i].y + h * base, 
                    motors[i].z + std::sin(angle) * (base * 0.5f)
                });
            };
            engine.draw_thick_line(get_ring_pt(a1, 0.2f), get_ring_pt(a2, 0.2f), ring_thickness); 
            engine.draw_thick_line(get_ring_pt(a1, -0.2f), get_ring_pt(a2, -0.2f), ring_thickness); 
            engine.draw_thick_line(get_ring_pt(a1, 0.2f), get_ring_pt(a1, -0.2f), ring_thickness); 
        }
    }
}

int main(int argc, char* argv[]) {
    DroneTelemetry data;
    int w, h;
    
    // BUG FIX: Set delta_x to 0 so the drone is actually centered!
    float delta_x = 0.0f, delta_y = 0.0f, delta_z = 2.0f; 
    
    bool running = true, isArmed = false;
    double pwm_roll = 1500, pwm_pitch = 1500, pwm_yaw = 1500, pwm_thr = 1000;
    float pitch = 0.0f, roll = 0.0f, yaw = 0.0f;
    

    const Uint64 nsPerFrame = 1000000000 / FPS;  
    const Uint64 nsPerRadio = 1000000000 / 150;  

    Uint64 lastRenderTime = SDL_GetTicksNS();
    Uint64 lastRadioTime = SDL_GetTicksNS();
    Uint64 currentTime = SDL_GetTicksNS();

    SDL_Engine* sdl = new SDL_Engine("GCS Visualizer", INIT_WIDTH, INIT_HEIGHT);
    RenderEngine* engine = new RenderEngine(INIT_WIDTH, INIT_HEIGHT, sdl->renderer);
    PythonManager* py = new PythonManager("crsf_radio");

    // --- Custom Color Palette ---
    
    // 042142 (Deep Navy) - Perfect for the main background
    SDL_FColor panelBg = {37.0f / 255.0f, 40.0f / 255.0f, 80.0f / 255.0f, 1.0f};
    // 153C6A (Dark Blue) - Great for subtle inner borders
    SDL_FColor panelBorder = {37.0f / 255.0f, 40.0f / 255.0f, 80.0f / 255.0f, 1.0f};

    // 3DE0FC (Bright Cyan) - The high-tech accent header
    SDL_FColor accentColor = {139.0f / 255.0f, 140.0f / 255.0f, 122.0f / 255.0f, 1.0f}; 

    // --- Extra Colors for Later ---
    // 2475AC (Medium Blue) - Use this for telemetry graphs later
    SDL_FColor graphColor = {36.0f/255.0f, 117.0f/255.0f, 172.0f/255.0f, 1.0f};

    // 733E85 (Deep Purple) - Good for a "Disarmed" state warning
    SDL_FColor colorDisarmed = {115.0f/255.0f, 62.0f/255.0f, 133.0f/255.0f, 1.0f};

    // E977F5 (Neon Pink) - Good for an "Armed" active state warning
    SDL_FColor colorArmed = {233.0f/255.0f, 119.0f/255.0f, 245.0f/255.0f, 1.0f};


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

            lastRadioTime = currentTime; 
        }
        
        // 2. RENDER UPDATE LOOP (120 FPS)
        if (currentTime - lastRenderTime >= nsPerFrame) {
            // Clear to deep blue palette
            SDL_SetRenderDrawColor(sdl->renderer, 10, 10, 15, 255); 
            SDL_RenderClear(sdl->renderer);

            float fw = (float)w;
            float fh = (float)h;

            // Draw Panels
            draw_modern_panel(sdl->renderer, {0, 0, fw * 0.25f, fh * 0.80f}, panelBg, panelBorder, accentColor);
            draw_modern_panel(sdl->renderer, {fw * 0.25f, 0, fw * 0.50f, fh * 0.80f}, panelBg, panelBorder, accentColor);
            draw_modern_panel(sdl->renderer, {fw * 0.75f, 0, fw * 0.25f, fh * 0.80f}, panelBg, panelBorder, accentColor);
            draw_modern_panel(sdl->renderer, {0, fh * 0.80f, fw, fh * 0.20f}, panelBg, panelBorder, accentColor);

            // Telemetry Update
            data = py->getTelemetry();

            // Drone Rendering
            SDL_Rect centerVP = {(int)(fw * 0.25f), 0, (int)(fw * 0.50f), (int)(fh * 0.80f)};
            SDL_SetRenderViewport(sdl->renderer, &centerVP);
            engine->update_size(centerVP.w, centerVP.h); 

            // If Disarmed, maybe make the drone wireframe #A03472 (Plum/Magenta) 
            // as we discussed earlier to visually show it's safe!
            draw_drone_with_engine(*engine, delta_x, delta_y, delta_z, data.pitch, data.yaw, data.roll);
            
            SDL_SetRenderViewport(sdl->renderer, nullptr); 
            engine->update_size(w, h);

            SDL_RenderPresent(sdl->renderer);
            lastRenderTime = currentTime;
        }
        SDL_DelayNS(1);
    }

    delete py;
    delete engine;
    delete sdl;
    return 0; // yes
}