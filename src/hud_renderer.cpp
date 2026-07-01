#include "hud_renderer.h"
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <vector>

HudRenderer::HudRenderer(SDL_Renderer* renderer, const HudTheme& theme)
    : renderer(renderer), theme(theme) {
    // Bars/badges/pulsing arm banner all rely on alpha blending.
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
}

// ============================== primitives ==============================

void HudRenderer::setColor(SDL_FColor c, Uint8 alpha) {
    SDL_SetRenderDrawColor(renderer,
        (Uint8)SDL_clamp(c.r * 255.0f, 0.0f, 255.0f),
        (Uint8)SDL_clamp(c.g * 255.0f, 0.0f, 255.0f),
        (Uint8)SDL_clamp(c.b * 255.0f, 0.0f, 255.0f),
        alpha);
}

void HudRenderer::fillRect(SDL_FRect rect, SDL_FColor color, Uint8 alpha) {
    setColor(color, alpha);
    SDL_RenderFillRect(renderer, &rect);
}

void HudRenderer::outlineRect(SDL_FRect rect, SDL_FColor color, Uint8 alpha) {
    setColor(color, alpha);
    SDL_RenderRect(renderer, &rect);
}

void HudRenderer::fillQuad(SDL_FPoint p0, SDL_FPoint p1, SDL_FPoint p2, SDL_FPoint p3, SDL_FColor color, Uint8 alpha) {
    SDL_FColor col = color;
    col.a = alpha / 255.0f;

    SDL_Vertex verts[4] = {};
    verts[0].position = p0; verts[0].color = col;
    verts[1].position = p1; verts[1].color = col;
    verts[2].position = p2; verts[2].color = col;
    verts[3].position = p3; verts[3].color = col;

    int indices[6] = { 0, 1, 2, 0, 2, 3 };
    SDL_RenderGeometry(renderer, nullptr, verts, 4, indices, 6);
}

void HudRenderer::drawThickLine(SDL_FPoint p1, SDL_FPoint p2, float thickness, SDL_FColor color, Uint8 alpha) {
    float dx = p2.x - p1.x;
    float dy = p2.y - p1.y;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.0001f) return;

    float nx = -dy / len * (thickness * 0.5f);
    float ny =  dx / len * (thickness * 0.5f);

    SDL_FColor col = color;
    col.a = alpha / 255.0f;

    SDL_Vertex verts[4] = {};
    verts[0].position = { p1.x + nx, p1.y + ny }; verts[0].color = col;
    verts[1].position = { p1.x - nx, p1.y - ny }; verts[1].color = col;
    verts[2].position = { p2.x + nx, p2.y + ny }; verts[2].color = col;
    verts[3].position = { p2.x - nx, p2.y - ny }; verts[3].color = col;

    int indices[6] = { 0, 1, 2, 2, 1, 3 };
    SDL_RenderGeometry(renderer, nullptr, verts, 4, indices, 6);
}

void HudRenderer::drawFilledCircle(SDL_FPoint c, float radius, SDL_FColor color, Uint8 alpha, int segments) {
    if (segments < 8) segments = 8;
    SDL_FColor col = color;
    col.a = alpha / 255.0f;

    std::vector<SDL_Vertex> verts(segments + 1);
    verts[0].position = c;
    verts[0].color = col;
    for (int i = 0; i < segments; i++) {
        float a = (float)i / (float)segments * 2.0f * SDL_PI_F;
        verts[i + 1].position = { c.x + std::cos(a) * radius, c.y + std::sin(a) * radius };
        verts[i + 1].color = col;
    }

    std::vector<int> indices;
    indices.reserve((size_t)segments * 3);
    for (int i = 1; i <= segments; i++) {
        int next = (i % segments) + 1;
        indices.push_back(0);
        indices.push_back(i);
        indices.push_back(next);
    }

    SDL_RenderGeometry(renderer, nullptr, verts.data(), (int)verts.size(), indices.data(), (int)indices.size());
}

void HudRenderer::drawCircleOutline(SDL_FPoint c, float radius, SDL_FColor color, float thickness, Uint8 alpha) {
    const int segments = 32;
    SDL_FPoint prev = { c.x + radius, c.y };
    for (int i = 1; i <= segments; i++) {
        float a = (float)i / (float)segments * 2.0f * SDL_PI_F;
        SDL_FPoint cur = { c.x + std::cos(a) * radius, c.y + std::sin(a) * radius };
        drawThickLine(prev, cur, thickness, color, alpha);
        prev = cur;
    }
}

// ================================ text ===================================
// SDL_RenderDebugText is a fixed 8x8px ASCII-only bitmap font. We fake larger
// text by temporarily scaling the whole render coordinate system - strings
// passed anywhere in this file must stay plain ASCII (no degree signs, arrows,
// etc.) or they will silently not render.

void HudRenderer::drawText(float x, float y, float scale, SDL_FColor color, const std::string& text) {
    if (text.empty()) return;
    setColor(color, 255);

    if (std::fabs(scale - 1.0f) < 0.001f) {
        SDL_RenderDebugText(renderer, x, y, text.c_str());
        return;
    }

    SDL_SetRenderScale(renderer, scale, scale);
    SDL_RenderDebugText(renderer, x / scale, y / scale, text.c_str());
    SDL_SetRenderScale(renderer, 1.0f, 1.0f);
}

void HudRenderer::drawTextCentered(float cx, float y, float scale, SDL_FColor color, const std::string& text) {
    float w = textWidth(text, scale);
    drawText(cx - w / 2.0f, y, scale, color, text);
}

void HudRenderer::drawTextRight(float rightX, float y, float scale, SDL_FColor color, const std::string& text) {
    float w = textWidth(text, scale);
    drawText(rightX - w, y, scale, color, text);
}

float HudRenderer::textWidth(const std::string& text, float scale) {
    return (float)text.size() * (float)SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * scale;
}

std::string HudRenderer::truncateToWidth(const std::string& text, float maxW, float scale) {
    if (textWidth(text, scale) <= maxW) return text;
    std::string s = text;
    while (!s.empty() && textWidth(s + "...", scale) > maxW) s.pop_back();
    return s.empty() ? "..." : s + "...";
}

std::string HudRenderer::fmtStr(const char* format, ...) {
    char buf[128];
    va_list args;
    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);
    return std::string(buf);
}

// =============================== layout ===================================

float HudRenderer::calcUiScale(const SDL_FRect& area) {
    // Reference design size ~ a 480x860 side panel at the app's default 1920x1080.
    // Deriving scale from both dimensions keeps text from overflowing narrower windows.
    float s = SDL_min(area.w / 480.0f, area.h / 860.0f);
    return SDL_clamp(s, 0.55f, 2.2f);
}

float HudRenderer::drawSectionHeader(const SDL_FRect& area, float uiScale, const std::string& title) {
    float scale = 2.3f * uiScale;
    float y = area.y;

    drawText(area.x, y, scale, theme.accent, title);
    y += 8.0f * scale + 6.0f * uiScale;

    SDL_FRect divider = { area.x, y, area.w, SDL_max(1.0f, 1.5f * uiScale) };
    fillRect(divider, theme.graph, 180);
    y += divider.h + 14.0f * uiScale;

    return y;
}

float HudRenderer::drawLabelValue(float x, float y, float w, float uiScale, const std::string& label, const std::string& value, SDL_FColor valueColor) {
    float scale = 1.8f * uiScale;

    drawText(x, y, scale, theme.textDim, label);

    float labelW = textWidth(label, scale);
    float maxValW = SDL_max(20.0f, w - labelW - 12.0f * uiScale);
    std::string v = truncateToWidth(value, maxValW, scale);
    drawTextRight(x + w, y, scale, valueColor, v);

    return y + 8.0f * scale + 12.0f * uiScale;
}

int HudRenderer::estimateCellCount(double voltage) {
    // Auto-detect LiPo cell count from pack voltage (same trick Betaflight/iNav OSDs use):
    // walk cell counts up until the implied per-cell voltage drops into a plausible range.
    if (voltage < 1.0) return 0;
    for (int s = 1; s <= 12; s++) {
        if (voltage / s <= 4.35) return s;
    }
    return 12;
}

float HudRenderer::drawBatteryGauge(float x, float y, float w, float uiScale, double voltage) {
    int cells = estimateCellCount(voltage);
    std::string valueStr = "--";
    float pct = 0.0f;
    SDL_FColor barColor = theme.textDim;

    if (cells > 0) {
        double perCell = voltage / cells;
        pct = (float)SDL_clamp((perCell - 3.3) / (4.2 - 3.3), 0.0, 1.0);
        valueStr = fmtStr("%.1fV (%dS)", voltage, cells);
        barColor = pct > 0.5f ? theme.ok : (pct > 0.2f ? theme.warn : theme.danger);
    }

    float scale = 1.8f * uiScale;
    drawText(x, y, scale, theme.textDim, "BATTERY");
    drawTextRight(x + w, y, scale, barColor, valueStr);
    y += 8.0f * scale + 8.0f * uiScale;

    float barH = 16.0f * uiScale;
    SDL_FRect track = { x, y, w, barH };
    fillRect(track, theme.graph, 120);
    outlineRect(track, theme.textDim, 180);
    if (cells > 0) {
        SDL_FRect fill = { x + 2, y + 2, SDL_max(0.0f, (w - 4) * pct), barH - 4 };
        fillRect(fill, barColor, 255);
    }
    y += barH + 16.0f * uiScale;

    return y;
}

float HudRenderer::drawAttitudeIndicator(const SDL_FRect& area, float uiScale, float rollRad, float pitchRad) {
    float size = SDL_max(60.0f, SDL_min(area.w, area.h * 0.55f));
    float x0 = area.x + (area.w - size) * 0.5f;
    float y0 = area.y;
    float cx = x0 + size * 0.5f;
    float cy = y0 + size * 0.5f;

    SDL_Rect clip = { (int)x0, (int)y0, (int)std::ceil(size), (int)std::ceil(size) };
    SDL_SetRenderClipRect(renderer, &clip);

    // Pitch shifts the horizon line; nose-up (positive pitch, per CRSF attitude
    // convention) reveals more sky, so the line moves DOWN the display.
    float shift = pitchRad * (size / SDL_PI_F);
    // Roll rotates the background opposite to the drone's roll so the line still
    // reads as "the real horizon", matching standard artificial-horizon convention.
    float theta = -rollRad;
    float ct = std::cos(theta), st = std::sin(theta);
    float half = size * 0.8f;

    auto xform = [&](float lx, float ly) -> SDL_FPoint {
        float rx = lx * ct - ly * st;
        float ry = lx * st + ly * ct;
        return { cx + rx, cy + ry };
    };

    SDL_FColor sky    = { 0.10f, 0.42f, 0.74f, 1.0f };
    SDL_FColor ground = { 0.40f, 0.29f, 0.14f, 1.0f };

    fillQuad(xform(-half, -half), xform(half, -half), xform(half, shift), xform(-half, shift), sky);
    fillQuad(xform(-half, shift), xform(half, shift), xform(half, half), xform(-half, half), ground);

    SDL_FPoint hL = xform(-half, shift), hR = xform(half, shift);
    drawThickLine(hL, hR, SDL_max(2.0f, 2.5f * uiScale), SDL_FColor{ 0.95f, 0.97f, 1.0f, 1.0f });

    SDL_SetRenderClipRect(renderer, nullptr);

    // Fixed drone/boresight reference marker - stays level, does not rotate.
    float markerHalf = size * 0.22f;
    SDL_FColor marker = { 1.0f, 0.82f, 0.10f, 1.0f };
    drawThickLine({ cx - markerHalf, cy }, { cx - markerHalf * 0.35f, cy }, SDL_max(2.0f, 3.0f * uiScale), marker);
    drawThickLine({ cx + markerHalf * 0.35f, cy }, { cx + markerHalf, cy }, SDL_max(2.0f, 3.0f * uiScale), marker);
    drawFilledCircle({ cx, cy }, SDL_max(2.0f, 3.0f * uiScale), marker);

    outlineRect({ x0, y0, size, size }, theme.accent, 200);

    return y0 + size + 16.0f * uiScale;
}

void HudRenderer::drawStick(const SDL_FRect& box, float uiScale, float axisX, float axisY, const std::string& title, const std::string& xLabel, const std::string& yLabel) {
    float titleScale = 1.5f * uiScale;
    drawTextCentered(box.x + box.w / 2.0f, box.y, titleScale, theme.textDim, title);
    float titleH = 8.0f * titleScale + 8.0f * uiScale;

    float size = SDL_max(40.0f, SDL_min(box.w, box.h - titleH - 24.0f * uiScale));
    float sx = box.x + (box.w - size) * 0.5f;
    float sy = box.y + titleH;
    float cx = sx + size / 2.0f;
    float cy = sy + size / 2.0f;

    outlineRect({ sx, sy, size, size }, theme.graph, 220);
    drawThickLine({ sx, cy }, { sx + size, cy }, 1.0f, theme.graph, 140);
    drawThickLine({ cx, sy }, { cx, sy + size }, 1.0f, theme.graph, 140);
    drawCircleOutline({ cx, cy }, 4.0f * uiScale, theme.textDim, 1.5f, 160);

    float travel = size * 0.5f - 10.0f * uiScale;
    float dotX = cx + SDL_clamp(axisX, -1.0f, 1.0f) * travel;
    float dotY = cy + SDL_clamp(axisY, -1.0f, 1.0f) * travel;

    drawThickLine({ cx, cy }, { dotX, dotY }, SDL_max(2.0f, 2.5f * uiScale), theme.accent, 200);
    drawFilledCircle({ dotX, dotY }, SDL_max(4.0f, 7.0f * uiScale), theme.accent);

    float valScale = 1.35f * uiScale;
    std::string readout = fmtStr("%s %+.2f  %s %+.2f", xLabel.c_str(), axisX, yLabel.c_str(), axisY);
    drawTextCentered(cx, sy + size + 8.0f * uiScale, valScale, theme.textPrimary, readout);
}

void HudRenderer::drawTrigger(const SDL_FRect& box, float uiScale, float value01, const std::string& label) {
    float v = SDL_clamp(value01, 0.0f, 1.0f);
    float labelScale = 1.4f * uiScale;

    drawText(box.x, box.y, labelScale, theme.textDim, label);
    float barY = box.y + 8.0f * labelScale + 6.0f * uiScale;
    float barH = SDL_max(8.0f, box.h - (barY - box.y) - 18.0f * uiScale);

    SDL_FRect track = { box.x, barY, box.w, barH };
    fillRect(track, theme.graph, 110);
    outlineRect(track, theme.textDim, 180);

    SDL_FRect fill = { box.x + 2, barY + 2, SDL_max(0.0f, (box.w - 4) * v), barH - 4 };
    fillRect(fill, theme.accent, 255);

    drawTextCentered(box.x + box.w / 2.0f, barY + barH + 6.0f * uiScale, 1.3f * uiScale, theme.textPrimary, fmtStr("%.0f%%", v * 100.0f));
}

void HudRenderer::drawButtonBadge(SDL_FPoint center, float radius, bool pressed, const std::string& label, SDL_FColor onColor, float uiScale) {
    if (pressed) {
        drawFilledCircle(center, radius, onColor, 255);
    }
    drawCircleOutline(center, radius, pressed ? onColor : theme.textDim, 2.0f * uiScale, 255);

    SDL_FColor labelColor = pressed ? SDL_FColor{ 0.05f, 0.05f, 0.08f, 1.0f } : theme.textDim;
    float scale = 1.6f * uiScale;
    drawTextCentered(center.x, center.y - 4.0f * scale, scale, labelColor, label);
}

// ============================== panels ====================================

void HudRenderer::drawTelemetryPanel(SDL_FRect area, const DroneTelemetry& telemetry, bool radioConnected) {
    float uiScale = calcUiScale(area);
    float y = drawSectionHeader(area, uiScale, "TELEMETRY");

    y = drawLabelValue(area.x, y, area.w, uiScale, "LINK", radioConnected ? "ONLINE" : "NO SIGNAL",
                        radioConnected ? theme.ok : theme.danger);
    y += 10.0f * uiScale;

    SDL_FRect horizonArea = { area.x, y, area.w, SDL_max(60.0f, area.h - (y - area.y)) };
    y = drawAttitudeIndicator(horizonArea, uiScale, (float)telemetry.roll, (float)telemetry.pitch);

    if (radioConnected) {
        double rollDeg = telemetry.roll * 180.0 / SDL_PI_D;
        double pitchDeg = telemetry.pitch * 180.0 / SDL_PI_D;
        double hdgDeg = std::fmod(telemetry.yaw * 180.0 / SDL_PI_D + 360.0, 360.0);

        y = drawLabelValue(area.x, y, area.w, uiScale, "ROLL", fmtStr("%+.1f", rollDeg), theme.textPrimary);
        y = drawLabelValue(area.x, y, area.w, uiScale, "PITCH", fmtStr("%+.1f", pitchDeg), theme.textPrimary);
        y = drawLabelValue(area.x, y, area.w, uiScale, "HEADING", fmtStr("%03.0f", hdgDeg), theme.textPrimary);
    } else {
        y = drawLabelValue(area.x, y, area.w, uiScale, "ROLL", "--", theme.textDim);
        y = drawLabelValue(area.x, y, area.w, uiScale, "PITCH", "--", theme.textDim);
        y = drawLabelValue(area.x, y, area.w, uiScale, "HEADING", "--", theme.textDim);
    }
    y += 8.0f * uiScale;

    y = drawLabelValue(area.x, y, area.w, uiScale, "ALTITUDE",
                        radioConnected ? fmtStr("%.1f m", telemetry.altitude) : std::string("--"),
                        theme.textPrimary);
    y = drawLabelValue(area.x, y, area.w, uiScale, "FLIGHT MODE",
                        radioConnected ? telemetry.flight_mode : std::string("OFFLINE"),
                        radioConnected ? theme.accent : theme.textDim);
    y += 10.0f * uiScale;

    drawBatteryGauge(area.x, y, area.w, uiScale, radioConnected ? telemetry.voltage : 0.0);
}

void HudRenderer::drawControlPanel(SDL_FRect area, const SDL_Controller::InputState& input, bool controllerConnected, const std::string& controllerName) {
    float uiScale = calcUiScale(area);
    float y = drawSectionHeader(area, uiScale, "CONTROLS");

    y = drawLabelValue(area.x, y, area.w, uiScale, "GAMEPAD",
                        controllerConnected ? controllerName : std::string("NOT DETECTED"),
                        controllerConnected ? theme.ok : theme.danger);
    y += 10.0f * uiScale;

    float gap = 16.0f * uiScale;
    float stickW = (area.w - gap) * 0.5f;
    float stickH = SDL_min(stickW + 40.0f * uiScale, area.h * 0.34f);
    SDL_FRect leftBox  = { area.x, y, stickW, stickH };
    SDL_FRect rightBox = { area.x + stickW + gap, y, stickW, stickH };
    drawStick(leftBox, uiScale, input.axis_lX, input.axis_lY, "LEFT STICK", "YAW", "THR");
    drawStick(rightBox, uiScale, input.axis_rX, input.axis_rY, "RIGHT STICK", "ROLL", "PITCH");
    y += stickH + 26.0f * uiScale;

    float trigH = 68.0f * uiScale;
    SDL_FRect ltBox = { area.x, y, stickW, trigH };
    SDL_FRect rtBox = { area.x + stickW + gap, y, stickW, trigH };
    drawTrigger(ltBox, uiScale, input.tr_left, "LT");
    drawTrigger(rtBox, uiScale, input.tr_right, "RT");
    y += trigH + 30.0f * uiScale;

    drawText(area.x, y, 1.6f * uiScale, theme.textDim, "BUTTONS");
    y += 8.0f * 1.6f * uiScale + 18.0f * uiScale;

    float btnRadius = SDL_clamp(area.w * 0.075f, 14.0f, 30.0f);
    float spread = btnRadius * 2.4f;
    float bcx = area.x + area.w * 0.5f;
    float bcy = y + spread;

    SDL_FColor colA = { 0.20f, 0.85f, 0.35f, 1.0f };
    SDL_FColor colB = { 0.92f, 0.20f, 0.20f, 1.0f };
    SDL_FColor colX = { 0.20f, 0.55f, 0.95f, 1.0f };
    SDL_FColor colY = { 0.95f, 0.80f, 0.15f, 1.0f };

    drawButtonBadge({ bcx, bcy - spread }, btnRadius, input.btn_Y, "Y", colY, uiScale);
    drawButtonBadge({ bcx - spread, bcy }, btnRadius, input.btn_X, "X", colX, uiScale);
    drawButtonBadge({ bcx + spread, bcy }, btnRadius, input.btn_B, "B", colB, uiScale);
    drawButtonBadge({ bcx, bcy + spread }, btnRadius, input.btn_A, "A", colA, uiScale);

    drawTextCentered(bcx, bcy + spread + btnRadius + 10.0f * uiScale, 1.25f * uiScale, theme.textDim, "(ARM)");
}

void HudRenderer::drawStatusBar(SDL_FRect area, bool isArmed) {
    float uiScale = SDL_clamp(area.h / 180.0f, 0.6f, 2.5f);

    SDL_FColor base = isArmed ? theme.armed : theme.disarmed;
    Uint8 alpha = 235;
    if (isArmed) {
        // Slow pulse while armed - matches the "don't get complacent" convention of FPV OSDs.
        float t = (float)SDL_GetTicks() / 1000.0f;
        alpha = (Uint8)(190.0f + 55.0f * (0.5f + 0.5f * std::sin(t * 5.0f)));
    }

    float pillW = SDL_min(area.w * 0.32f, 420.0f * uiScale);
    float pillH = area.h * 0.6f;
    SDL_FRect pill = { area.x + (area.w - pillW) * 0.5f, area.y + (area.h - pillH) * 0.5f, pillW, pillH };

    fillRect(pill, base, alpha);
    outlineRect(pill, base, 255);

    SDL_FColor textCol = isArmed ? SDL_FColor{ 0.06f, 0.05f, 0.08f, 1.0f } : SDL_FColor{ 0.95f, 0.95f, 0.98f, 1.0f };
    float textScale = 3.2f * uiScale;
    drawTextCentered(area.x + area.w * 0.5f, pill.y + pillH * 0.5f - 4.0f * textScale, textScale, textCol, isArmed ? "ARMED" : "DISARMED");
}
