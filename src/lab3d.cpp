// lab3d.cpp - see lab3d.h
#include "lab3d.h"

#include "gfx3d.h"
#include "theme.h"
#include "ui.h"

#include <GLFW/glfw3.h>
#include <cmath>
#include <cstdio>
#include <vector>

using cg::V3;
using gfx::rgb;
using gfx::Color;

namespace lab3d
{
namespace
{
// ---- camera: orbit around the plaza (drag to turn) ----
float yaw = 0.6f, pitch = 0.36f, dist = 17.0f;
bool  dragging = false;
float lastX = 0, lastY = 0, idleT = 10.0f;
float simT = 0;

// ---- toggles ----
bool smooth = true, fog = true, ortho = false, cull = true;

// ---- scene data (built once) ----
g3d::Mesh terrain, spiral, roof, plaza;
bool built = false;
struct Tree { V3 p; float s; };
std::vector<Tree> trees;
int treesDrawn = 0, treesCulled = 0;

struct Pickable { const char* name; V3 c; float r; };
const Pickable PICKS[] = {
    {"Ferris wheel (hierarchical transforms)", V3(-4.5f, 3.4f, -1.5f), 3.3f},
    {"Helter-skelter (lathe + helix)",          V3(4.8f, 2.6f, -2.5f),  2.2f},
    {"Cottage (boxes + prism roof)",            V3(0.0f, 1.4f, -6.5f),  2.2f},
    {"Shiny ball (Phong n = 90)",               V3(1.6f, 0.7f, 2.6f),   0.75f},
    {"Matte ball (diffuse only)",               V3(3.4f, 0.7f, 2.2f),   0.75f},
};
int hovered = -1;

const V3 LAMPS[4] = {V3(-6.5f, 0, 4.0f), V3(6.5f, 0, 4.0f), V3(-7.0f, 0, -5.0f), V3(7.0f, 0, -5.5f)};

float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

// ---------------------------------------------------------------------------
void build()
{
    built = true;
    // terrain: diamond-square heights, flattened to a plaza in the middle, hills around it
    const int N = 6, size = (1 << N) + 1;
    std::vector<float> h = cg::diamondSquare(N, 0.95f, 2026u);
    const float cell = 1.2f, half = 0.5f * (size - 1) * cell;
    for (int z = 0; z < size; z++)
        for (int x = 0; x < size; x++)
        {
            const float wx = x * cell - half, wz = z * cell - half, r = std::sqrt(wx * wx + wz * wz);
            const float hill = gfx::smoothstep(10.0f, 30.0f, r);              // 0 in the plaza, 1 far out
            float& v = h[(size_t)z * size + x];
            v = hill * (0.4f + 0.8f * (v + 1.0f)) * (0.35f + 0.65f * hill) - 0.02f;
        }
    terrain = g3d::meshTerrain(h, size, cell, 7.5f, [](float y, float slope)
    {
        Color c = gfx::mix(rgb(0.36f, 0.62f, 0.30f), rgb(0.26f, 0.48f, 0.24f), gfx::smoothstep(0.0f, 3.0f, y));   // meadow
        c = gfx::mix(c, rgb(0.50f, 0.46f, 0.42f), gfx::smoothstep(0.35f, 0.60f, slope));                         // steep = rock
        c = gfx::mix(c, rgb(0.96f, 0.97f, 1.0f), gfx::smoothstep(7.0f, 9.0f, y));                                // high = snow
        return c;
    });
    terrain.compile();

    // plaza: a finely subdivided disc (lathe of many rings). Gouraud shading only evaluates the
    // light at the vertices, so the small pools of lamp light need many vertices to show up.
    {
        std::vector<cg::V2> prof;
        for (int i = 36; i >= 0; i--) prof.push_back(cg::V2(9.0f * i / 36.0f, 0.01f));   // outside -> centre: normal faces up
        plaza = g3d::meshLathe(prof, 72, false, false);
        plaza.compile();
    }
    // helter-skelter slide: a helix ribbon r in [0.9, 1.9], 2.5 turns, 4.2 high (both faces)
    {
        const int S = 160;
        const float turns = 2.5f, H = 4.2f;
        for (int side = 0; side < 2; side++)
        {
            const V3 nrm(0, side == 0 ? 1.0f : -1.0f, 0);
            const unsigned base = (unsigned)spiral.p.size();
            for (int i = 0; i <= S; i++)
            {
                const float u = (float)i / S, a = u * turns * gfx::TAU, y = H * (1.0f - u) + 0.15f;
                spiral.add(V3(0.95f * std::cos(a), y, 0.95f * std::sin(a)), nrm);
                spiral.add(V3(1.90f * std::cos(a), y - 0.12f, 1.90f * std::sin(a)), nrm);
            }
            for (int i = 0; i < S; i++)
            {
                const unsigned a = base + 2 * i, b = a + 1, c = a + 3, d = a + 2;
                spiral.tri(a, b, c, nrm);
                spiral.tri(a, c, d, nrm);
            }
        }
        spiral.compile();
    }
    // cottage roof: a triangular prism (two slopes + two gables)
    {
        const float w = 1.7f, d = 1.4f, hgt = 1.1f;
        auto quad = [](g3d::Mesh& m, V3 a, V3 b, V3 c, V3 dd)
        {
            const V3 n = cg::normalize(cg::cross(b - a, c - a));
            const unsigned i0 = m.add(a, n), i1 = m.add(b, n), i2 = m.add(c, n), i3 = m.add(dd, n);
            const V3 out = n.y < 0 ? n * -1.0f : n;           // roof slopes face up/out
            m.tri(i0, i1, i2, out); m.tri(i0, i2, i3, out);
        };
        quad(roof, V3(-w, 0, d), V3(w, 0, d), V3(w, hgt, 0), V3(-w, hgt, 0));
        quad(roof, V3(-w, 0, -d), V3(-w, hgt, 0), V3(w, hgt, 0), V3(w, 0, -d));
        for (int s = -1; s <= 1; s += 2)
        {
            const V3 n((float)s, 0, 0);
            const unsigned a = roof.add(V3(s * w, 0, -d), n), b = roof.add(V3(s * w, 0, d), n), c = roof.add(V3(s * w, hgt, 0), n);
            roof.tri(a, b, c, n);
        }
        roof.compile();
    }
    // a ring of trees around the plaza (they are culled when outside the view frustum)
    for (int i = 0; i < 60; i++)
    {
        const float a = gfx::TAU * cg::hashU(i * 31u + 7u), r = 11.0f + 9.0f * cg::hashU(i * 17u + 3u);
        trees.push_back(Tree{V3(r * std::cos(a), 0, r * std::sin(a)), 0.8f + 0.5f * cg::hashU(i * 5u + 1u)});
    }
}

g3d::Camera camera()
{
    g3d::Camera c;
    c.target = V3(0, 1.6f, 0);
    c.eye = c.target + V3(std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)) * dist;
    c.fovy = 0.95f;
    c.zNear = 0.2f; c.zFar = 200.0f;
    c.ortho = ortho;
    c.orthoH = 7.5f;
    return c;
}

// ---------------------------------------------------------------------------
// Objects. Called twice: once for the planar shadows (colours ignored), once for real.
// ---------------------------------------------------------------------------
void tree(const Tree& t)
{
    g3d::color(rgb(0.45f, 0.30f, 0.18f)); g3d::cylinder(t.p, 0.16f * t.s, 1.0f * t.s);
    g3d::color(rgb(0.18f, 0.45f, 0.26f)); g3d::cone(t.p + V3(0, 0.7f * t.s, 0), 0.85f * t.s, 1.6f * t.s);
    g3d::color(rgb(0.22f, 0.54f, 0.30f)); g3d::cone(t.p + V3(0, 1.5f * t.s, 0), 0.62f * t.s, 1.3f * t.s);
}

void ferrisWheel(float t)
{
    const V3 hub(-4.5f, 3.5f, -1.5f);
    const float R = 2.6f, ang = t * 0.35f;
    // static A-frame legs
    g3d::color(rgb(0.85f, 0.85f, 0.90f));
    for (int s = -1; s <= 1; s += 2)
    {
        const V3 top = hub + V3(0, 0, s * 0.45f);
        g3d::beam(top, V3(hub.x - 1.6f, 0, hub.z + s * 0.9f), 0.08f);
        g3d::beam(top, V3(hub.x + 1.6f, 0, hub.z + s * 0.9f), 0.08f);
    }
    g3d::color(rgb(0.70f, 0.70f, 0.75f));
    g3d::beam(hub + V3(0, 0, -0.55f), hub + V3(0, 0, 0.55f), 0.12f);          // axle

    // ---- hierarchy: wheel frame (rotates) -> rims, spokes ----
    glPushMatrix();
    glTranslatef(hub.x, hub.y, hub.z);
    glRotatef(ang * 57.2958f, 0, 0, 1);              // the whole wheel turns about the axle (z)
    for (int s = -1; s <= 1; s += 2)
    {
        glPushMatrix();
        glTranslatef(0, 0, s * 0.35f);
        glRotatef(90, 1, 0, 0);                      // torus is built around y: stand it up in the xy plane
        g3d::color(rgb(0.95f, 0.30f, 0.30f));
        g3d::torus(V3(0, 0, 0), R, 0.06f);
        glPopMatrix();
    }
    g3d::color(rgb(0.96f, 0.86f, 0.40f));
    for (int k = 0; k < 8; k++)
    {
        const float a = gfx::TAU * k / 8.0f;
        for (int s = -1; s <= 1; s += 2) g3d::beam(V3(0, 0, s * 0.35f), V3(R * std::cos(a), R * std::sin(a), s * 0.35f), 0.035f);
    }
    glPopMatrix();

    // ---- gondolas: placed WITH the wheel's rotation, but NOT rotated themselves -> stay upright ----
    const Color cols[4] = {rgb(0.30f, 0.60f, 0.95f), rgb(0.98f, 0.70f, 0.20f), rgb(0.45f, 0.80f, 0.40f), rgb(0.85f, 0.40f, 0.85f)};
    for (int k = 0; k < 8; k++)
    {
        const float a = ang + gfx::TAU * k / 8.0f;
        const V3 pin = hub + V3(R * std::cos(a), R * std::sin(a), 0);
        g3d::color(rgb(0.4f, 0.4f, 0.45f)); g3d::beam(pin - V3(0, 0.35f, 0), pin, 0.025f);
        g3d::color(cols[k % 4]);             g3d::box(pin - V3(0, 0.55f, 0), V3(0.5f, 0.42f, 0.5f));
        g3d::color(rgb(0.95f, 0.95f, 0.95f)); g3d::box(pin - V3(0, 0.31f, 0), V3(0.56f, 0.06f, 0.56f));
    }
}

void helterSkelter()
{
    const V3 b(4.8f, 0, -2.5f);
    glPushMatrix();
    glTranslatef(b.x, b.y, b.z);
    // tower: surface of revolution, stripes = stacked cylinders
    for (int i = 0; i < 6; i++) { g3d::color(i % 2 ? rgb(0.95f, 0.95f, 0.92f) : rgb(0.90f, 0.25f, 0.25f)); g3d::cylinder(V3(0, i * 0.75f, 0), 0.95f, 0.75f); }
    g3d::color(rgb(0.25f, 0.45f, 0.85f)); g3d::cone(V3(0, 4.5f, 0), 1.15f, 1.3f);
    g3d::color(rgb(0.98f, 0.82f, 0.25f)); spiral.draw();
    glPopMatrix();
}

void cottage()
{
    const V3 b(0, 0, -6.5f);
    g3d::color(rgb(0.96f, 0.90f, 0.78f)); g3d::box(b + V3(0, 0.85f, 0), V3(3.0f, 1.7f, 2.4f));
    g3d::color(rgb(0.45f, 0.28f, 0.16f)); g3d::box(b + V3(0, 0.55f, 1.21f), V3(0.6f, 1.1f, 0.05f));
    g3d::color(rgb(0.55f, 0.78f, 0.95f));
    for (int s = -1; s <= 1; s += 2) g3d::box(b + V3(s * 0.95f, 1.05f, 1.21f), V3(0.5f, 0.45f, 0.05f));
    glPushMatrix(); glTranslatef(b.x, b.y + 1.7f, b.z);
    g3d::color(rgb(0.78f, 0.26f, 0.20f)); roof.draw();
    glPopMatrix();
    g3d::color(rgb(0.55f, 0.50f, 0.48f)); g3d::box(b + V3(0.9f, 2.5f, -0.3f), V3(0.35f, 0.9f, 0.35f));    // chimney
}

void balls()
{
    g3d::material(0.9f, 90.0f);                        // shiny: strong, tight highlight
    g3d::color(rgb(0.85f, 0.15f, 0.20f)); g3d::sphere(V3(1.6f, 0.7f, 2.6f), 0.7f);
    g3d::material(0.0f, 1.0f);                         // matte: no specular term
    g3d::color(rgb(0.20f, 0.50f, 0.90f)); g3d::sphere(V3(3.4f, 0.7f, 2.2f), 0.7f);
    g3d::material(0.25f, 24.0f);
}

void lampPost(const V3& p, bool on)
{
    g3d::color(rgb(0.20f, 0.22f, 0.26f)); g3d::cylinder(p, 0.07f, 2.6f);
    g3d::box(p + V3(0, 2.62f, 0), V3(0.36f, 0.06f, 0.36f));
    if (on) { glDisable(GL_LIGHTING); g3d::color(rgb(1.0f, 0.92f, 0.62f)); g3d::sphere(p + V3(0, 2.45f, 0), 0.17f); glEnable(GL_LIGHTING); }
    else    { g3d::color(rgb(0.85f, 0.85f, 0.80f)); g3d::sphere(p + V3(0, 2.45f, 0), 0.17f); }
}

void objects(float t, bool on)
{
    ferrisWheel(t);
    helterSkelter();
    cottage();
    balls();
    for (const V3& l : LAMPS) lampPost(l, on);
}

}   // namespace

// ===========================================================================
void update(double dt, const Input& in)
{
    simT += (float)dt;
    idleT += (float)dt;
    if (in.valid && in.pressed) { dragging = true; lastX = in.x; lastY = in.y; }
    if (dragging && in.valid && in.down)
    {
        yaw   -= (in.x - lastX) * 1.6f;
        pitch  = clampf(pitch - (in.y - lastY) * 1.2f, 0.06f, 1.35f);
        lastX = in.x; lastY = in.y; idleT = 0;
    }
    if (!in.down || in.released) dragging = false;
    if (idleT > 3.0f) yaw += (float)dt * 0.12f;          // slow automatic orbit when you are not dragging

    hovered = -1;
    if (in.valid && built)                               // ray picking (uses last frame's matrices)
    {
        const cg::Ray r = g3d::mouseRay(in.x, in.y);
        float best = 1e30f;
        for (int i = 0; i < (int)(sizeof(PICKS) / sizeof(PICKS[0])); i++)
        {
            const float d = cg::raySphere(r, PICKS[i].c, PICKS[i].r);
            if (d >= 0 && d < best) { best = d; hovered = i; }
        }
    }
}

void draw(float t)
{
    if (!built) build();
    t = simT > 0 ? simT : t;

    // sky (2D gradient behind everything) + stars / moon at night
    {
        const bool old = gfx::useTint; gfx::useTint = false;
        gfx::rectV(-gfx::WORLD_W, -1.0f, gfx::WORLD_W, 1.0f, g3d::skyHorizon(), g3d::skyTop());
        theme::drawStarsAndMoon(1.25f, 0.70f, 0.07f, t * 0.01f);
        gfx::useTint = old;
    }

    const g3d::Sun sun = g3d::sunFromClock();
    const bool lampsOn = sun.night > 0.5f || theme::cur().windowsLit > 0.5f;
    g3d::setShading(smooth);
    g3d::setCulling(cull);
    g3d::begin(camera());
    g3d::applySun(sun);
    g3d::pointLightsOff();
    if (lampsOn) for (int i = 0; i < 4; i++) g3d::pointLight(i + 1, LAMPS[i] + V3(0, 2.45f, 0), rgb(1.0f, 0.85f, 0.55f), 0.10f);
    if (fog) g3d::fogLinear(g3d::skyHorizon(), 22.0f, 70.0f); else g3d::fogOff();

    terrain.draw();                                                          // ground (per-vertex colours)
    g3d::color(rgb(0.62f, 0.57f, 0.50f)); g3d::cylinder(V3(0, -0.25f, 0), 9.0f, 0.25f); plaza.draw();   // stone plaza

    g3d::shadowsBegin(sun, 0.01f);                                           // planar shadows on the plaza
    objects(t, lampsOn);
    g3d::shadowsEnd();

    objects(t, lampsOn);

    treesDrawn = treesCulled = 0;
    for (const Tree& tr : trees)                                             // view-frustum culling
    {
        if (!g3d::frustum().sphereVisible(tr.p + V3(0, 1.4f * tr.s, 0), 1.8f * tr.s)) { treesCulled++; continue; }
        treesDrawn++;
        tree(tr);
    }

    if (hovered >= 0)                                                        // picked object: a ring on the ground
    {
        glDisable(GL_LIGHTING);
        g3d::color(rgb(1.0f, 0.90f, 0.30f, 0.9f));
        const V3 c = PICKS[hovered].c;
        g3d::torus(V3(c.x, 0.08f, c.z), PICKS[hovered].r * 0.9f, 0.05f);
        glEnable(GL_LIGHTING);
    }
    g3d::end();
}

void drawOverlay()
{
    const Color white = rgb(1, 1, 1, 0.95f), dim = rgb(0.85f, 0.90f, 1.0f, 0.85f);
    gfx::setColor(rgb(0.05f, 0.07f, 0.14f, 0.70f));
    gfx::rect(-gfx::WORLD_W + 0.03f, 0.40f, -0.55f, 0.80f);
    const float x = -gfx::WORLD_W + 0.07f;
    ui::drawText(x, 0.72f, 0.0080f, rgb(1.0f, 0.88f, 0.45f), "3D LAB - foundation test");
    char b[120];
    std::snprintf(b, sizeof(b), "Projection: %s     Shading: %s", ortho ? "ORTHOGRAPHIC" : "PERSPECTIVE", smooth ? "GOURAUD" : "FLAT");
    ui::drawText(x, 0.65f, 0.0050f, white, b);
    std::snprintf(b, sizeof(b), "Fog: %s     Back-face culling: %s", fog ? "ON" : "OFF", cull ? "ON" : "OFF");
    ui::drawText(x, 0.60f, 0.0050f, white, b);
    std::snprintf(b, sizeof(b), "Frustum culling: %d trees drawn, %d skipped", treesDrawn, treesCulled);
    ui::drawText(x, 0.55f, 0.0050f, white, b);
    ui::drawText(x, 0.48f, 0.0044f, dim, "Drag = orbit   F shading   G fog   P projection   C culling");
    ui::drawText(x, 0.43f, 0.0044f, dim, "T time of day (sun, moon, lamps)   point at objects = ray picking");

    if (hovered >= 0)
    {
        float sx = 0, sy = 0;
        g3d::project(PICKS[hovered].c + V3(0, PICKS[hovered].r, 0), sx, sy);   // matrices of the last 3D frame
        const char* nm = PICKS[hovered].name;
        const float w = ui::textWidth(nm, 0.0058f) * 0.5f + 0.03f;
        sx = clampf(sx, -gfx::WORLD_W + w, gfx::WORLD_W - w); sy = clampf(sy + 0.05f, -0.9f, 0.9f);
        gfx::setColor(rgb(0.08f, 0.10f, 0.20f, 0.85f)); gfx::rect(sx - w, sy - 0.02f, sx + w, sy + 0.06f);
        ui::drawText(sx, sy, 0.0058f, rgb(1.0f, 0.95f, 0.70f), nm, true);
    }
}

void key(int k)
{
    if (k == GLFW_KEY_F) smooth = !smooth;
    if (k == GLFW_KEY_G) fog = !fog;
    if (k == GLFW_KEY_P) ortho = !ortho;
    if (k == GLFW_KEY_C) cull = !cull;
}

}   // namespace lab3d
