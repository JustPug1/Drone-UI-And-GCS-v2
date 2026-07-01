#include "render_engine.h"
#include <iostream>
#include <numbers> // For std::numbers::pi_v
#include <cmath>

RenderEngine::RenderEngine(int w, int h, SDL_Renderer* r) {
    // Constructor - Sets variables to given values

    this->width = w;
    this->height = h; 
    this->renderer = r;
}

RenderEngine::~RenderEngine() {
    // We don't call SDL_DestroyRenderer here because SDL_Engine owns it.
    // We just set our local pointer to null to be safe.
    this->renderer = nullptr;
    std::cout << "[RE] RenderEngine helper shut down." << std::endl;
}

float RenderEngine::to_radians(float degrees) {
    // Simple converter from degress to radians

    return degrees * (std::numbers::pi_v<float> / 180.0f);
}

float RenderEngine::normalize_axis(Sint16 value) {
    // A function which normalizes the given xbox 
    // controller axis values and normalizes them to (from 0 to 1) 0.x
    // returns a float value

    return static_cast<float>(value) / 32768.0f;
}

float RenderEngine::get_height() {
    return this->height;
}

float RenderEngine::get_width() {
    return this->width;
}

void RenderEngine::point(Point_2D p) {
    // Draws a 25x25 pixel square at the provided screen coordinates.
    // Maps the logic from a centered Cartesian system (-1 to 1) 
    // to the actual SDL rendering window.
    // Uses SDL_FRect for floating-point precision when positioning the point.

    const float scale = 25.0f;

    SDL_SetRenderDrawColor(renderer, 70, 255, 70, 255); 
    SDL_FRect rect = {  p.x - scale/2, p.y - scale/2, scale, scale}; 
    SDL_RenderFillRect(renderer, &rect);
}

RenderEngine::Point_2D RenderEngine::project(const Point_3D& p) {
    // Perspective Projection: Maps a 3D point (x, y, z) to a 2D plane.
    // We divide X and Y by Z to simulate how objects appear smaller 
    // as they get further away from the camera.

    Point_2D new_point;
    // Safety: prevent division by zero if the drone is too close
    float z_safe = (std::abs(p.z) < 0.1f) ? 0.1f : p.z; 

    new_point.x = p.x / z_safe;
    new_point.y = p.y / z_safe;

    return new_point;
}

RenderEngine::Point_2D RenderEngine::screen(const Point_2D& p) {
    // Maps normalized coordinates (-1 to 1) to actual screen pixels (0 to width/height).
    // It also flips the Y-axis because screen pixels start at the top (0) and go down, 
    // whereas mathematical 3D space usually goes from bottom up.

    Point_2D sp;
    sp.x = ((p.x + 1)/2) * width;
    sp.y = (1 - (p.y + 1)/2) * height;

    return sp;
} 

void RenderEngine::draw_thick_line(Point_2D p1, Point_2D p2, float thickness) {
    /**
    * Renders a line with custom thickness using GPU geometry.
    * 
    * Process:
    * 1. Calculates the line direction (dx, dy) and its length.
    * 2. Finds the 'Normal' vector (perpendicular) to the line.
    * 3. Offsets the start and end points by this normal to create 4 corners.
    * 4. Uses SDL_RenderGeometry to draw two triangles forming a thick rectangle.
    */

    float dx = p2.x - p1.x;
    float dy = p2.y - p1.y;
    float length = std::sqrt(dx * dx + dy * dy);
    
    if (length <= 0.0f) return;

    // Normal vector for thickness
    float nx = -dy / length * (thickness / 2.0f);
    float ny = dx / length * (thickness / 2.0f);

    SDL_Vertex verts[4];
    SDL_FColor col = { 0.07f, 1.0f, 0.07f, 1.0f }; // SDL3 uses 0.0-1.0 for FColor

    // Vertex 0
    verts[0].position.x = p1.x + nx;
    verts[0].position.y = p1.y + ny;
    verts[0].color = col;

    // Vertex 1
    verts[1].position.x = p1.x - nx;
    verts[1].position.y = p1.y - ny;
    verts[1].color = col;

    // Vertex 2
    verts[2].position.x = p2.x + nx;
    verts[2].position.y = p2.y + ny;
    verts[2].color = col;

    // Vertex 3
    verts[3].position.x = p2.x - nx;
    verts[3].position.y = p2.y - ny;
    verts[3].color = col;

    int indices[6] = { 0, 1, 2, 2, 1, 3 };

    SDL_RenderGeometry(renderer, nullptr, verts, 4, indices, 6);
}

void RenderEngine::draw_filled_triangle(Point_2D p1, Point_2D p2, Point_2D p3) {
    /**
     * Renders a solid triangle using SDL's geometry API.
     * This is significantly faster than a manual scanline fill.
     */
    
    SDL_Vertex verts[3];
    SDL_FColor col = { 0.07f, 1.0f, 0.07f, 1.0f }; // Matching your drone's green

    // Vertex 1
    verts[0].position.x = p1.x;
    verts[0].position.y = p1.y;
    verts[0].color = col;

    // Vertex 2
    verts[1].position.x = p2.x;
    verts[1].position.y = p2.y;
    verts[1].color = col;

    // Vertex 3
    verts[2].position.x = p3.x;
    verts[2].position.y = p3.y;
    verts[2].color = col;

    // For a single triangle, the indices are just 0, 1, 2
    int indices[3] = { 0, 1, 2 };

    SDL_RenderGeometry(renderer, nullptr, verts, 3, indices, 3);
}


RenderEngine::Point_2D RenderEngine::transform_and_project(const Point_3D& p, const TransformState& state) {
    Point_3D r;

    // 1. Rotation
    r = rotate_roll(p, state.roll);
    r = rotate_pitch(r, state.pitch);
    r = rotate_yaw(r, state.yaw);
    
    // 2. Translation (Offset)
    r.x += state.dx;
    r.y += state.dy;
    r.z += state.dz;

    // 3. Perspective Projection
    Point_2D projected = project(r);

    // 4. Aspect Ratio Correction
    projected.x /= state.aspect;

    // 5. Map to Screen Pixels
    return screen(projected);
}

RenderEngine::Point_3D RenderEngine::rotate_roll(const Point_3D& p, float angle) {
    // Rotates the point around the Z-axis (tilting the drone left or right).
    // Affects X and Y coordinates while Z remains unchanged.

    float s = sinf(angle), c = cosf(angle);
    return { p.x, p.y * c - p.z * s, p.y * s + p.z * c };
}

RenderEngine::Point_3D RenderEngine::rotate_pitch(const Point_3D& p, float angle) {
    // Rotates the point around the X-axis (tilting the nose up or down).
    // Affects Y and Z coordinates while X remains unchanged.

    float s = sinf(angle), c = cosf(angle);
    return { p.x * c + p.z * s, p.y, -p.x * s + p.z * c };
}

RenderEngine::Point_3D RenderEngine::rotate_yaw(const Point_3D& p, float angle) {
    // Rotates the point around the Y-axis (turning the nose left or right).
    // Affects X and Z coordinates while Y remains unchanged.

    float s = sinf(angle), c = cosf(angle);
    return { p.x * c - p.y * s, p.x * s + p.y * c, p.z };
}

void RenderEngine::draw_drone(const TransformState& state) {
    float screen_scale = (float)height / 1000.0f;
    
    // Geometry Constants
    static const float base = 0.15f; 
    static const float bw = base * 0.5f, bh = base * 0.3f, bl = base * 1.2f;
    
    // 1. DRAW BODY (The Cube)
    Point_3D body_local[8] = {
        {bw,bh,bl}, {bw,-bh,bl}, {-bw,bh,bl}, {-bw,-bh,bl},
        {bw,bh,-bl}, {bw,-bh,-bl}, {-bw,bh,-bl}, {-bw,-bh,-bl}
    };
    
    Point_2D body_screen[8];
    for (int i=0; i<8; i++) body_screen[i] = transform_and_project(body_local[i], state);

    float body_thickness = 2.0f * screen_scale;
    static const int b_edges[12][2] = {
        {0,1},{2,3},{4,5},{6,7},{0,2},{2,6},{6,4},{4,0},{1,3},{3,7},{7,5},{5,1}
    };

    SDL_SetRenderDrawColor(renderer, 200, 200, 200, 255); // Light Gray
    for (const auto& e : b_edges) 
        draw_thick_line(body_screen[e[0]], body_screen[e[1]], body_thickness);

    // 2. DRAW DIRECTION ARROW (Front indicator)
    SDL_SetRenderDrawColor(renderer, 255, 0, 0, 255); // Red for Front
    Point_2D arrow_base = transform_and_project({0, 0, bl}, state);
    Point_2D arrow_tip  = transform_and_project({0, 0, bl + (base * 1.5f)}, state);
    Point_2D arrow_l    = transform_and_project({-base * 0.4f, 0, bl + (base * 0.8f)}, state);
    Point_2D arrow_r    = transform_and_project({base * 0.4f, 0, bl + (base * 0.8f)}, state);

    draw_thick_line(arrow_base, arrow_tip, 6.0f * screen_scale);
    draw_thick_line(arrow_tip, arrow_l, 6.0f * screen_scale);
    draw_thick_line(arrow_tip, arrow_r, 6.0f * screen_scale);

    // 3. DRAW ARMS AND MOTORS
    Point_2D center_screen = transform_and_project({0, 0, 0}, state);
    static const Point_3D motors[4] = {
        {base*5, 0, base*3.5}, {-base*5, 0, base*3.5}, 
        {base*5, 0, -base*3.5}, {-base*5, 0, -base*3.5}
    };

    for (int i=0; i<4; i++) {
        Point_2D m_pos = transform_and_project(motors[i], state);
        SDL_SetRenderDrawColor(renderer, 100, 100, 100, 255);
        draw_thick_line(center_screen, m_pos, 15.0f * screen_scale);

        // Motor Rings (Cylindrical visual)
        SDL_SetRenderDrawColor(renderer, 0, 255, 255, 255); // Cyan rings
        for (int s=0; s<16; s++) {
            float a1 = (float)s * (2.0f * std::numbers::pi_v<float> / 16.0f);
            float a2 = (float)(s+1) * (2.0f * std::numbers::pi_v<float> / 16.0f);
            
            auto get_ring_pt = [&](float angle, float h_off) {
                return transform_and_project({
                    motors[i].x + std::cos(angle) * (base * 0.5f), 
                    motors[i].y + h_off * base, 
                    motors[i].z + std::sin(angle) * (base * 0.5f)
                }, state);
            };

            draw_thick_line(get_ring_pt(a1, 0.2f), get_ring_pt(a2, 0.2f), 1.5f * screen_scale); 
            draw_thick_line(get_ring_pt(a1, -0.2f), get_ring_pt(a2, -0.2f), 1.5f * screen_scale); 
            draw_thick_line(get_ring_pt(a1, 0.2f), get_ring_pt(a1, -0.2f), 1.5f * screen_scale); 
        }
    }
}

void RenderEngine::update_size(int w, int h) {
    this->width = w; 
    this->height = h; 
}
