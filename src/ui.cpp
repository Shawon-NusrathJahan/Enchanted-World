#include "ui.h"

#include <cstdio>

#include "font.h"

#include <cctype>
#include <cmath>
#include <cstring>

using namespace gfx;

namespace ui
{
namespace
{

void buttonBase(float cx, float cy, float r, bool hov)
{
    glColor4f(0.0f, 0.0f, 0.0f, 0.28f);
    circle(cx + 0.006f, cy - 0.008f, r, 28);
    if (hov) glColor4f(0.16f, 0.30f, 0.52f, 0.96f);
    else     glColor4f(0.08f, 0.14f, 0.26f, 0.78f);
    circle(cx, cy, r, 28);
    glColor4f(1.0f, 1.0f, 1.0f, hov ? 0.95f : 0.65f);
    glLineWidth(2.0f);
    ring(cx, cy, r, r, 36);
    glLineWidth(1.0f);
}

}   // namespace

void endFrame()
{
    mouse.pressed  = false;
    mouse.released = false;
}

// Text uses the vector font (font.cpp). `px` keeps its old meaning: the size of one
// pixel of the former 5x7 font, so a capital letter is 7 px tall.
float textWidth(const char* s, float px)
{
    return font::width(s, 7.0f * px);
}

void drawText(float x, float y, float px, const Color& c, const char* s, bool centered)
{
    font::draw(x, y, 7.0f * px, c, s, centered ? 1 : 0, true);
}

bool hover(float cx, float cy, float r)
{
    if (!mouse.valid) return false;
    const float dx = mouse.x - cx, dy = mouse.y - cy;
    return dx * dx + dy * dy <= r * r;
}

// RESTART: circular-arrow icon (a 300-degree arc built as a thick triangle strip, plus an
// arrow head placed on the arc's tangent at its end point)
bool backButton()
{
    const float cx = -WORLD_W + 0.095f, cy = 0.895f, r = 0.055f;
    const bool  hov = hover(cx, cy, r);
    buttonBase(cx, cy, r, hov);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    const float R = 0.026f, w = 0.0065f, a0 = 1.25f, a1 = a0 + 5.2f;          // radians
    const int   N = 28;
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= N; i++)
    {
        const float a = a0 + (a1 - a0) * i / N, c = std::cos(a), s = std::sin(a);
        glVertex2f(cx + (R - w) * c, cy + (R - w) * s);
        glVertex2f(cx + (R + w) * c, cy + (R + w) * s);
    }
    glEnd();
    // arrow head at the end of the arc, pointing along the tangent (direction of travel)
    const float ex = cx + R * std::cos(a1), ey = cy + R * std::sin(a1);
    const float tx = -std::sin(a1), ty = std::cos(a1), nx = std::cos(a1), ny = std::sin(a1), h = 0.017f;
    tri(ex + tx * h, ey + ty * h, ex + nx * h * 0.95f, ey + ny * h * 0.95f, ex - nx * h * 0.95f, ey - ny * h * 0.95f);
    if (hov) drawText(cx + r + 0.02f, cy - 0.02f, 0.0068f, rgb(1, 1, 1), "RESTART");
    return hov && mouse.pressed;
}

bool mapButton()
{
    const float cx = WORLD_W - 0.11f, cy = 0.88f, r = 0.07f;
    const bool  hov = hover(cx, cy, r);
    buttonBase(cx, cy, r, hov);
    // tri-fold map
    glColor4f(0.96f, 0.90f, 0.68f, 1.0f);
    quad(cx - 0.044f, cy - 0.030f, cx - 0.015f, cy - 0.040f, cx - 0.015f, cy + 0.030f, cx - 0.044f, cy + 0.040f);
    glColor4f(0.88f, 0.80f, 0.56f, 1.0f);
    quad(cx - 0.015f, cy - 0.040f, cx + 0.015f, cy - 0.030f, cx + 0.015f, cy + 0.040f, cx - 0.015f, cy + 0.030f);
    glColor4f(0.96f, 0.90f, 0.68f, 1.0f);
    quad(cx + 0.015f, cy - 0.030f, cx + 0.044f, cy - 0.040f, cx + 0.044f, cy + 0.030f, cx + 0.015f, cy + 0.040f);
    glColor4f(0.85f, 0.18f, 0.18f, 1.0f);                           // pin
    circle(cx + 0.004f, cy + 0.008f, 0.011f, 12);
    tri(cx - 0.007f, cy + 0.002f, cx + 0.015f, cy + 0.002f, cx + 0.004f, cy - 0.022f);
    if (hov) drawText(cx - r - 0.02f - textWidth("MAP", 0.0075f), cy - 0.02f, 0.0075f, rgb(1, 1, 1), "MAP");
    return hov && mouse.pressed;
}

bool inventoryButton(int count, bool alone)
{
    const float cx = WORLD_W - (alone ? 0.11f : 0.27f), cy = 0.88f, r = 0.07f;
    const bool  hov = hover(cx, cy, r);
    buttonBase(cx, cy, r, hov);
    // a gift box with a ribbon
    glColor4f(0.62f, 0.36f, 0.86f, 1.0f); rect(cx - 0.034f, cy - 0.034f, cx + 0.034f, cy + 0.014f);
    glColor4f(0.72f, 0.46f, 0.94f, 1.0f); rect(cx - 0.040f, cy + 0.014f, cx + 0.040f, cy + 0.030f);
    glColor4f(0.98f, 0.82f, 0.25f, 1.0f); rect(cx - 0.007f, cy - 0.034f, cx + 0.007f, cy + 0.030f);
    circle(cx - 0.014f, cy + 0.038f, 0.012f, 10); circle(cx + 0.014f, cy + 0.038f, 0.012f, 10);
    if (count > 0)
    {
        char b[16]; std::snprintf(b, sizeof(b), "%d", count);
        glColor4f(0.90f, 0.20f, 0.25f, 1.0f); circle(cx + 0.045f, cy - 0.045f, 0.024f, 14);
        drawText(cx + 0.045f, cy - 0.058f, 0.0045f, rgb(1, 1, 1), b, true);
    }
    if (hov) drawText(cx - r - 0.02f - textWidth("PRIZES", 0.0075f), cy - 0.02f, 0.0075f, rgb(1, 1, 1), "PRIZES");
    return hov && mouse.pressed;
}

bool settingsButton(bool alone)
{
    const float cx = WORLD_W - (alone ? 0.27f : 0.43f), cy = 0.88f, r = 0.07f;
    const bool  hov = hover(cx, cy, r);
    buttonBase(cx, cy, r, hov);
    // a gear: 8 teeth around a ring
    glColor4f(0.92f, 0.92f, 0.96f, 1.0f);
    for (int i = 0; i < 8; i++)
    {
        const float a = i * 0.7854f, c = std::cos(a), s = std::sin(a), px = -s, py = c;
        quad(cx + c * 0.026f + px * 0.009f, cy + s * 0.026f + py * 0.009f, cx + c * 0.042f + px * 0.007f, cy + s * 0.042f + py * 0.007f,
             cx + c * 0.042f - px * 0.007f, cy + s * 0.042f - py * 0.007f, cx + c * 0.026f - px * 0.009f, cy + s * 0.026f - py * 0.009f);
    }
    circle(cx, cy, 0.031f, 20);
    glColor4f(0.30f, 0.32f, 0.45f, 1.0f); circle(cx, cy, 0.013f, 14);
    if (hov) drawText(cx - r - 0.02f - textWidth("SETTINGS", 0.0075f), cy - 0.02f, 0.0075f, rgb(1, 1, 1), "SETTINGS");
    return hov && mouse.pressed;
}

}   // namespace ui
