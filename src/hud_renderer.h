#pragma once

#include <SDL3/SDL.h>
#include <string>
#include "python_manager.h"
#include "sdl_controller.h"

// Color palette handed in from main.cpp so the app keeps a single source of
// truth for its theme (matches the existing pattern used by SDL_Engine::drawPanel).
struct HudTheme {
    SDL_FColor accent;
    SDL_FColor textPrimary;
    SDL_FColor textDim;
    SDL_FColor graph;
    SDL_FColor ok;
    SDL_FColor warn;
    SDL_FColor danger;
    SDL_FColor armed;
    SDL_FColor disarmed;
};

// Draws the telemetry / control-input / arm-status HUD panels on top of the
// backgrounds SDL_Engine::drawPanel already lays out. Pure 2D immediate-mode
// drawing - no state is retained between frames.
class HudRenderer {
public:
    HudRenderer(SDL_Renderer* renderer, const HudTheme& theme);

    void drawTelemetryPanel(SDL_FRect area, const DroneTelemetry& telemetry, bool radioConnected);
    void drawControlPanel(SDL_FRect area, const SDL_Controller::InputState& input, bool controllerConnected, const std::string& controllerName);
    void drawStatusBar(SDL_FRect area, bool isArmed);

private:
    SDL_Renderer* renderer;
    HudTheme theme;

    // ---- layout helpers (each returns the y cursor to continue drawing from) ----
    static float calcUiScale(const SDL_FRect& area);
    float drawSectionHeader(const SDL_FRect& area, float uiScale, const std::string& title);
    float drawLabelValue(float x, float y, float w, float uiScale, const std::string& label, const std::string& value, SDL_FColor valueColor);
    float drawAttitudeIndicator(const SDL_FRect& area, float uiScale, float rollRad, float pitchRad);
    float drawBatteryGauge(float x, float y, float w, float uiScale, double voltage);
    void  drawStick(const SDL_FRect& box, float uiScale, float axisX, float axisY, const std::string& title, const std::string& xLabel, const std::string& yLabel);
    void  drawTrigger(const SDL_FRect& box, float uiScale, float value01, const std::string& label);
    void  drawButtonBadge(SDL_FPoint center, float radius, bool pressed, const std::string& label, SDL_FColor onColor, float uiScale);

    // ---- primitives ----
    void setColor(SDL_FColor c, Uint8 alpha);
    void fillRect(SDL_FRect rect, SDL_FColor color, Uint8 alpha = 255);
    void outlineRect(SDL_FRect rect, SDL_FColor color, Uint8 alpha = 255);
    void fillQuad(SDL_FPoint p0, SDL_FPoint p1, SDL_FPoint p2, SDL_FPoint p3, SDL_FColor color, Uint8 alpha = 255);
    void drawThickLine(SDL_FPoint p1, SDL_FPoint p2, float thickness, SDL_FColor color, Uint8 alpha = 255);
    void drawFilledCircle(SDL_FPoint c, float radius, SDL_FColor color, Uint8 alpha = 255, int segments = 24);
    void drawCircleOutline(SDL_FPoint c, float radius, SDL_FColor color, float thickness = 1.5f, Uint8 alpha = 255);

    // ---- text (wraps SDL_RenderDebugText, which is ASCII-only and fixed 8x8px) ----
    void drawText(float x, float y, float scale, SDL_FColor color, const std::string& text);
    void drawTextCentered(float cx, float y, float scale, SDL_FColor color, const std::string& text);
    void drawTextRight(float rightX, float y, float scale, SDL_FColor color, const std::string& text);
    static float textWidth(const std::string& text, float scale);
    static std::string truncateToWidth(const std::string& text, float maxW, float scale);
    static std::string fmtStr(const char* format, ...);
    static int estimateCellCount(double voltage);
};
