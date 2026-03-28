#pragma once

#include <SDL3/SDL.h>
#include <numbers>
#include <vector>

constexpr float PI = 3.14159265358979323846f;

class RenderEngine {
public:
    // Simple struct for (x,y) point representation
    struct Point_2D {
        float x;
        float y;
    };

    // Simple struct for (x,y,z) point representation
    struct Point_3D {
        float x;
        float y;
        float z;
    };

    // Simple struct for (2D Point to 2D Point) line representation
    struct Edge {
        int start;
        int end;
    };

    // Holds the current state of the "camera" or world transform
    struct TransformState {
        float roll, pitch, yaw;
        float dx, dy, dz;
        float aspect;
    };

private:
    int width; // screen width
    int height; // screen height
    SDL_Renderer* renderer; // The class owns this!

    // Store object data inside the class
    // std::vector<Point_3D> vertices;
    // std::vector<Edge> edges;

    // --- The Math Pipeline ---
    // This is the "separate" logic you requested. It handles the 3D -> 2D flow.
    Point_2D transform_and_project(const Point_3D& p, const TransformState& state);

    // Rotators
    Point_3D rotate_roll(const Point_3D& p, float angle);
    Point_3D rotate_pitch(const Point_3D& p, float angle);
    Point_3D rotate_yaw(const Point_3D& p, float angle);
    

public:
    // Constructor
    RenderEngine(int w, int h, SDL_Renderer* r);
    ~RenderEngine();

    // Helpers
    float to_radians(float degrees);
    float normalize_axis(Sint16 value);

    // Getters
    float get_height();
    float get_width();

    // Rendering Functions
    void point(Point_2D p);
    
    // Pass structs by const reference (&) to avoid copying
    Point_2D project(const Point_3D& p); 
    Point_2D screen(const Point_2D& p); 

    void draw_thick_line(Point_2D p1, Point_2D p2, float thickness);
    void draw_filled_triangle(Point_2D p1, Point_2D p2, Point_2D p3);

    // The main drawing function
    void draw_drone(const TransformState& state);

    void update_size(int w, int h);
};
