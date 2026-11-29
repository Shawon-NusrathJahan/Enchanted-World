// fair_models.cpp - see fair_models.h
#include "fair_models.h"

#include "theme.h"

#include <algorithm>
#include <cmath>

namespace fairw
{
float crowdNow = 1.0f;
using gfx::rgb;
using g3d::color;

namespace
{
GLuint texPaving = 0, texGrass = 0, texWood = 0;
g3d::Mesh hills, slide, roof;
std::vector<Circle> circles_;
std::vector<Box>    boxes_;
struct Tree { V3 p; float s; };
std::vector<Tree> trees;
std::vector<V3> lampPosts;
bool built = false;

float hashf(uint32_t i) { return cg::hashU(i); }
float sstep(float a, float b, float x) { x = (x - a) / (b - a); x = x < 0 ? 0 : (x > 1 ? 1 : x); return x * x * (3 - 2 * x); }
Color shade(const Color& c, float k) { return rgb(c.r * k, c.g * k, c.b * k, c.a); }

const V3 INNER_TREES[] = {V3(-39, 0, 39), V3(39, 0, 39), V3(-39, 0, -39), V3(39, 0, -39), V3(-40, 0, -2), V3(40, 0, -16), V3(-20, 0, 40), V3(20, 0, 41)};

// ---- fountain particles ----
struct Drop { V3 p, v; float life; };
std::vector<Drop> drops;

// a triangular-prism roof (unit: 1 wide in x, 1 deep in z, 0.6 high)
g3d::Mesh makeRoof()
{
    g3d::Mesh m;
    auto addQuad = [&](V3 a, V3 b, V3 c, V3 d)
    {
        V3 n = cg::normalize(cg::cross(b - a, c - a));
        if (n.y < 0) n = n * -1.0f;
        const unsigned i0 = m.add(a, n), i1 = m.add(b, n), i2 = m.add(c, n), i3 = m.add(d, n);
        m.tri(i0, i1, i2, n); m.tri(i0, i2, i3, n);
    };
    addQuad(V3(-0.5f, 0, 0.5f), V3(0.5f, 0, 0.5f), V3(0.5f, 0.6f, 0), V3(-0.5f, 0.6f, 0));
    addQuad(V3(-0.5f, 0, -0.5f), V3(-0.5f, 0.6f, 0), V3(0.5f, 0.6f, 0), V3(0.5f, 0, -0.5f));
    for (int s = -1; s <= 1; s += 2)
    {
        const V3 n((float)s, 0, 0);
        const unsigned a = m.add(V3(s * 0.5f, 0, -0.5f), n), b = m.add(V3(s * 0.5f, 0, 0.5f), n), c = m.add(V3(s * 0.5f, 0.6f, 0), n);
        m.tri(a, b, c, n);
    }
    m.compile();
    return m;
}

void addBox(float cx, float cz, float hx, float hz) { boxes_.push_back(Box{cx - hx, cz - hz, cx + hx, cz + hz}); }

// a market stall: counter at the front, striped awning; `face` = +1 front looks to +x, -1 to -x
void stall(const V3& c, float face, const Color& a, const Color& b, bool wood = true)
{
    const float fx = c.x + face * 1.5f, bx = c.x - face * 1.5f;          // front and back x
    if (wood) g3d::useTexture(texWood);
    color(rgb(0.80f, 0.62f, 0.42f));
    g3d::box(V3(fx, 0.55f, c.z), V3(0.5f, 1.1f, 4.2f));                    // counter
    g3d::box(V3(bx, 1.5f, c.z), V3(0.2f, 3.0f, 4.2f));                     // back wall
    g3d::box(V3(c.x, 1.5f, c.z - 2.1f), V3(3.0f, 3.0f, 0.15f));            // side walls
    g3d::box(V3(c.x, 1.5f, c.z + 2.1f), V3(3.0f, 3.0f, 0.15f));
    g3d::useTexture(0);
    color(rgb(0.45f, 0.30f, 0.20f));
    g3d::box(V3(fx, 1.1f, c.z), V3(0.6f, 0.08f, 4.4f));                    // counter top
    for (int s = -1; s <= 1; s += 2) g3d::beam(V3(fx, 1.1f, c.z + s * 2.05f), V3(fx, 3.1f, c.z + s * 2.05f), 0.07f);
    // striped awning: slats sloping down to the front
    for (int k = 0; k < 8; k++)
    {
        const float z = c.z - 2.2f + 0.55f * (k + 0.5f);
        color(k % 2 ? a : b);
        glPushMatrix();
        glTranslatef(c.x + face * 0.4f, 3.25f, z);
        glRotatef(face * 12.0f, 0, 0, 1);
        g3d::box(V3(0, 0, 0), V3(3.9f, 0.08f, 0.55f));
        glPopMatrix();
    }
    // scalloped edge
    for (int k = 0; k < 8; k++) { color(k % 2 ? b : a); g3d::sphere(V3(fx + face * 0.5f, 2.85f, c.z - 2.2f + 0.55f * (k + 0.5f)), 0.2f); }
}

void lampPost(const V3& p, bool night)
{
    color(rgb(0.18f, 0.20f, 0.24f));
    g3d::cylinder(p, 0.09f, 3.6f);
    g3d::box(p + V3(0, 3.65f, 0), V3(0.5f, 0.08f, 0.5f));
    if (night) g3d::emissive(rgb(1.0f, 0.85f, 0.55f));
    color(night ? rgb(1.0f, 0.92f, 0.65f) : rgb(0.90f, 0.90f, 0.85f));
    g3d::sphere(p + V3(0, 3.42f, 0), 0.2f);
    g3d::emissive(rgb(0, 0, 0));
}

// bulbs hanging between two posts along a sagging curve (parabola: y = top - sag * 4u(1-u))
void stringLights(const V3& a, const V3& b, bool night, uint32_t seed)
{
    const Color cols[4] = {rgb(1.0f, 0.35f, 0.35f), rgb(1.0f, 0.85f, 0.30f), rgb(0.40f, 0.85f, 1.0f), rgb(0.55f, 1.0f, 0.50f)};
    glDisable(GL_LIGHTING);
    glColor4f(0.15f, 0.15f, 0.15f, 1.0f);
    glBegin(GL_LINE_STRIP);
    const int n = 12;
    for (int i = 0; i <= n; i++)
    {
        const float u = (float)i / n;
        const V3 p = cg::lerp(a, b, u) + V3(0, -0.9f * 4.0f * u * (1.0f - u), 0);
        glVertex3f(p.x, p.y, p.z);
    }
    glEnd();
    if (!night)                                                            // daytime: little triangular flags (bunting)
    {
        const V3 dir = cg::normalize(V3(b.x - a.x, 0, b.z - a.z));
        glBegin(GL_TRIANGLES);
        for (int i = 0; i < n; i++)
        {
            const float u = (i + 0.5f) / n;
            const V3 p = cg::lerp(a, b, u) + V3(0, -0.9f * 4.0f * u * (1.0f - u), 0);
            const Color c = cols[(i + seed + 1) % 4];
            glColor4f(c.r, c.g, c.b, 1.0f);
            const V3 l = p - dir * 0.18f, r = p + dir * 0.18f, d = p + V3(0, -0.45f, 0);
            glVertex3f(l.x, l.y, l.z); glVertex3f(r.x, r.y, r.z); glVertex3f(d.x, d.y, d.z);
            glVertex3f(r.x, r.y, r.z); glVertex3f(l.x, l.y, l.z); glVertex3f(d.x, d.y, d.z);
        }
        glEnd();
    }
    for (int i = 1; i < n; i++)
    {
        const float u = (float)i / n;
        const V3 p = cg::lerp(a, b, u) + V3(0, -0.9f * 4.0f * u * (1.0f - u) - 0.12f, 0);
        const Color c = cols[(i + seed) % 4];
        const float k = night ? 1.0f : 0.55f;
        glColor4f(c.r * k, c.g * k, c.b * k, 1.0f);
        glPushMatrix(); glTranslatef(p.x, p.y, p.z); glScalef(0.07f, 0.09f, 0.07f);
        g3d::sphere(V3(0, 0, 0), 1.0f);
        glPopMatrix();
    }
    glEnable(GL_LIGHTING);
}

void tree(const Tree& t, bool lod)
{
    if (lod) { color(rgb(0.17f, 0.42f, 0.25f)); g3d::cone(t.p, 1.4f * t.s, 4.5f * t.s); return; }
    color(rgb(0.42f, 0.30f, 0.18f)); g3d::cylinder(t.p, 0.22f * t.s, 1.6f * t.s);
    color(rgb(0.20f, 0.48f, 0.27f)); g3d::sphere(t.p + V3(0, 2.4f * t.s, 0), 1.3f * t.s);
    color(rgb(0.24f, 0.54f, 0.30f)); g3d::sphere(t.p + V3(0.5f * t.s, 3.1f * t.s, 0.3f * t.s), 0.9f * t.s);
}

// a horse for the carousel (boxes = body, neck, head, legs)
void horse(const Color& body, const Color& saddle)
{
    color(body);
    g3d::box(V3(0, 0, 0), V3(0.45f, 0.45f, 1.2f));
    glPushMatrix(); glTranslatef(0, 0.35f, 0.55f); glRotatef(-35, 1, 0, 0); g3d::box(V3(0, 0.15f, 0), V3(0.3f, 0.6f, 0.3f)); glPopMatrix();
    g3d::box(V3(0, 0.72f, 0.82f), V3(0.28f, 0.28f, 0.55f));
    for (int i = 0; i < 4; i++)
    {
        const float x = i % 2 ? 0.15f : -0.15f, z = i < 2 ? 0.45f : -0.45f;
        g3d::beam(V3(x, -0.2f, z), V3(x, -0.65f, z + (i < 2 ? 0.25f : -0.2f)), 0.06f);
    }
    color(saddle); g3d::box(V3(0, 0.26f, -0.05f), V3(0.5f, 0.1f, 0.5f));
    color(rgb(0.95f, 0.85f, 0.40f)); g3d::box(V3(0, 0.62f, 0.62f), V3(0.08f, 0.5f, 0.1f));   // mane
}
}   // namespace

// ===========================================================================
const std::vector<Circle>& circles() { return circles_; }
const std::vector<Box>&    boxes()   { return boxes_; }

void build()
{
    if (built) return;
    built = true;
    // ---- procedural textures (texture mapping + mipmaps) ----
    texPaving = g3d::makeTexture(64, 64, [](int x, int y)
    {
        const int tx = x / 16, ty = y / 16, ox = (ty % 2) * 8;            // running bond stone tiles
        const int lx = (x + ox) % 16, ly = y % 16;
        const bool grout = lx == 0 || ly == 0;
        const float v = 0.86f + 0.12f * cg::hashU((uint32_t)(((x + ox) / 16) * 31 + ty * 97)) - 0.05f * cg::hashU((uint32_t)(x * 13 + y * 71));
        (void)tx;
        return grout ? rgb(0.55f, 0.52f, 0.48f) : rgb(0.88f * v, 0.82f * v, 0.72f * v);
    });
    texGrass = g3d::makeTexture(64, 64, [](int x, int y)
    {
        const float n = cg::hashU((uint32_t)(x * 73856093u ^ y * 19349663u));
        const float m = 0.5f + 0.5f * std::sin(x * 0.4f) * std::sin(y * 0.3f);
        return rgb(0.30f + 0.10f * n, 0.55f + 0.12f * m + 0.06f * n, 0.25f + 0.06f * n);
    });
    texWood = g3d::makeTexture(64, 64, [](int x, int y)
    {
        const int plank = y / 8;
        const float grain = 0.5f + 0.5f * std::sin(x * 0.35f + plank * 2.1f + 3.0f * std::sin(y * 0.6f));
        const float k = (y % 8 == 0) ? 0.55f : 0.85f + 0.12f * grain + 0.05f * cg::hashU((uint32_t)plank * 7u);
        return rgb(0.78f * k, 0.58f * k, 0.38f * k);
    });

    // ---- hills around the fair (diamond-square), flat in the middle ----
    {
        const int N = 6, S = (1 << N) + 1;
        std::vector<float> h = cg::diamondSquare(N, 1.0f, 909u);
        const float cell = 7.0f, half = 0.5f * (S - 1) * cell;
        for (int z = 0; z < S; z++)
            for (int x = 0; x < S; x++)
            {
                const float wx = x * cell - half, wz = z * cell - half, r = std::sqrt(wx * wx + wz * wz);
                float& v = h[(size_t)z * S + x];
                v = sstep(70.0f, 200.0f, r) * (12.0f + 30.0f * (v + 1.0f)) - 0.15f;
            }
        hills = g3d::meshTerrain(h, S, cell, 1.0f, [](float y, float)
        {
            return gfx::mix(rgb(0.36f, 0.62f, 0.30f), rgb(0.24f, 0.46f, 0.26f), sstep(5.0f, 40.0f, y));
        });
        hills.compile();
    }
    slide = g3d::Mesh();
    {
        const int S = 220;
        const float turns = 3.0f;
        for (int side = 0; side < 2; side++)
        {
            const V3 nrm(0, side == 0 ? 1.0f : -1.0f, 0);
            const unsigned base = (unsigned)slide.p.size();
            for (int i = 0; i <= S; i++)
            {
                const float u = (float)i / S, a = u * turns * gfx::TAU, y = (HELTER_H - 1.2f) * (1.0f - u) + 0.5f;
                slide.add(V3(2.3f * std::cos(a), y + 0.18f, 2.3f * std::sin(a)), nrm);
                slide.add(V3(4.2f * std::cos(a), y, 4.2f * std::sin(a)), nrm);
            }
            for (int i = 0; i < S; i++)
            {
                const unsigned a = base + 2 * i, b = a + 1, c = a + 3, d = a + 2;
                slide.tri(a, b, c, nrm); slide.tri(a, c, d, nrm);
            }
        }
        slide.compile();
    }
    roof = makeRoof();

    // ---- obstacles for walking ----
    circles_ = {{FOUNTAIN.x, FOUNTAIN.z, 5.6f}, {CAROUSEL.x, CAROUSEL.z, CAROUSEL_R + 0.6f}, {HELTER.x, HELTER.z, 4.6f},
                {CHAIRS.x, CHAIRS.z, 9.4f}, {CIRCUS.x, CIRCUS.z, CIRCUS_R + 0.3f}, {DUCKPOND.x, DUCKPOND.z, 2.7f},
                {FERRIS.x - 4.0f, FERRIS.z, 1.0f}, {FERRIS.x + 4.0f, FERRIS.z, 1.0f}};
    for (const V3& s : {CANDY, ICECREAM, POPCORN, TEA, JUICE}) addBox(s.x, s.z, 1.6f, 2.2f);
    for (int k = 0; k < 4; k++) circles_.push_back(Circle{FOODCOURT.x + (k % 2) * 5.0f - 2.5f, FOODCOURT.z + (k / 2) * 5.0f - 2.5f, 1.3f});   // tables
    for (int k = 0; k < 8; k++) { const float a = gfx::TAU * k / 8.0f; circles_.push_back(Circle{8.6f * std::cos(a), 8.6f * std::sin(a), 0.8f}); }   // benches
    for (int k = 0; k < 4; k++) for (int s = -1; s <= 1; s += 2) addBox(s * 6.4f, 17.0f + 6.0f * k, 0.5f, 0.8f);                // planters
    for (const V3& t : INNER_TREES) circles_.push_back(Circle{t.x, t.z, 0.9f});
    for (const V3& s : {DARTS, COCONUT, RINGTOSS}) addBox(s.x, s.z, 1.6f, 2.2f);
    addBox(BOOTH.x, BOOTH.z, 1.3f, 1.3f);
    addBox(FERRIS.x, FERRIS.z - 1.4f, 5.0f, 0.6f);
    // the mirror hall: four walls, a door gap on the west side (|z - M.z| < 1.2)
    const float mx = MIRRORS.x, mz = MIRRORS.z;
    boxes_.push_back(Box{mx - MIRRORS_HW, mz - MIRRORS_HD - 0.2f, mx + MIRRORS_HW, mz - MIRRORS_HD + 0.2f});
    boxes_.push_back(Box{mx - MIRRORS_HW, mz + MIRRORS_HD - 0.2f, mx + MIRRORS_HW, mz + MIRRORS_HD + 0.2f});
    boxes_.push_back(Box{mx + MIRRORS_HW - 0.2f, mz - MIRRORS_HD, mx + MIRRORS_HW + 0.2f, mz + MIRRORS_HD});
    boxes_.push_back(Box{mx - MIRRORS_HW - 0.2f, mz - MIRRORS_HD, mx - MIRRORS_HW + 0.2f, mz - 1.2f});
    boxes_.push_back(Box{mx - MIRRORS_HW - 0.2f, mz + 1.2f, mx - MIRRORS_HW + 0.2f, mz + MIRRORS_HD});

    // ---- scenery ----
    for (int i = 0; i < 160; i++)
    {
        const float a = gfx::TAU * hashf(i * 3u + 5u), r = 52.0f + 70.0f * hashf(i * 3u + 6u);
        trees.push_back(Tree{V3(r * std::cos(a), 0, r * std::sin(a)), 0.9f + 0.6f * hashf(i * 3u + 7u)});
    }
    for (int k = 0; k < 8; k++) { const float a = gfx::TAU * k / 8.0f + 0.39f; lampPosts.push_back(V3(13.5f * std::cos(a), 0, 13.5f * std::sin(a))); }
    for (int k = 0; k < 4; k++) { lampPosts.push_back(V3(-4.4f, 0, 15.0f + 6.5f * k)); lampPosts.push_back(V3(4.4f, 0, 15.0f + 6.5f * k)); }
    for (const V3& l : lampPosts) circles_.push_back(Circle{l.x, l.z, 0.3f});
}

// ===========================================================================
void drawSky(float ambient)
{
    const bool old = gfx::useTint; gfx::useTint = false;
    gfx::rectV(-gfx::WORLD_W, -1.0f, gfx::WORLD_W, 1.0f, g3d::skyHorizon(), g3d::skyTop());
    theme::drawStarsAndMoon(1.25f, 0.72f, 0.07f, ambient * 0.01f);
    gfx::useTint = old;
}

void drawSurroundings()
{
    hills.draw();
    g3d::useTexture(texGrass);
    color(rgb(1, 1, 1));
    g3d::texturedGround(-110.0f, -110.0f, 110.0f, 110.0f, -0.02f, 0.25f, 16);
    g3d::useTexture(0);
    const V3 eye = g3d::view().inverse().point(V3(0, 0, 0));
    for (const Tree& t : trees)
    {
        if (!g3d::frustum().sphereVisible(t.p + V3(0, 2.5f * t.s, 0), 3.0f * t.s)) continue;   // view-frustum culling
        tree(t, cg::len(t.p - eye) > 70.0f);                                                      // level of detail
    }
}

void drawGround()
{
    color(rgb(1, 1, 1));
    g3d::useTexture(texPaving);                                          // tessellated: lamps light it at night
    g3d::texturedGround(-EDGE, -EDGE, EDGE, EDGE, 0.0f, 0.35f, 36);
    g3d::useTexture(0);
}

void drawFence(bool night)
{
    color(rgb(0.95f, 0.95f, 0.92f));
    for (int side = 0; side < 4; side++)
        for (int i = 0; i <= 30; i++)
        {
            const float u = -EDGE + 2.0f * EDGE * i / 30.0f;
            V3 p = side == 0 ? V3(u, 0, -EDGE) : side == 1 ? V3(u, 0, EDGE) : side == 2 ? V3(-EDGE, 0, u) : V3(EDGE, 0, u);
            if (side == 1 && std::fabs(u) < 4.0f) continue;                // the gate
            g3d::box(p + V3(0, 0.6f, 0), V3(0.18f, 1.2f, 0.18f));
        }
    for (int side = 0; side < 4; side++)
        for (int r = 0; r < 2; r++)
        {
            const float y = 0.45f + 0.5f * r;
            if (side == 1) { g3d::beam(V3(-EDGE, y, EDGE), V3(-4, y, EDGE), 0.05f); g3d::beam(V3(4, y, EDGE), V3(EDGE, y, EDGE), 0.05f); continue; }
            const V3 a = side == 0 ? V3(-EDGE, y, -EDGE) : side == 2 ? V3(-EDGE, y, -EDGE) : V3(EDGE, y, -EDGE);
            const V3 b = side == 0 ? V3(EDGE, y, -EDGE) : side == 2 ? V3(-EDGE, y, EDGE) : V3(EDGE, y, EDGE);
            g3d::beam(a, b, 0.05f);
        }
    // entrance arch
    for (int s = -1; s <= 1; s += 2)
    {
        color(rgb(0.85f, 0.25f, 0.30f)); g3d::cylinder(V3(s * 3.8f, 0, EDGE), 0.45f, 5.5f);
        color(rgb(0.98f, 0.82f, 0.25f)); g3d::sphere(V3(s * 3.8f, 5.8f, EDGE), 0.55f);
    }
    color(rgb(0.20f, 0.35f, 0.75f)); g3d::box(V3(0, 5.2f, EDGE), V3(7.0f, 1.3f, 0.3f));
    color(rgb(0.98f, 0.82f, 0.25f)); g3d::box(V3(0, 5.2f, EDGE + 0.16f), V3(6.4f, 0.9f, 0.05f));
    stringLights(V3(-3.8f, 5.6f, EDGE), V3(3.8f, 5.6f, EDGE), night, 1u);
}

void drawStatic(float t, bool night, float crowd)
{
    auto present = [&](uint32_t id) { return cg::hashU(id * 7919u + 3u) < crowd; };   // is this person out at this hour?
    // ticket booth
    g3d::useTexture(texWood);
    color(rgb(0.95f, 0.80f, 0.55f)); g3d::box(BOOTH + V3(0, 1.3f, 0), V3(2.4f, 2.6f, 2.4f));
    g3d::useTexture(0);
    color(rgb(0.15f, 0.20f, 0.30f)); g3d::box(BOOTH + V3(-1.21f, 1.5f, 0), V3(0.05f, 0.9f, 1.4f));   // window
    color(rgb(0.98f, 0.82f, 0.25f)); g3d::box(BOOTH + V3(-1.25f, 2.25f, 0), V3(0.08f, 0.35f, 1.8f)); // TICKETS sign board
    glPushMatrix(); glTranslatef(BOOTH.x, 2.6f, BOOTH.z); glScalef(3.0f, 2.2f, 3.0f); color(rgb(0.80f, 0.20f, 0.28f)); roof.draw(); glPopMatrix();
    // food stalls (front faces the path at +x) and game stalls (front faces -x)
    stall(CANDY, 1.0f, rgb(0.98f, 0.55f, 0.75f), rgb(1, 1, 1));
    stall(ICECREAM, 1.0f, rgb(0.45f, 0.75f, 0.98f), rgb(1, 1, 1));
    stall(POPCORN, 1.0f, rgb(0.95f, 0.25f, 0.25f), rgb(1, 1, 1));
    stall(DARTS, -1.0f, rgb(0.30f, 0.55f, 0.95f), rgb(0.98f, 0.85f, 0.30f));
    stall(COCONUT, -1.0f, rgb(0.35f, 0.70f, 0.35f), rgb(0.98f, 0.92f, 0.70f));
    stall(RINGTOSS, -1.0f, rgb(0.70f, 0.40f, 0.85f), rgb(1, 1, 1));
    stall(TEA, 1.0f, rgb(0.30f, 0.60f, 0.30f), rgb(0.98f, 0.92f, 0.70f));
    stall(JUICE, 1.0f, rgb(0.98f, 0.65f, 0.15f), rgb(1, 1, 1));
    color(rgb(0.75f, 0.75f, 0.78f)); g3d::cylinder(TEA + V3(1.35f, 1.15f, -0.8f), 0.28f, 0.6f);       // the tea urn
    color(rgb(0.98f, 0.65f, 0.15f)); for (int k = -1; k <= 1; k++) g3d::cylinder(JUICE + V3(1.4f, 1.15f, k * 0.9f), 0.12f, 0.35f);
    // vendors behind the counters (if the stalls are open at this hour)
    {
        const V3 food[5] = {CANDY, ICECREAM, POPCORN, TEA, JUICE};
        for (int k = 0; k < 5; k++) if (crowd > 0.05f) drawVillager(food[k] + V3(0.5f, 0, 0.9f), gfx::PI * 0.5f, 0.0f, lookFor(1200 + k));
        const V3 games[3] = {DARTS, COCONUT, RINGTOSS};
        for (int k = 0; k < 3; k++) if (crowd > 0.05f) drawVillager(games[k] + V3(-0.2f, 0, 1.6f), -gfx::PI * 0.5f, 0.0f, lookFor(1300 + k));
        if (crowd > 0.05f) drawVillager(BOOTH + V3(0.1f, 0, 0.0f), -gfx::PI * 0.5f, 0.0f, lookFor(1400));   // ticket seller
    }
    // food court: tables with striped umbrellas and stools
    for (int k = 0; k < 4; k++)
    {
        const V3 c = FOODCOURT + V3((k % 2) * 5.0f - 2.5f, 0, (k / 2) * 5.0f - 2.5f);
        g3d::useTexture(texWood);
        color(rgb(0.85f, 0.65f, 0.45f)); g3d::cylinder(c + V3(0, 0.75f, 0), 0.9f, 0.08f);
        g3d::useTexture(0);
        color(rgb(0.35f, 0.35f, 0.38f)); g3d::cylinder(c, 0.06f, 2.5f);
        color(k % 2 ? rgb(0.25f, 0.55f, 0.90f) : rgb(0.95f, 0.35f, 0.35f)); g3d::cone(c + V3(0, 2.2f, 0), 1.5f, 0.6f);
        for (int j = 0; j < 3; j++)
        {
            const float a = gfx::TAU * j / 3.0f + k;
            const V3 st = c + V3(1.25f * std::cos(a), 0, 1.25f * std::sin(a));
            color(rgb(0.55f, 0.40f, 0.28f)); g3d::cylinder(st, 0.22f, 0.45f);
            if (present(2000u + k * 3u + j)) drawVillager(st + V3(0, -0.42f, 0), std::atan2(-std::cos(a), -std::sin(a)), -1.0f, lookFor(2000 + k * 3 + j));   // facing the table
        }
    }
    // benches around the fountain (some with people resting)
    for (int k = 0; k < 8; k++)
    {
        const float a = gfx::TAU * k / 8.0f;
        const V3 b(8.6f * std::cos(a), 0, 8.6f * std::sin(a));
        glPushMatrix(); glTranslatef(b.x, 0, b.z); glRotatef(-a * 57.2958f + 90.0f, 0, 1, 0);
        g3d::useTexture(texWood);
        color(rgb(0.80f, 0.60f, 0.40f)); g3d::box(V3(0, 0.45f, 0), V3(1.8f, 0.08f, 0.5f)); g3d::box(V3(0, 0.80f, 0.24f), V3(1.8f, 0.4f, 0.06f));
        g3d::useTexture(0);
        color(rgb(0.25f, 0.25f, 0.28f)); for (int s = -1; s <= 1; s += 2) g3d::box(V3(s * 0.8f, 0.22f, 0), V3(0.08f, 0.45f, 0.5f));
        glPopMatrix();
        if (k % 2 == 0 && present(2100u + k)) drawVillager(b + V3(-0.1f * std::cos(a), -0.40f, -0.1f * std::sin(a)), std::atan2(-std::cos(a), -std::sin(a)), -1.0f, lookFor(2100 + k));   // facing the fountain
    }
    // flower planters along the entrance path
    for (int k = 0; k < 4; k++)
        for (int s = -1; s <= 1; s += 2)
        {
            const V3 p(s * 6.4f, 0, 17.0f + 6.0f * k);
            g3d::useTexture(texWood); color(rgb(0.70f, 0.50f, 0.32f)); g3d::box(p + V3(0, 0.3f, 0), V3(1.0f, 0.6f, 1.6f)); g3d::useTexture(0);
            color(rgb(0.30f, 0.55f, 0.28f)); g3d::box(p + V3(0, 0.62f, 0), V3(0.9f, 0.06f, 1.5f));
            const Color fl[3] = {rgb(0.95f, 0.30f, 0.45f), rgb(0.98f, 0.85f, 0.25f), rgb(0.70f, 0.45f, 0.95f)};
            for (int j = 0; j < 6; j++) { color(fl[(j + k) % 3]); g3d::sphere(p + V3(((j % 2) - 0.5f) * 0.45f, 0.75f, -0.6f + 0.25f * j), 0.12f); }
        }
    // trees inside the fence
    for (const V3& tp : INNER_TREES) tree(Tree{tp, 1.3f}, false);
    // goods on the food counters
    color(rgb(1.0f, 0.65f, 0.82f)); for (int k = -1; k <= 1; k++) g3d::sphere(CANDY + V3(1.5f, 1.5f, k * 1.1f), 0.3f);
    color(rgb(0.90f, 0.75f, 0.50f)); for (int k = -1; k <= 1; k++) g3d::cone(ICECREAM + V3(1.5f, 1.15f, k * 1.1f), 0.12f, 0.35f);
    color(rgb(0.98f, 0.95f, 0.80f)); g3d::box(POPCORN + V3(1.3f, 1.5f, 0), V3(0.8f, 0.7f, 1.4f));
    // balloon seller
    {
        const Look lk = lookFor(77);
        if (crowd > 0.05f) drawVillager(BALLOONS, 1.57f, 0.0f, lk);
        const Color bc[5] = {rgb(0.95f, 0.25f, 0.30f), rgb(0.30f, 0.55f, 0.95f), rgb(0.98f, 0.82f, 0.25f), rgb(0.45f, 0.85f, 0.45f), rgb(0.85f, 0.45f, 0.90f)};
        for (int k = 0; k < 5; k++) drawBalloon(BALLOONS + V3(0.35f, 1.1f, 0.2f), bc[k], t + k * 1.3f);
    }
    // duck pond trough
    color(rgb(0.30f, 0.55f, 0.85f));
    g3d::cylinder(DUCKPOND, 2.5f, 0.75f);
    color(rgb(0.20f, 0.45f, 0.80f, 1.0f)); g3d::cylinder(DUCKPOND + V3(0, 0.01f, 0), 2.2f, 0.76f);
    color(rgb(0.95f, 0.95f, 0.95f)); g3d::cylinder(DUCKPOND, 0.6f, 1.0f);
    // lamps and string lights
    for (const V3& l : lampPosts) lampPost(l, night);
    if (night)                                                     // soft halos round the lamps: camera-facing billboards
    {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        for (const V3& l : lampPosts) g3d::billboard(l + V3(0, 3.42f, 0), 0.9f, rgb(1.0f, 0.88f, 0.55f, 0.45f), rgb(1.0f, 0.88f, 0.55f, 0.0f));
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    for (int k = 0; k < 8; k++) stringLights(lampPosts[k] + V3(0, 3.5f, 0), lampPosts[(k + 1) % 8] + V3(0, 3.5f, 0), night, (uint32_t)k);
    for (int k = 0; k < 3; k++)
    {
        stringLights(lampPosts[8 + 2 * k] + V3(0, 3.5f, 0), lampPosts[10 + 2 * k] + V3(0, 3.5f, 0), night, 10u + k);
        stringLights(lampPosts[9 + 2 * k] + V3(0, 3.5f, 0), lampPosts[11 + 2 * k] + V3(0, 3.5f, 0), night, 20u + k);
    }
}

// ===========================================================================
// rides
// ===========================================================================
V3 ferrisGondola(float angle, int k)
{
    const float a = angle + gfx::TAU * k / 12.0f - gfx::PI * 0.5f;
    return FERRIS + V3(FERRIS_R * std::cos(a), FERRIS_H + FERRIS_R * std::sin(a), 0.0f);
}

void drawFerris(float angle, bool night, int playerGondola)
{
    const V3 hub = FERRIS + V3(0, FERRIS_H, 0);
    // legs (A-frames) and the platform
    color(rgb(0.88f, 0.88f, 0.92f));
    for (int s = -1; s <= 1; s += 2)
    {
        const V3 top = hub + V3(0, 0, s * 0.9f);
        g3d::beam(top, FERRIS + V3(-4.0f, 0, s * 1.6f), 0.18f);
        g3d::beam(top, FERRIS + V3(4.0f, 0, s * 1.6f), 0.18f);
    }
    g3d::useTexture(texWood);
    color(rgb(0.85f, 0.70f, 0.50f)); g3d::box(FERRIS + V3(0, 0.25f, 1.5f), V3(5.0f, 0.5f, 2.2f));
    g3d::useTexture(0);
    color(rgb(0.75f, 0.75f, 0.80f)); g3d::beam(hub + V3(0, 0, -1.2f), hub + V3(0, 0, 1.2f), 0.35f);
    // the rotating wheel (hierarchy: wheel frame -> rims, spokes, bulbs)
    glPushMatrix();
    glTranslatef(hub.x, hub.y, hub.z);
    glRotatef(angle * 57.2958f, 0, 0, 1);
    for (int s = -1; s <= 1; s += 2)
    {
        glPushMatrix(); glTranslatef(0, 0, s * 0.7f); glRotatef(90, 1, 0, 0);
        color(rgb(0.95f, 0.30f, 0.32f)); g3d::torus(V3(0, 0, 0), FERRIS_R, 0.14f);
        color(rgb(0.95f, 0.85f, 0.35f)); g3d::torus(V3(0, 0, 0), FERRIS_R * 0.55f, 0.08f);
        glPopMatrix();
    }
    color(rgb(0.98f, 0.92f, 0.70f));
    for (int k = 0; k < 12; k++)
    {
        const float a = gfx::TAU * k / 12.0f;
        for (int s = -1; s <= 1; s += 2) g3d::beam(V3(0, 0, s * 0.7f), V3(FERRIS_R * std::cos(a), FERRIS_R * std::sin(a), s * 0.7f), 0.06f);
    }
    if (night) g3d::emissive(rgb(1.0f, 0.85f, 0.4f));
    color(night ? rgb(1.0f, 0.95f, 0.6f) : rgb(0.95f, 0.95f, 0.90f));
    for (int k = 0; k < 36; k++) { const float a = gfx::TAU * k / 36.0f; g3d::sphere(V3((FERRIS_R + 0.2f) * std::cos(a), (FERRIS_R + 0.2f) * std::sin(a), 0.75f), 0.12f); }
    g3d::emissive(rgb(0, 0, 0));
    glPopMatrix();
    // gondolas: carried round by the wheel but NOT rotated -> they hang upright
    const Color gc[4] = {rgb(0.30f, 0.60f, 0.95f), rgb(0.98f, 0.70f, 0.20f), rgb(0.45f, 0.80f, 0.40f), rgb(0.85f, 0.40f, 0.85f)};
    for (int k = 0; k < 12; k++)
    {
        const V3 pin = ferrisGondola(angle, k);
        color(rgb(0.4f, 0.4f, 0.45f)); g3d::beam(pin - V3(0, 0.25f, 0), pin, 0.05f);
        color(gc[k % 4]);
        g3d::box(pin - V3(0, 1.75f, 0), V3(1.4f, 0.12f, 1.2f));                        // floor
        g3d::box(pin - V3(0, 1.50f, 0.58f), V3(1.4f, 0.45f, 0.06f));                   // low walls (open above waist)
        g3d::box(pin - V3(0, 1.50f, -0.58f), V3(1.4f, 0.45f, 0.06f));
        for (int s = -1; s <= 1; s += 2) g3d::box(pin + V3(s * 0.68f, -1.5f, 0), V3(0.06f, 0.45f, 1.2f));
        color(rgb(0.85f, 0.85f, 0.88f));
        for (int s = 0; s < 4; s++) { const V3 c((s % 2 ? 0.65f : -0.65f), 0, (s < 2 ? 0.55f : -0.55f)); g3d::beam(pin + c - V3(0, 1.7f, 0), pin + c - V3(0, 0.25f, 0), 0.03f); }
        color(rgb(0.95f, 0.95f, 0.95f)); g3d::box(pin - V3(0, 0.22f, 0), V3(1.5f, 0.08f, 1.3f));   // roof
        if (k != playerGondola && k % 3 == 1 && cg::hashU(300u + k) < crowdNow) { const Look lk = lookFor(300 + k); drawVillager(pin - V3(0, 2.15f, 0), 0.0f, -1.0f, lk); }   // a rider
    }
}

V3 carouselHorse(float angle, float t, int k)
{
    const float a = angle + gfx::TAU * k / 8.0f;
    const float bob = 0.35f * std::sin(t * 2.2f + k * 1.7f);
    return CAROUSEL + V3(4.4f * std::cos(a), 1.6f + bob, 4.4f * std::sin(a));
}

void drawCarousel(float angle, float t, bool night, int playerHorse)
{
    color(rgb(0.95f, 0.90f, 0.80f)); g3d::cylinder(CAROUSEL, CAROUSEL_R, 0.5f);           // base
    glPushMatrix();
    glTranslatef(CAROUSEL.x, 0, CAROUSEL.z);
    glRotatef(-angle * 57.2958f, 0, 1, 0);
    color(rgb(0.85f, 0.70f, 0.45f)); g3d::cylinder(V3(0, 0.5f, 0), CAROUSEL_R - 0.2f, 0.12f);    // turning floor
    color(rgb(0.95f, 0.80f, 0.30f)); g3d::cylinder(V3(0, 0.5f, 0), 0.9f, 4.4f);               // centre column
    color(rgb(0.90f, 0.30f, 0.35f)); g3d::cylinder(V3(0, 4.9f, 0), CAROUSEL_R + 0.3f, 0.5f);   // canopy rim
    // striped canopy: 16 coloured wedges of a cone
    glBegin(GL_TRIANGLES);
    for (int k = 0; k < 16; k++)
    {
        const float a0 = gfx::TAU * k / 16.0f, a1 = gfx::TAU * (k + 1) / 16.0f;
        const Color c = k % 2 ? rgb(0.98f, 0.95f, 0.90f) : rgb(0.90f, 0.25f, 0.30f);
        color(c);
        const V3 top(0, 7.0f, 0), p0((CAROUSEL_R + 0.4f) * std::cos(a0), 5.4f, (CAROUSEL_R + 0.4f) * std::sin(a0)), p1((CAROUSEL_R + 0.4f) * std::cos(a1), 5.4f, (CAROUSEL_R + 0.4f) * std::sin(a1));
        const V3 n = cg::normalize(cg::cross(p0 - top, p1 - top));
        const V3 nn = n.y < 0 ? n * -1.0f : n;
        glNormal3f(nn.x, nn.y, nn.z);
        glVertex3f(top.x, top.y, top.z);
        if (n.y < 0) { glVertex3f(p0.x, p0.y, p0.z); glVertex3f(p1.x, p1.y, p1.z); }
        else         { glVertex3f(p1.x, p1.y, p1.z); glVertex3f(p0.x, p0.y, p0.z); }
    }
    glEnd();
    color(rgb(0.98f, 0.82f, 0.25f)); g3d::sphere(V3(0, 7.1f, 0), 0.35f);
    if (night) g3d::emissive(rgb(1.0f, 0.8f, 0.4f));
    color(night ? rgb(1.0f, 0.95f, 0.6f) : rgb(0.95f, 0.95f, 0.9f));
    for (int k = 0; k < 24; k++) { const float a = gfx::TAU * k / 24.0f; g3d::sphere(V3((CAROUSEL_R + 0.32f) * std::cos(a), 4.9f, (CAROUSEL_R + 0.32f) * std::sin(a)), 0.1f); }
    g3d::emissive(rgb(0, 0, 0));
    glPopMatrix();
    // horses on golden poles, bobbing up and down
    const Color hc[4] = {rgb(0.98f, 0.98f, 0.96f), rgb(0.55f, 0.35f, 0.20f), rgb(0.25f, 0.25f, 0.28f), rgb(0.95f, 0.80f, 0.55f)};
    for (int k = 0; k < 8; k++)
    {
        const V3 p = carouselHorse(angle, t, k);
        const float a = angle + gfx::TAU * k / 8.0f;
        color(rgb(0.95f, 0.80f, 0.30f)); g3d::beam(V3(p.x, 0.6f, p.z), V3(p.x, 4.9f, p.z), 0.05f);
        glPushMatrix();
        glTranslatef(p.x, p.y, p.z);
        glRotatef(-a * 57.2958f, 0, 1, 0);                                  // nose points along the motion (tangent)
        horse(hc[k % 4], k % 2 ? rgb(0.85f, 0.20f, 0.25f) : rgb(0.25f, 0.40f, 0.85f));
        glPopMatrix();
        if (k != playerHorse && k % 3 == 0 && cg::hashU(500u + k) < crowdNow) { const Look lk = lookFor(500 + k); drawVillager(p + V3(0, -0.35f, 0), -a, -1.0f, lk); }
    }
}

V3 helterSlide(float u, V3* tangent)
{
    const float turns = 3.0f, a = u * turns * gfx::TAU, y = (HELTER_H - 1.2f) * (1.0f - u) + 0.5f;
    const float r = 3.25f;
    if (tangent) *tangent = cg::normalize(V3(-r * std::sin(a) * turns * gfx::TAU, -(HELTER_H - 1.2f), r * std::cos(a) * turns * gfx::TAU));
    return HELTER + V3(r * std::cos(a), y + 0.25f, r * std::sin(a));
}

void drawHelter(bool night)
{
    glPushMatrix();
    glTranslatef(HELTER.x, 0, HELTER.z);
    for (int i = 0; i < 8; i++)
    {
        color(i % 2 ? rgb(0.98f, 0.96f, 0.90f) : rgb(0.88f, 0.22f, 0.25f));
        g3d::cylinder(V3(0, i * HELTER_H / 8.0f, 0), 2.2f, HELTER_H / 8.0f);
    }
    color(rgb(0.25f, 0.42f, 0.85f)); g3d::cone(V3(0, HELTER_H, 0), 2.6f, 2.6f);
    color(rgb(0.45f, 0.30f, 0.20f)); g3d::box(V3(-2.2f, 1.0f, 0), V3(0.1f, 2.0f, 1.1f));          // door
    color(rgb(0.98f, 0.82f, 0.25f)); slide.draw();
    color(rgb(0.85f, 0.60f, 0.30f)); g3d::box(V3(3.4f, 0.12f, 1.6f), V3(2.2f, 0.24f, 2.0f));      // landing mat
    color(rgb(0.95f, 0.30f, 0.30f)); g3d::beam(V3(0, HELTER_H + 2.5f, 0), V3(0, HELTER_H + 4.0f, 0), 0.05f);
    g3d::box(V3(0.45f, HELTER_H + 3.7f, 0), V3(0.8f, 0.5f, 0.04f));                              // flag
    if (night)
    {
        g3d::emissive(rgb(1.0f, 0.8f, 0.4f));
        for (int k = 0; k < 16; k++) { const float a = gfx::TAU * k / 16.0f; color(rgb(1, 0.95f, 0.6f)); g3d::sphere(V3(2.65f * std::cos(a), HELTER_H + 0.1f, 2.65f * std::sin(a)), 0.1f); }
        g3d::emissive(rgb(0, 0, 0));
    }
    glPopMatrix();
}

V3 chairPos(float phi, float theta, int k)
{
    const float a = phi + gfx::TAU * k / 12.0f;
    const float r = CHAIRS_ARM + CHAINS * std::sin(theta);
    return CHAIRS + V3(r * std::cos(a), CHAIRS_TOP - CHAINS * std::cos(theta) - 0.6f, r * std::sin(a));
}

void drawChairSwing(float phi, float theta, int playerChair)
{
    color(rgb(0.30f, 0.55f, 0.85f)); g3d::cylinder(CHAIRS, 0.7f, CHAIRS_TOP + 0.6f);
    color(rgb(0.95f, 0.95f, 0.92f)); g3d::cylinder(CHAIRS, 9.4f, 0.08f);                        // ride area floor
    glPushMatrix();
    glTranslatef(CHAIRS.x, CHAIRS_TOP, CHAIRS.z);
    glRotatef(-phi * 57.2958f, 0, 1, 0);
    color(rgb(0.98f, 0.82f, 0.25f)); g3d::cylinder(V3(0, 0, 0), CHAIRS_ARM + 0.4f, 0.5f);       // spinning top
    color(rgb(0.90f, 0.25f, 0.30f)); g3d::cone(V3(0, 0.5f, 0), CHAIRS_ARM + 0.6f, 1.8f);
    glPopMatrix();
    for (int k = 0; k < 12; k++)
    {
        const float a = phi + gfx::TAU * k / 12.0f;
        const V3 top = CHAIRS + V3(CHAIRS_ARM * std::cos(a), CHAIRS_TOP, CHAIRS_ARM * std::sin(a));
        const V3 seat = chairPos(phi, theta, k);
        color(rgb(0.70f, 0.70f, 0.72f)); g3d::beam(seat + V3(0, 0.55f, 0), top, 0.03f);
        glPushMatrix();
        glTranslatef(seat.x, seat.y, seat.z);
        glRotatef(-a * 57.2958f, 0, 1, 0);
        glRotatef(theta * 57.2958f, 0, 0, 1);                               // the chair tilts out with its chain
        color(k % 2 ? rgb(0.30f, 0.60f, 0.95f) : rgb(0.98f, 0.55f, 0.20f));
        g3d::box(V3(0, 0, 0), V3(0.6f, 0.1f, 0.6f));
        g3d::box(V3(0.28f, 0.3f, 0), V3(0.06f, 0.55f, 0.6f));
        glPopMatrix();
        if (k != playerChair && k % 4 == 2 && cg::hashU(700u + k) < crowdNow) { const Look lk = lookFor(700 + k); drawVillager(seat + V3(0, -0.55f, 0), -a, -1.0f, lk); }
    }
}

// ===========================================================================
// circus
// ===========================================================================
void drawCircusOutside(bool night)
{
    glPushAttrib(GL_ENABLE_BIT);
    glDisable(GL_CULL_FACE);                                                // walls seen from both sides
    const int P = 24;
    glBegin(GL_QUADS);
    for (int k = 0; k < P; k++)
    {
        const float a0 = gfx::TAU * k / P, a1 = gfx::TAU * (k + 1) / P, am = 0.5f * (a0 + a1);
        const Color c = k % 2 ? rgb(0.98f, 0.96f, 0.92f) : rgb(0.88f, 0.18f, 0.22f);
        glColor4f(c.r, c.g, c.b, 1.0f);
        glNormal3f(std::cos(am), 0, std::sin(am));
        glVertex3f(CIRCUS.x + CIRCUS_R * std::cos(a0), 0, CIRCUS.z + CIRCUS_R * std::sin(a0));
        glVertex3f(CIRCUS.x + CIRCUS_R * std::cos(a1), 0, CIRCUS.z + CIRCUS_R * std::sin(a1));
        glVertex3f(CIRCUS.x + CIRCUS_R * std::cos(a1), 5.0f, CIRCUS.z + CIRCUS_R * std::sin(a1));
        glVertex3f(CIRCUS.x + CIRCUS_R * std::cos(a0), 5.0f, CIRCUS.z + CIRCUS_R * std::sin(a0));
    }
    glEnd();
    glBegin(GL_TRIANGLES);
    for (int k = 0; k < P; k++)
    {
        const float a0 = gfx::TAU * k / P, a1 = gfx::TAU * (k + 1) / P, am = 0.5f * (a0 + a1);
        const Color c = k % 2 ? rgb(0.88f, 0.18f, 0.22f) : rgb(0.98f, 0.96f, 0.92f);
        glColor4f(c.r, c.g, c.b, 1.0f);
        glNormal3f(0.5f * std::cos(am), 0.85f, 0.5f * std::sin(am));
        glVertex3f(CIRCUS.x, 12.0f, CIRCUS.z);
        glVertex3f(CIRCUS.x + (CIRCUS_R + 0.6f) * std::cos(a0), 5.0f, CIRCUS.z + (CIRCUS_R + 0.6f) * std::sin(a0));
        glVertex3f(CIRCUS.x + (CIRCUS_R + 0.6f) * std::cos(a1), 5.0f, CIRCUS.z + (CIRCUS_R + 0.6f) * std::sin(a1));
    }
    glEnd();
    glPopAttrib();
    // entrance flaps facing the fountain (+z), pole and flag
    color(rgb(0.15f, 0.12f, 0.20f)); g3d::box(CIRCUS + V3(0, 1.6f, CIRCUS_R + 0.02f), V3(2.6f, 3.2f, 0.1f));
    color(rgb(0.98f, 0.82f, 0.25f)); g3d::box(CIRCUS + V3(0, 3.5f, CIRCUS_R + 0.08f), V3(4.4f, 0.7f, 0.1f));
    color(rgb(0.6f, 0.6f, 0.65f)); g3d::beam(CIRCUS + V3(0, 12, 0), CIRCUS + V3(0, 14.5f, 0), 0.08f);
    color(rgb(0.25f, 0.45f, 0.95f)); g3d::box(CIRCUS + V3(0.6f, 14.1f, 0), V3(1.2f, 0.7f, 0.05f));
    if (night) { stringLights(CIRCUS + V3(-CIRCUS_R, 5.0f, 0), CIRCUS + V3(0, 12.0f, 0), true, 3u); stringLights(CIRCUS + V3(CIRCUS_R, 5.0f, 0), CIRCUS + V3(0, 12.0f, 0), true, 5u); }
}

void drawCircusInside(float t, bool showOn)
{
    // seen from a seat inside: dark canvas, sawdust ring, stands, performers in spotlights
    glPushAttrib(GL_ENABLE_BIT);
    glDisable(GL_CULL_FACE);
    drawCircusOutside(false);
    glPopAttrib();
    color(rgb(0.55f, 0.15f, 0.18f)); g3d::cylinder(CIRCUS + V3(0, 0, 0), 4.6f, 0.45f);        // ring wall
    color(rgb(0.85f, 0.72f, 0.50f)); g3d::cylinder(CIRCUS + V3(0, 0.02f, 0), 4.3f, 0.45f);    // sawdust
    // stands (three steps along the back arc) with an audience
    for (int row = 0; row < 3; row++)
        for (int k = 0; k < 14; k++)
        {
            const float a = gfx::PI * 0.15f + gfx::PI * 0.7f * k / 13.0f;   // the arc facing the ring from +z side
            const float r = 6.0f + 1.0f * row;
            const V3 p = CIRCUS + V3(r * std::cos(a), 0.4f + 0.55f * row, r * std::sin(a));
            color(rgb(0.30f, 0.20f, 0.40f)); g3d::box(p, V3(1.2f, 0.4f, 0.9f));
            if ((k + row) % 3 != 0 && cg::hashU(900u + row * 20 + k) < std::max(0.3f, crowdNow)) { const Look lk = lookFor(900 + row * 20 + k); drawVillager(p + V3(0, -0.4f, 0), a + gfx::PI * 0.5f, -1.0f, lk); }
        }
    // trapeze rig
    color(rgb(0.7f, 0.7f, 0.75f));
    g3d::beam(CIRCUS + V3(-4, 0, -2.5f), CIRCUS + V3(-4, 10, -2.5f), 0.08f);
    g3d::beam(CIRCUS + V3(4, 0, -2.5f), CIRCUS + V3(4, 10, -2.5f), 0.08f);
    g3d::beam(CIRCUS + V3(-4, 10, -2.5f), CIRCUS + V3(4, 10, -2.5f), 0.08f);
    if (!showOn) return;

    // 1) trapeze artist: a pendulum, theta(t) = A sin(w t)
    const float th = 0.75f * std::sin(t * 1.6f);
    const V3 pivot = CIRCUS + V3(0, 10.0f, -2.5f);
    const V3 bar = pivot + V3(4.0f * std::sin(th), -4.0f * std::cos(th), 0);
    color(rgb(0.6f, 0.6f, 0.6f)); g3d::beam(pivot + V3(-0.5f, 0, 0), bar + V3(-0.5f, 0, 0), 0.02f); g3d::beam(pivot + V3(0.5f, 0, 0), bar + V3(0.5f, 0, 0), 0.02f);
    g3d::beam(bar + V3(-0.5f, 0, 0), bar + V3(0.5f, 0, 0), 0.04f);
    glPushMatrix();
    glTranslatef(bar.x, bar.y, bar.z);
    glRotatef(th * 57.2958f + 180.0f, 0, 0, 1);                                // hangs from the bar by the hands
    color(rgb(0.95f, 0.30f, 0.65f)); g3d::box(V3(0, 0.85f, 0), V3(0.35f, 0.7f, 0.25f));
    color(rgb(0.96f, 0.80f, 0.66f)); g3d::sphere(V3(0, 1.38f, 0), 0.17f);
    color(rgb(0.95f, 0.30f, 0.65f)); g3d::beam(V3(-0.12f, 1.2f, 0), V3(-0.25f, 1.9f, 0), 0.05f); g3d::beam(V3(0.12f, 1.2f, 0), V3(0.25f, 1.9f, 0), 0.05f);
    glPopMatrix();
    // 2) juggler: three balls on parabolic arcs between the hands
    const V3 jug = CIRCUS + V3(-1.6f, 0.45f, 1.0f);
    { Look j = lookFor(4); j.outfit = Outfit::SalwarMan; j.main = rgb(0.20f, 0.65f, 0.35f); drawVillager(jug, gfx::PI * 0.5f, 0.0f, j); }
    const Color bc[3] = {rgb(1, 0.3f, 0.3f), rgb(1, 0.85f, 0.3f), rgb(0.3f, 0.6f, 1)};
    for (int k = 0; k < 3; k++)
    {
        const float ph = std::fmod(t * 0.9f + k / 3.0f, 1.0f);             // 0..1 along one throw
        const float side = (std::fmod(std::floor(t * 0.9f + k / 3.0f), 2.0f) < 1.0f) ? 1.0f : -1.0f;
        const float x = side * (0.35f - 0.7f * ph);
        const float y = 1.15f + 1.6f * 4.0f * ph * (1.0f - ph);             // parabola
        color(bc[k]); g3d::sphere(jug + V3(0.2f, y, x), 0.09f);
    }
    // 3) clown on a unicycle riding round the ring
    const float ca = t * 0.7f;
    const V3 cp = CIRCUS + V3(3.0f * std::cos(ca), 0.45f, 3.0f * std::sin(ca));
    glPushMatrix();
    glTranslatef(cp.x, cp.y, cp.z);
    glRotatef(-ca * 57.2958f, 0, 1, 0);
    glPushMatrix(); glTranslatef(0, 0.35f, 0); glRotatef(-t * 300.0f, 1, 0, 0); glRotatef(90, 0, 0, 1);
    color(rgb(0.2f, 0.2f, 0.2f)); g3d::torus(V3(0, 0, 0), 0.32f, 0.05f);   // the wheel spins
    glPopMatrix();
    color(rgb(0.6f, 0.6f, 0.6f)); g3d::beam(V3(0, 0.35f, 0), V3(0, 0.9f, 0), 0.03f);
    color(rgb(0.30f, 0.40f, 0.95f)); g3d::box(V3(0, 1.25f, 0), V3(0.45f, 0.6f, 0.3f));
    color(rgb(0.96f, 0.82f, 0.70f)); g3d::sphere(V3(0, 1.75f, 0), 0.2f);
    color(rgb(1.0f, 0.15f, 0.15f)); g3d::sphere(V3(0, 1.75f, 0.2f), 0.07f);           // red nose
    color(rgb(1.0f, 0.55f, 0.10f)); g3d::sphere(V3(0, 1.92f, 0), 0.17f);              // orange wig
    glPopMatrix();
}

// ===========================================================================
void drawMirrorHall(bool night)
{
    const float mx = MIRRORS.x, mz = MIRRORS.z, H = 4.0f;
    const Color wall = rgb(0.55f, 0.35f, 0.75f);
    color(wall);
    g3d::box(V3(mx, H * 0.5f, mz - MIRRORS_HD), V3(2 * MIRRORS_HW, H, 0.4f));
    g3d::box(V3(mx, H * 0.5f, mz + MIRRORS_HD), V3(2 * MIRRORS_HW, H, 0.4f));
    g3d::box(V3(mx + MIRRORS_HW, H * 0.5f, mz), V3(0.4f, H, 2 * MIRRORS_HD));
    g3d::box(V3(mx - MIRRORS_HW, H * 0.5f, mz - 0.5f * (MIRRORS_HD + 1.2f)), V3(0.4f, H, MIRRORS_HD - 1.2f));
    g3d::box(V3(mx - MIRRORS_HW, H * 0.5f, mz + 0.5f * (MIRRORS_HD + 1.2f)), V3(0.4f, H, MIRRORS_HD - 1.2f));
    g3d::box(V3(mx - MIRRORS_HW, H - 0.4f, mz), V3(0.4f, 0.8f, 2.4f));                       // lintel over the door
    color(rgb(0.85f, 0.80f, 0.95f)); g3d::box(V3(mx, H + 0.1f, mz), V3(2 * MIRRORS_HW + 0.4f, 0.2f, 2 * MIRRORS_HD + 0.4f));   // flat roof
    color(rgb(0.98f, 0.82f, 0.25f)); g3d::box(V3(mx - MIRRORS_HW - 0.25f, H + 0.8f, mz), V3(0.15f, 1.2f, 6.0f));            // sign
    color(rgb(0.70f, 0.85f, 1.0f)); for (int k = -2; k <= 2; k++) g3d::sphere(V3(mx - MIRRORS_HW - 0.35f, H + 0.8f, mz + k * 1.1f), 0.28f);
    color(rgb(0.30f, 0.28f, 0.32f)); g3d::box(V3(mx, 0.02f, mz), V3(2 * MIRRORS_HW - 0.4f, 0.04f, 2 * MIRRORS_HD - 0.4f));   // inner floor
    if (night) stringLights(V3(mx - MIRRORS_HW - 0.3f, H, mz - 3.0f), V3(mx - MIRRORS_HW - 0.3f, H, mz + 3.0f), true, 7u);
}

// ===========================================================================
// fountain: tiered basins (surfaces of revolution) + a particle system of water drops
// ===========================================================================
void drawFountain(float t)
{
    const V3 F = FOUNTAIN;
    color(rgb(0.80f, 0.78f, 0.74f)); g3d::cylinder(F, 5.2f, 0.6f);                            // outer basin wall
    color(rgb(0.70f, 0.68f, 0.64f)); g3d::torus(F + V3(0, 0.62f, 0), 5.05f, 0.18f);         // rim
    // water surface with ripples spreading from the centre (normals follow the waves)
    glColor4f(0.30f, 0.58f, 0.85f, 0.85f);
    g3d::material(0.9f, 80.0f);
    for (int ring = 0; ring < 10; ring++)
    {
        const float r0 = 4.95f * ring / 10.0f, r1 = 4.95f * (ring + 1) / 10.0f;
        glBegin(GL_TRIANGLE_STRIP);
        for (int k = 0; k <= 32; k++)
        {
            const float a = gfx::TAU * k / 32.0f;
            for (int j = 0; j <= 1; j++)                                  // counter-clockwise from above
            {
                const float r = j ? r1 : r0;
                const float slope = 0.06f * std::cos(r * 3.0f - t * 4.0f);
                const V3 n = cg::normalize(V3(-slope * std::cos(a), 1.0f, -slope * std::sin(a)));
                glNormal3f(n.x, n.y, n.z);
                glVertex3f(F.x + r * std::cos(a), 0.62f + 0.02f * std::sin(r * 3.0f - t * 4.0f), F.z + r * std::sin(a));
            }
        }
        glEnd();
    }
    g3d::material(0.25f, 24.0f);
    color(rgb(0.85f, 0.83f, 0.78f));
    g3d::cylinder(F, 0.6f, 2.8f);                                                              // column
    glPushMatrix(); glTranslatef(F.x, 2.75f, F.z); glRotatef(180, 1, 0, 0);                    // middle bowl: an upside-down cone
    g3d::cone(V3(0, 0, 0), 2.2f, 0.7f);
    glPopMatrix();
    g3d::cylinder(F + V3(0, 2.4f, 0), 2.2f, 0.35f);
    glColor4f(0.30f, 0.58f, 0.85f, 0.9f); g3d::cylinder(F + V3(0, 2.42f, 0), 2.0f, 0.36f);
    color(rgb(0.85f, 0.83f, 0.78f)); g3d::cylinder(F + V3(0, 2.75f, 0), 0.35f, 1.4f);
    g3d::cylinder(F + V3(0, 4.1f, 0), 1.0f, 0.25f);
    glColor4f(0.30f, 0.58f, 0.85f, 0.9f); g3d::cylinder(F + V3(0, 4.12f, 0), 0.85f, 0.26f);
    color(rgb(0.98f, 0.82f, 0.25f)); g3d::sphere(F + V3(0, 4.55f, 0), 0.22f);

    // the drops: short streaks along their velocity (motion blur), blended
    glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_LIGHTING);
    glDepthMask(GL_FALSE);
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    for (const Drop& d : drops)
    {
        const float a = std::min(1.0f, d.life * 2.0f) * 0.75f;
        glColor4f(0.80f, 0.92f, 1.0f, a);
        glVertex3f(d.p.x, d.p.y, d.p.z);
        glColor4f(0.80f, 0.92f, 1.0f, 0.0f);
        glVertex3f(d.p.x - d.v.x * 0.05f, d.p.y - d.v.y * 0.05f, d.p.z - d.v.z * 0.05f);
    }
    glEnd();
    glPopAttrib();
}

void updateFountain(float dt)
{
    // emit: a tall centre jet + 8 arcs from the middle bowl into the big basin
    static float acc = 0;
    static uint32_t seed = 1;
    acc += dt * 900.0f;
    while (acc > 1.0f)
    {
        acc -= 1.0f;
        seed++;
        const float j1 = cg::hashU(seed * 3u) - 0.5f, j2 = cg::hashU(seed * 3u + 1u) - 0.5f;
        Drop d;
        if (seed % 3 == 0) { d.p = FOUNTAIN + V3(0, 4.7f, 0); d.v = V3(j1 * 0.9f, 6.2f + j2, j2 * 0.9f); }
        else
        {
            const float a = gfx::TAU * (seed % 8) / 8.0f + j1 * 0.1f;
            d.p = FOUNTAIN + V3(2.0f * std::cos(a), 2.8f, 2.0f * std::sin(a));
            d.v = V3(2.1f * std::cos(a), 2.4f + j2 * 0.6f, 2.1f * std::sin(a));
        }
        d.life = 2.5f;
        drops.push_back(d);
    }
    // integrate (explicit Euler with gravity); a drop dies when it reaches a water surface
    for (Drop& d : drops)
    {
        d.v.y -= 9.81f * dt;
        d.p += d.v * dt;
        d.life -= dt;
        const float r = std::sqrt((d.p.x - FOUNTAIN.x) * (d.p.x - FOUNTAIN.x) + (d.p.z - FOUNTAIN.z) * (d.p.z - FOUNTAIN.z));
        if (d.v.y < 0 && ((r < 2.0f && d.p.y < 2.78f && d.p.y > 2.3f) || d.p.y < 0.62f)) d.life = 0;
    }
    drops.erase(std::remove_if(drops.begin(), drops.end(), [](const Drop& d) { return d.life <= 0; }), drops.end());
}

// ===========================================================================
// characters (hierarchical: body -> legs, arms, head)
// ===========================================================================
// ---------------------------------------------------------------------------
// The villagers: a Muslim community from many backgrounds, rounded cartoon style.
// Body parts are surfaces of revolution (cached lathe meshes) placed through a transform
// hierarchy: body -> legs, arms (swinging in opposite phase), head -> face, headwear.
// ---------------------------------------------------------------------------
namespace
{
g3d::Mesh mTorso, mRobeAnkle, mRobeKnee, mSkirt, mDrape, mLimb, mGown, mBackDrape;
bool charBuilt = false;

void buildCharacterMeshes()
{
    if (charBuilt) return;
    charBuilt = true;
    using P = cg::V2;
    // profiles (radius, height) from the bottom up, for a 1.7 m adult
    mTorso     = g3d::meshLathe({P(0.15f, 0.86f), P(0.16f, 1.02f), P(0.185f, 1.28f), P(0.165f, 1.40f), P(0.07f, 1.47f)}, 16, true, true);
    mRobeAnkle = g3d::meshLathe({P(0.23f, 0.10f), P(0.20f, 0.45f), P(0.165f, 0.90f), P(0.17f, 1.08f), P(0.185f, 1.28f), P(0.165f, 1.40f), P(0.07f, 1.47f)}, 18, true, true);
    mRobeKnee  = g3d::meshLathe({P(0.22f, 0.50f), P(0.18f, 0.80f), P(0.165f, 0.95f), P(0.17f, 1.08f), P(0.185f, 1.28f), P(0.165f, 1.40f), P(0.07f, 1.47f)}, 18, true, true);
    mSkirt     = g3d::meshLathe({P(0.22f, 0.10f), P(0.19f, 0.50f), P(0.155f, 0.85f), P(0.14f, 0.95f)}, 18, true, true);
    mDrape     = g3d::meshLathe({P(0.21f, 1.36f), P(0.17f, 1.46f), P(0.12f, 1.55f)}, 18, false, false);   // scarf over the shoulders
    mLimb      = g3d::meshLathe({P(0.0f, -0.5f), P(0.05f, -0.48f), P(0.055f, -0.25f), P(0.05f, -0.02f), P(0.0f, 0.0f)}, 10, false, false);   // a capsule, 0.5 long, hanging down
    // the player's gown: a floor-length A-line skirt flaring gently to a hem that rests ON the ground
    // (so she stands, never floats), a fitted waist and bodice
    mGown      = g3d::meshLathe({P(0.345f, 0.0f), P(0.340f, 0.03f), P(0.315f, 0.20f), P(0.275f, 0.45f), P(0.228f, 0.68f), P(0.192f, 0.86f),
                                 P(0.152f, 1.01f), P(0.160f, 1.12f), P(0.180f, 1.27f), P(0.165f, 1.40f), P(0.07f, 1.47f)}, 28, true, true);
    mBackDrape = g3d::meshLathe({P(0.215f, 1.10f), P(0.225f, 1.30f), P(0.20f, 1.42f), P(0.15f, 1.52f), P(0.11f, 1.58f)}, 24, false, false);   // the hijab falling over the shoulders and back
    for (g3d::Mesh* m : {&mTorso, &mRobeAnkle, &mRobeKnee, &mSkirt, &mDrape, &mLimb, &mGown, &mBackDrape}) m->compile();
}

void limb(float len, float r)                  // capsule hanging down from the current origin
{
    glPushMatrix(); glScalef(r / 0.055f, len / 0.5f, r / 0.055f); mLimb.draw(); glPopMatrix();
}
void ellipsoid(const V3& c, float rx, float ry, float rz)
{
    glPushMatrix(); glTranslatef(c.x, c.y, c.z); glScalef(rx, ry, rz); g3d::sphere(V3(0, 0, 0), 1.0f); glPopMatrix();
}
}   // namespace

Look lookForOutfit(Outfit o, int seed)
{
    const uint32_t s = (uint32_t)seed * 2654435761u + 17u;
    auto pick = [&](int salt, int n) { return (int)(cg::hashU(s + (uint32_t)salt * 7919u) * n) % n; };
    const Color skins[6] = {rgb(0.98f, 0.86f, 0.74f), rgb(0.92f, 0.74f, 0.58f), rgb(0.80f, 0.60f, 0.44f), rgb(0.68f, 0.48f, 0.33f), rgb(0.52f, 0.36f, 0.24f), rgb(0.38f, 0.26f, 0.18f)};
    const Color hairs[4] = {rgb(0.10f, 0.08f, 0.07f), rgb(0.30f, 0.20f, 0.12f), rgb(0.50f, 0.34f, 0.18f), rgb(0.55f, 0.55f, 0.58f)};
    const Color bright[10] = {rgb(0.85f, 0.25f, 0.35f), rgb(0.25f, 0.55f, 0.85f), rgb(0.95f, 0.70f, 0.20f), rgb(0.30f, 0.65f, 0.45f), rgb(0.60f, 0.35f, 0.75f),
                              rgb(0.95f, 0.50f, 0.25f), rgb(0.20f, 0.60f, 0.65f), rgb(0.90f, 0.45f, 0.65f), rgb(0.45f, 0.30f, 0.60f), rgb(0.75f, 0.20f, 0.25f)};
    const Color soft[6] = {rgb(0.96f, 0.95f, 0.92f), rgb(0.85f, 0.90f, 0.95f), rgb(0.92f, 0.88f, 0.78f), rgb(0.80f, 0.86f, 0.80f), rgb(0.90f, 0.85f, 0.90f), rgb(0.75f, 0.80f, 0.90f)};
    // Bangladesh: saris in strong colours with a contrasting border; lungis in checks
    const Color sari[8] = {rgb(0.80f, 0.10f, 0.18f), rgb(0.05f, 0.50f, 0.30f), rgb(0.95f, 0.45f, 0.10f), rgb(0.80f, 0.15f, 0.55f),
                           rgb(0.15f, 0.30f, 0.70f), rgb(0.95f, 0.75f, 0.10f), rgb(0.55f, 0.10f, 0.30f), rgb(0.00f, 0.45f, 0.45f)};
    const Color sariBorder[4] = {rgb(0.98f, 0.80f, 0.25f), rgb(0.05f, 0.45f, 0.25f), rgb(0.85f, 0.10f, 0.15f), rgb(0.98f, 0.95f, 0.85f)};
    const Color lungi[5] = {rgb(0.15f, 0.30f, 0.65f), rgb(0.10f, 0.45f, 0.30f), rgb(0.55f, 0.12f, 0.18f), rgb(0.30f, 0.30f, 0.35f), rgb(0.40f, 0.25f, 0.55f)};
    // Pakistan: matching shalwar kameez in muted tones + a dark waistcoat; women's kameez in deep colours
    const Color kameezMan[5] = {rgb(0.90f, 0.86f, 0.75f), rgb(0.97f, 0.97f, 0.95f), rgb(0.55f, 0.58f, 0.45f), rgb(0.62f, 0.65f, 0.70f), rgb(0.72f, 0.80f, 0.88f)};
    const Color vest[4] = {rgb(0.12f, 0.12f, 0.14f), rgb(0.30f, 0.20f, 0.14f), rgb(0.15f, 0.18f, 0.30f), rgb(0.28f, 0.28f, 0.30f)};
    const Color kameezW[6] = {rgb(0.05f, 0.45f, 0.35f), rgb(0.55f, 0.10f, 0.20f), rgb(0.85f, 0.65f, 0.15f), rgb(0.10f, 0.45f, 0.55f), rgb(0.85f, 0.35f, 0.55f), rgb(0.35f, 0.20f, 0.50f)};
    const Color dupatta[5] = {rgb(0.98f, 0.85f, 0.30f), rgb(0.95f, 0.55f, 0.65f), rgb(0.98f, 0.96f, 0.90f), rgb(0.40f, 0.75f, 0.70f), rgb(0.95f, 0.55f, 0.20f)};
    Look lk;
    lk.outfit = o;
    lk.skin = skins[pick(2, 6)];
    lk.hair = hairs[pick(3, 4)];
    lk.main = bright[pick(4, 10)];
    lk.second = soft[pick(5, 6)];
    lk.scarf = bright[pick(6, 10)];
    lk.trim = gfx::shade(lk.second, 0.6f);
    lk.beard = pick(7, 3) != 0;
    lk.veil = pick(8, 4) == 0;
    lk.cap = pick(9, 2) == 0;
    lk.h = 1.62f + 0.22f * cg::hashU(s + 99u);
    switch (lk.outfit)
    {
    case Outfit::Thobe:      lk.main = rgb(0.97f, 0.97f, 0.95f); lk.scarf = pick(10, 2) ? rgb(0.97f, 0.97f, 0.97f) : rgb(0.85f, 0.25f, 0.25f); break;
    case Outfit::Dishdasha:  lk.main = pick(10, 3) ? rgb(0.97f, 0.97f, 0.95f) : soft[pick(11, 6)]; break;
    case Outfit::Abaya:      lk.main = rgb(0.10f, 0.10f, 0.12f); lk.scarf = pick(10, 2) ? rgb(0.10f, 0.10f, 0.12f) : bright[pick(12, 10)]; break;
    case Outfit::PanjabiLungi:                                                   // Bangladeshi man
        lk.main = soft[pick(11, 6)]; lk.second = lungi[pick(12, 5)];
        lk.trim = pick(13, 2) ? rgb(0.95f, 0.92f, 0.85f) : rgb(0.85f, 0.15f, 0.15f);   // the lungi's check lines
        lk.gamchha = pick(14, 3) != 0; lk.flag = pick(15, 5) == 0;
        break;
    case Outfit::Sari:                                                           // Bangladeshi woman
        lk.main = sari[pick(11, 8)]; lk.trim = sariBorder[pick(12, 4)];
        if (lk.trim.g > 0.4f && lk.main.g > 0.4f && lk.trim.r < 0.2f) lk.trim = sariBorder[0];   // keep the border visible
        lk.second = gfx::shade(lk.main, 0.75f);                                     // the blouse
        lk.scarf = lk.main;                                                    // the anchal (end of the sari) covers the head
        lk.flag = pick(15, 6) == 0;
        break;
    case Outfit::SalwarMan:                                                      // Pakistani man
        lk.main = kameezMan[pick(11, 5)]; lk.second = lk.main; lk.trim = vest[pick(12, 4)];
        lk.hat = pick(13, 2); lk.scarf = bright[pick(14, 10)];                 // the Sindhi cap's colours
        lk.beard = pick(7, 4) != 0;
        break;
    case Outfit::SalwarWoman:                                                    // Pakistani woman
        lk.main = kameezW[pick(11, 6)]; lk.scarf = dupatta[pick(12, 5)];
        lk.second = pick(13, 2) ? rgb(0.97f, 0.95f, 0.90f) : gfx::shade(lk.main, 0.85f);
        lk.trim = rgb(0.95f, 0.78f, 0.30f);                                    // gold embroidery
        break;
    case Outfit::PalestinianMan:                                                 // Palestinian man: keffiyeh
        lk.hat = pick(13, 2);
        lk.main = lk.hat == 0 ? rgb(0.88f, 0.86f, 0.80f) : (pick(14, 2) ? rgb(0.25f, 0.30f, 0.35f) : rgb(0.45f, 0.35f, 0.25f));   // long robe, or a jacket
        lk.second = lk.hat == 0 ? (pick(14, 2) ? rgb(0.30f, 0.22f, 0.15f) : rgb(0.18f, 0.20f, 0.28f)) : rgb(0.22f, 0.24f, 0.30f);   // jacket over the robe / trousers
        lk.scarf = rgb(0.97f, 0.97f, 0.95f); lk.trim = rgb(0.08f, 0.08f, 0.08f);   // the black-and-white keffiyeh
        break;
    case Outfit::PalestinianWoman:                                               // Palestinian woman: embroidered thobe
        lk.main = pick(13, 3) ? rgb(0.10f, 0.10f, 0.12f) : rgb(0.20f, 0.18f, 0.35f);   // black (or indigo) dress
        lk.trim = pick(14, 3) ? rgb(0.80f, 0.08f, 0.12f) : rgb(0.65f, 0.10f, 0.35f);   // red tatreez cross-stitch
        lk.scarf = pick(15, 2) ? rgb(0.97f, 0.96f, 0.92f) : rgb(0.12f, 0.12f, 0.14f);  // white or black scarf
        lk.second = rgb(0.95f, 0.70f, 0.20f);                                  // gold / orange accent stitches
        break;

    case Outfit::KidBoy: case Outfit::KidGirl:
        lk.h = 1.05f + 0.25f * cg::hashU(s + 7u); lk.beard = false;
        lk.flag = pick(15, 2) == 0;                                            // children love waving the flag at the fair
        break;
    
    default: break;
    }
    if (!isMan(lk)) lk.beard = false;
    return lk;
}

Look lookFor(int seed)
{
    // who comes to the fair (out of 100): mostly Bangladeshi villagers, then Pakistani families,
    // Arab, Omani and Western Muslims, and plenty of children
    static const Outfit OUT[] = {Outfit::PanjabiLungi, Outfit::Sari, Outfit::SalwarMan, Outfit::SalwarWoman, Outfit::Thobe, Outfit::Abaya,
                                 Outfit::Dishdasha, Outfit::WesternMan, Outfit::WesternWoman, Outfit::PalestinianMan, Outfit::PalestinianWoman,
                                 Outfit::KidBoy, Outfit::KidGirl};
    static const int SHARE[] = {20, 18, 10, 10, 7, 7, 3, 2, 2, 7, 7, 4, 3};
    const int r = (int)(cg::hashU((uint32_t)seed * 2654435761u + 17u + 7919u) * 100.0f) % 100;
    int acc = 0, k = 0;
        for (; k < 12; k++) { acc += SHARE[k]; if (r < acc) break; }
    return lookForOutfit(OUT[k], seed);
}

Look lookPlayer(bool woman)
{
    Look lk;
    lk.outfit = woman ? Outfit::Gown : Outfit::PanjabiLungi;
    lk.skin = rgb(0.80f, 0.60f, 0.44f);
    lk.hair = rgb(0.10f, 0.08f, 0.07f);
    lk.main = woman ? rgb(0.97f, 0.56f, 0.71f) : rgb(0.96f, 0.95f, 0.92f);     // rose-pink gown
    lk.second = woman ? rgb(0.99f, 0.82f, 0.88f) : rgb(0.25f, 0.45f, 0.75f);   // blush trim and lace
    lk.scarf = woman ? rgb(0.96f, 0.66f, 0.77f) : rgb(0.97f, 0.97f, 0.97f);    // matching pink hijab
    lk.beard = !woman; lk.veil = false; lk.cap = true;
    lk.h = woman ? 1.62f : 1.74f;
    return lk;
}

bool isMan(const Look& lk)
{
    switch (lk.outfit)
    {
        case Outfit::PanjabiLungi: case Outfit::Thobe: case Outfit::Dishdasha: case Outfit::SalwarMan: case Outfit::WesternMan: case Outfit::PalestinianMan: case Outfit::KidBoy: return true;
    default: return false;
    }
}

void drawVillager(const V3& p, float yaw, float walk, const Look& lk, bool balloon)
{
    buildCharacterMeshes();
    const bool kid = lk.outfit == Outfit::KidBoy || lk.outfit == Outfit::KidGirl;
    const float k = lk.h / (kid ? 1.25f : 1.7f);
    const bool seated = walk < 0.0f;                                        // walk < 0 = sitting
    const float sw = seated ? 0.0f : 0.45f * std::sin(walk);
    const bool man = isMan(lk);
    const Outfit o = lk.outfit;
    const bool covered = !man && !(o == Outfit::KidGirl && !lk.cap);       // women wear hijab (little girls sometimes)

    // clothing colours per outfit
    Color top = lk.main, legs = lk.second, shoes = rgb(0.22f, 0.18f, 0.16f);
    g3d::Mesh* body = &mTorso;
    bool skirt = false;
    switch (o)
    {
    case Outfit::Thobe: case Outfit::Dishdasha: case Outfit::Abaya: body = &mRobeAnkle; legs = top; break;
    case Outfit::PanjabiLungi: body = &mRobeKnee; skirt = true; break;               // knee-long panjabi over a lungi
    case Outfit::SalwarMan: case Outfit::SalwarWoman: body = &mRobeKnee; legs = lk.second; break;
    case Outfit::Sari: body = &mTorso; skirt = true; legs = top; break;
    case Outfit::WesternMan: legs = rgb(0.22f, 0.30f, 0.50f); shoes = rgb(0.92f, 0.92f, 0.92f); break;
    case Outfit::WesternWoman: body = &mRobeKnee; legs = rgb(0.22f, 0.30f, 0.50f); shoes = rgb(0.92f, 0.92f, 0.92f); break;
    case Outfit::KidBoy: legs = rgb(0.25f, 0.30f, 0.45f); break;
    case Outfit::KidGirl: body = &mRobeKnee; legs = rgb(0.95f, 0.90f, 0.90f); break;
    
    case Outfit::PalestinianMan: body = lk.hat == 0 ? &mRobeAnkle : &mTorso; legs = lk.hat == 0 ? top : lk.second; break;
    case Outfit::PalestinianWoman: body = &mRobeAnkle; legs = top; break;
    case Outfit::Gown: body = &mGown; legs = top; shoes = top; break;          // legs + feet hidden under the gown
    default: break;
    }
    const bool gown = o == Outfit::Gown;
    const Color deep = Color{top.r * 0.78f, top.g * 0.45f, top.b * 0.60f, 1};   // the satin sash: a deeper rose

    glPushMatrix();
    glTranslatef(p.x, p.y, p.z);
    glRotatef(yaw * 57.2958f, 0, 1, 0);                                     // faces +z when yaw = 0
    glScalef(k, k, k);
    if (kid) { glTranslatef(0, 0, 0); glScalef(1.0f, 0.74f, 1.0f); }       // children: shorter body, same head (below)

    // ---- legs (seen under short garments; under long robes only the feet show) ----
    for (int s = -1; s <= 1; s += 2)
    {
        glPushMatrix();
        glTranslatef(s * 0.09f, 0.88f, 0);
        if (seated) glRotatef(-85, 1, 0, 0); else glRotatef(s * sw * (gown ? 0.55f : 1.0f) * 57.2958f, 1, 0, 0);   // shorter steps inside a gown
        g3d::color(legs); limb(0.80f, 0.075f);
        g3d::color(shoes); ellipsoid(V3(0, -0.82f, 0.05f), 0.06f, 0.045f, 0.11f);
        glPopMatrix();
    }
    // ---- body: torso / robe, and a lungi or sari skirt ----
    if (skirt && !seated)
    {
        g3d::color(o == Outfit::Sari ? lk.main : lk.second);
        glPushMatrix(); glScalef(1.0f, 1.0f, 0.82f); mSkirt.draw(); glPopMatrix();
        if (o == Outfit::Sari)
        {
            // Bangladeshi sari: a wide contrasting border at the hem, a thin second line, and the front pleats
            g3d::color(lk.trim);
            glPushMatrix(); glTranslatef(0, 0.10f, 0); glScalef(1.03f, 0.16f, 0.85f); mSkirt.draw(); glPopMatrix();
            glPushMatrix(); glTranslatef(0, 0.30f, 0); glScalef(1.0f, 1.0f, 0.82f); g3d::torus(V3(0, 0, 0), 0.205f, 0.010f); glPopMatrix();
            g3d::color(gfx::shade(lk.main, 0.82f));
            for (int i = -1; i <= 1; i++) g3d::box(V3(i * 0.035f, 0.50f, 0.165f + 0.01f * (1 - i * i)), V3(0.012f, 0.62f, 0.012f));
        }
        else
        {
            g3d::color(Color{lk.second.r * 0.7f, lk.second.g * 0.7f, lk.second.b * 0.7f, 1});
            glPushMatrix(); glTranslatef(0, 0.12f, 0); glScalef(1.03f, 0.06f, 0.85f); mSkirt.draw(); glPopMatrix();   // border band
            if (o == Outfit::PanjabiLungi)
            {
                // the lungi's check (plaid): rings around it and stripes down it in a contrasting colour
                g3d::color(lk.trim);
                for (float yy : {0.22f, 0.34f, 0.46f})
                {
                    const float r = 0.22f - (yy - 0.10f) * 0.075f;
                    glPushMatrix(); glTranslatef(0, yy, 0); glScalef(1.0f, 1.0f, 0.82f); g3d::torus(V3(0, 0, 0), r + 0.002f, 0.008f); glPopMatrix();
                }
                for (int i = 0; i < 10; i++)
                {
                    const float a = i * 0.6283f, r = 0.207f;
                    glPushMatrix(); glTranslatef(std::sin(a) * r, 0.33f, std::cos(a) * r * 0.82f); glRotatef(a * 57.2958f, 0, 1, 0); glRotatef(-4.0f, 1, 0, 0);
                    g3d::box(V3(0, 0, 0), V3(0.014f, 0.44f, 0.008f));
                    glPopMatrix();
                }
            }
        }
    }
    g3d::color(top);
    glPushMatrix();
    if (seated) { glScalef(1.0f, 1.0f, 0.78f); mTorso.draw(); }
    else if (gown)
    {
        // the skirt sways a little from side to side and swings with the steps; the hem stays on the ground
        glPushMatrix(); glRotatef(1.6f * std::sin(walk), 0, 0, 1); glScalef(1.0f + 0.02f * std::sin(walk * 2.0f), 1.0f, 0.86f - 0.02f * std::sin(walk * 2.0f)); body->draw(); glPopMatrix();
    }
    else { glScalef(1.0f, 1.0f, 0.78f); body->draw(); }
    glPopMatrix();
    if (gown && !seated)
    {
        // the knees push the fabric forward as she walks (the legs are inside)
        for (int s = -1; s <= 1; s += 2)
        {
            const float a = s * sw * 0.55f;
            g3d::color(top);
            ellipsoid(V3(s * 0.085f, 0.62f, 0.04f + 0.30f * std::sin(a)), 0.13f, 0.20f, 0.13f);
        }
        // lace hem: two blush bands on the skirt just above the floor (the hem itself rests on the ground)
        g3d::color(lk.second);
        glPushMatrix(); glTranslatef(0, 0.045f, 0); glScalef(1.0f, 1.0f, 0.86f); g3d::torus(V3(0, 0, 0), 0.336f, 0.016f); glPopMatrix();
        glPushMatrix(); glTranslatef(0, 0.13f, 0);  glScalef(1.0f, 1.0f, 0.86f); g3d::torus(V3(0, 0, 0), 0.322f, 0.009f); glPopMatrix();
        // the satin sash at the waist, tied in a bow at the back with two long ribbon tails
        g3d::color(deep);
        glPushMatrix(); glTranslatef(0, 1.02f, 0); glScalef(1.0f, 1.0f, 0.86f); g3d::torus(V3(0, 0, 0), 0.155f, 0.028f); glPopMatrix();
        for (int s = -1; s <= 1; s += 2)
        {
            glPushMatrix(); glTranslatef(s * 0.075f, 1.04f, -0.15f); glRotatef(s * 22.0f, 0, 0, 1);
            ellipsoid(V3(0, 0, 0), 0.095f, 0.055f, 0.032f);                                          // bow loops
            glPopMatrix();
            glPushMatrix(); glTranslatef(s * 0.03f, 0.98f, -0.150f - 0.01f * s); glRotatef(s * 7.0f + 4.0f * std::sin(walk + s), 0, 0, 1); glRotatef(-12.0f, 1, 0, 0);
            g3d::box(V3(0, -0.27f, 0), V3(0.06f, 0.54f, 0.012f));                                    // ribbon tails
            g3d::box(V3(s * 0.012f, -0.55f, 0), V3(0.065f, 0.035f, 0.012f));
            glPopMatrix();
        }
        ellipsoid(V3(0, 1.04f, -0.155f), 0.04f, 0.04f, 0.03f);                                // the knot
        // pearl buttons down the back of the bodice
        g3d::color(rgb(0.99f, 0.96f, 0.94f));
        for (int i = 0; i < 6; i++) g3d::sphere(V3(0, 1.10f + i * 0.045f, -0.146f + 0.004f * i), 0.012f);
        // soft pleats down the back of the skirt
        g3d::color(Color{top.r * 0.90f, top.g * 0.82f, top.b * 0.86f, 1});
        for (int i = -2; i <= 2; i++)
        {
            const float ang = i * 0.30f, rT = 0.198f, rB = 0.345f, yT = 0.86f, yB = 0.07f;
            const V3 a(std::sin(ang) * rT, yT, -std::cos(ang) * rT * 0.86f), c(std::sin(ang) * rB, yB, -std::cos(ang) * rB * 0.86f);
            glPushMatrix(); glTranslatef((a.x + c.x) * 0.5f, (a.y + c.y) * 0.5f, (a.z + c.z) * 0.5f - 0.004f);
            glRotatef(std::atan2(c.x - a.x, a.y - c.y) * 57.2958f, 0, 0, 1);
            glRotatef(-std::atan2(a.z - c.z, a.y - c.y) * 57.2958f, 1, 0, 0);
            g3d::box(V3(0, 0, 0), V3(0.012f, std::sqrt((a.x - c.x) * (a.x - c.x) + (a.y - c.y) * (a.y - c.y) + (a.z - c.z) * (a.z - c.z)), 0.010f));
            glPopMatrix();
        }
    }
    if (o == Outfit::Sari)                                                  // the pallu: a band over the left shoulder
    {
        g3d::color(lk.scarf);
        glPushMatrix(); glTranslatef(0.02f, 1.18f, 0.0f); glRotatef(-28, 0, 0, 1); glScalef(1.0f, 1.0f, 1.0f);
        g3d::box(V3(0, 0, 0.12f), V3(0.13f, 0.62f, 0.04f)); g3d::box(V3(0, 0, -0.12f), V3(0.13f, 0.62f, 0.04f));
        g3d::color(lk.trim);                                                 // the pallu's border along both edges and its end
        for (int e = -1; e <= 1; e += 2) for (int f = -1; f <= 1; f += 2) g3d::box(V3(e * 0.062f, 0, f * 0.143f), V3(0.022f, 0.62f, 0.01f));
        g3d::box(V3(0, -0.30f, -0.143f), V3(0.13f, 0.06f, 0.01f));
        glPopMatrix();
    }
    if (o == Outfit::WesternMan)                                            // open jacket edges
    {
        g3d::color(lk.second);
        for (int s = -1; s <= 1; s += 2) g3d::box(V3(s * 0.10f, 1.13f, 0.13f), V3(0.08f, 0.52f, 0.03f));
    }
    if (o == Outfit::Dishdasha) { g3d::color(lk.second); ellipsoid(V3(0, 1.22f, 0.14f), 0.025f, 0.06f, 0.025f); }   // the tassel (furakha)
    if (o == Outfit::PanjabiLungi && lk.gamchha && !seated)
    {
        // gamchha: the red-and-white checked cotton towel over the left shoulder, hanging front and back
        const Color red = rgb(0.85f, 0.12f, 0.14f), white = rgb(0.97f, 0.95f, 0.90f);
        g3d::color(red);
        g3d::box(V3(-0.13f, 1.43f, 0.0f), V3(0.10f, 0.04f, 0.32f));
        g3d::box(V3(-0.13f, 1.17f, 0.150f), V3(0.10f, 0.50f, 0.02f));
        g3d::box(V3(-0.13f, 1.17f, -0.150f), V3(0.10f, 0.50f, 0.02f));
        g3d::color(white);
        for (float yy : {0.98f, 1.06f, 1.14f, 1.22f, 1.30f})
            for (int f = -1; f <= 1; f += 2) g3d::box(V3(-0.13f, yy, f * 0.162f), V3(0.104f, 0.018f, 0.006f));
        for (int f = -1; f <= 1; f += 2) g3d::box(V3(-0.13f, 1.17f, f * 0.162f), V3(0.016f, 0.50f, 0.006f));
    }
    if (o == Outfit::SalwarMan && !seated)
    {
        // Pakistani waistcoat over the kameez: a dark sleeveless vest, open at the front
        g3d::color(lk.trim);
        glPushMatrix(); glTranslatef(0, 0.06f, 0); glScalef(1.06f, 0.92f, 0.86f); mTorso.draw(); glPopMatrix();
        g3d::color(top); g3d::box(V3(0, 1.20f, 0.152f), V3(0.07f, 0.40f, 0.02f));
        g3d::color(rgb(0.85f, 0.75f, 0.45f));
        for (int i = 0; i < 4; i++) g3d::sphere(V3(0.045f, 1.06f + i * 0.08f, 0.155f), 0.010f);
    }
        if (o == Outfit::PalestinianWoman && !seated)
    {
        // tatreez: the red cross-stitch of the Palestinian thobe - a square chest panel (qabbeh),
        // panels down both sides and the back, and a band at the hem
        g3d::color(lk.trim);
        g3d::box(V3(0, 1.24f, 0.140f), V3(0.20f, 0.20f, 0.02f));
        g3d::color(lk.second);
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++)                // little diamonds in the chest panel
        {
            glPushMatrix(); glTranslatef(-0.06f + i * 0.06f, 1.18f + j * 0.06f, 0.152f); glRotatef(45, 0, 0, 1);
            g3d::box(V3(0, 0, 0), V3(0.022f, 0.022f, 0.006f)); glPopMatrix();
        }
        g3d::color(lk.trim);
        for (int i = 0; i < 4; i++)                                             // side and back panels on the skirt
        {
            const float A[4] = {1.5708f, 4.7124f, 2.75f, 3.53f};               // right side, left side, two down the back
            const float a = A[i], r = 0.205f;
            glPushMatrix(); glTranslatef(std::sin(a) * r, 0.50f, std::cos(a) * r * 0.78f); glRotatef(a * 57.2958f, 0, 1, 0); glRotatef(-5.0f, 1, 0, 0);
            g3d::box(V3(0, 0, 0), V3(0.06f, 0.62f, 0.012f));
            g3d::color(lk.second); for (int j = 0; j < 5; j++) g3d::box(V3(0, -0.25f + j * 0.12f, 0.008f), V3(0.03f, 0.03f, 0.006f));
            g3d::color(lk.trim);
            glPopMatrix();
        }
        glPushMatrix(); glTranslatef(0, 0.16f, 0); glScalef(1.0f, 1.0f, 0.80f); g3d::torus(V3(0, 0, 0), 0.222f, 0.022f); glPopMatrix();
    }
    if (o == Outfit::PalestinianMan && lk.hat == 0 && !seated)
    {
        // a dark jacket worn open over the long robe
        g3d::color(lk.second);
        glPushMatrix(); glTranslatef(0, -0.04f, 0); glScalef(1.16f, 1.0f, 0.94f); mTorso.draw(); glPopMatrix();
        g3d::color(top); g3d::box(V3(0, 1.16f, 0.172f), V3(0.08f, 0.56f, 0.02f));
    }
    if (o == Outfit::PalestinianMan && lk.hat == 1 && !seated)
    {
        // the keffiyeh worn round the neck, its two ends hanging down the front, with the black pattern
        g3d::color(lk.scarf);
        glPushMatrix(); glTranslatef(0, 1.42f, 0.0f); glScalef(1.0f, 1.0f, 0.85f); g3d::torus(V3(0, 0, 0), 0.12f, 0.05f); glPopMatrix();
        for (int s = -1; s <= 1; s += 2) g3d::box(V3(s * 0.07f, 1.18f, 0.150f), V3(0.08f, 0.42f, 0.02f));
        g3d::color(lk.trim);
        for (int s = -1; s <= 1; s += 2)
        {
            for (int j = 0; j < 6; j++) g3d::box(V3(s * 0.07f, 1.01f + j * 0.065f, 0.162f), V3(0.082f, 0.008f, 0.006f));
            for (int j = -1; j <= 1; j++) g3d::box(V3(s * 0.07f + j * 0.026f, 1.18f, 0.162f), V3(0.007f, 0.42f, 0.006f));
            g3d::box(V3(s * 0.07f, 0.98f, 0.162f), V3(0.082f, 0.02f, 0.006f));   // the fringe line at the end
        }
    }
    if (o == Outfit::SalwarWoman && !seated)
    {
        // embroidered kameez: gold bands at the hem and the cuffs, a gold neckline
        g3d::color(lk.trim);
        glPushMatrix(); glTranslatef(0, 0.55f, 0); glScalef(1.0f, 1.0f, 0.80f); g3d::torus(V3(0, 0, 0), 0.215f, 0.018f); glPopMatrix();
        ellipsoid(V3(0, 1.34f, 0.125f), 0.06f, 0.07f, 0.02f);
        // the dupatta: falls from the shoulders down the back, with a V across the front
        g3d::color(lk.scarf);
        g3d::box(V3(0, 0.98f, -0.165f), V3(0.30f, 0.80f, 0.02f));
        for (int s = -1; s <= 1; s += 2)
        {
            glPushMatrix(); glTranslatef(s * 0.08f, 1.24f, 0.150f); glRotatef(s * 22.0f, 0, 0, 1);
            g3d::box(V3(0, 0, 0), V3(0.07f, 0.34f, 0.02f));
            glPopMatrix();
        }
        g3d::color(lk.trim); g3d::box(V3(0, 0.59f, -0.176f), V3(0.30f, 0.03f, 0.006f));
    }
    if (o == Outfit::Thobe || o == Outfit::Dishdasha || o == Outfit::PanjabiLungi)   // placket with buttons
    {
        g3d::color(Color{top.r * 0.85f, top.g * 0.85f, top.b * 0.85f, 1});
        g3d::box(V3(0, 1.32f, 0.135f), V3(0.035f, 0.16f, 0.02f));
    }

    // ---- arms ----
    for (int s = -1; s <= 1; s += 2)
    {
        glPushMatrix();
        glTranslatef(s * 0.21f, 1.38f, 0);
        glRotatef(seated ? -40.0f : -s * sw * 57.2958f, 1, 0, 0);
        glRotatef(s * 6.0f, 0, 0, 1);
        if (gown) glRotatef(-s * sw * 0.5f * 57.2958f, 1, 0, 0);               // softer arm swing
        g3d::color(o == Outfit::Sari || (o == Outfit::PalestinianMan && lk.hat == 0) ? lk.second : top); limb(0.55f, 0.06f);
        if (o == Outfit::SalwarWoman || o == Outfit::PalestinianWoman) { g3d::color(lk.trim); g3d::cylinder(V3(0, -0.52f, 0), 0.062f, 0.035f); }
        if (lk.flag && s > 0 && !seated)
        {
            // a little Bangladesh flag on a stick: green with a red disc a little toward the pole
            g3d::color(rgb(0.55f, 0.40f, 0.25f)); g3d::cylinder(V3(0, -0.62f, 0.06f), 0.012f, 1.00f);
            glPushMatrix(); glTranslatef(0, 0.30f, 0.06f); glRotatef(25.0f * std::sin(walk * 1.3f + p.x), 0, 1, 0);
            g3d::color(rgb(0.00f, 0.42f, 0.31f)); g3d::box(V3(0.19f, 0, 0), V3(0.36f, 0.22f, 0.012f));
            g3d::color(rgb(0.86f, 0.10f, 0.16f));
            for (int f = -1; f <= 1; f += 2) ellipsoid(V3(0.17f, 0, f * 0.007f), 0.066f, 0.066f, 0.004f);
            glPopMatrix();
        }
        if (gown) { g3d::color(lk.second); g3d::cylinder(V3(0, -0.53f, 0), 0.058f, 0.04f); }   // lace cuffs
        g3d::color(lk.skin); g3d::sphere(V3(0, -0.57f, 0), 0.055f);
        glPopMatrix();
    }
    glPopMatrix();

    // ---- head (not squashed for children: big friendly heads) ----
    glPushMatrix();
    glTranslatef(p.x, p.y, p.z);
    glRotatef(yaw * 57.2958f, 0, 1, 0);
    glScalef(k, k, k);
    const float hy = kid ? 1.47f * 0.74f + 0.14f : 1.60f;
    const float hr = kid ? 0.15f : 0.13f;
    g3d::color(lk.skin);
    g3d::cylinder(V3(0, hy - 0.16f, 0), 0.05f, 0.08f);                     // neck
    g3d::sphere(V3(0, hy, 0), hr);
    // face: eyes, brows, nose, smile
    g3d::color(rgb(0.08f, 0.06f, 0.06f));
    for (int s = -1; s <= 1; s += 2) ellipsoid(V3(s * hr * 0.36f, hy + hr * 0.12f, hr * 0.90f), hr * 0.10f, hr * 0.14f, hr * 0.06f);
    g3d::color(Color{lk.skin.r * 0.85f, lk.skin.g * 0.75f, lk.skin.b * 0.70f, 1});
    ellipsoid(V3(0, hy - hr * 0.05f, hr * 0.98f), hr * 0.10f, hr * 0.12f, hr * 0.08f);
    g3d::color(rgb(0.55f, 0.20f, 0.20f));
    ellipsoid(V3(0, hy - hr * 0.42f, hr * 0.86f), hr * 0.26f, hr * 0.05f, hr * 0.06f);
    if (lk.beard)
    {
        g3d::color(lk.hair);
        ellipsoid(V3(0, hy - hr * 0.55f, hr * 0.45f), hr * 0.78f, hr * 0.55f, hr * 0.62f);
        g3d::color(rgb(0.55f, 0.20f, 0.20f));
        ellipsoid(V3(0, hy - hr * 0.42f, hr * 0.98f), hr * 0.22f, hr * 0.05f, hr * 0.05f);
    }

    // headwear
    if (covered)
    {
        // hijab: a shell around the head, shifted back so the face shows, + a drape over the shoulders
        g3d::color(lk.scarf);
        ellipsoid(V3(0, hy + hr * 0.08f, -hr * 0.28f), hr * 1.16f, hr * 1.18f, hr * 1.05f);
        glPushMatrix(); glTranslatef(0, hy - 1.60f, 0); glScalef(1.0f, 1.0f, 0.85f); mDrape.draw(); glPopMatrix();
        if (gown)
        {
            // a longer, flowing hijab: it falls over the shoulders and down the upper back in a soft point
            glPushMatrix(); glTranslatef(0, hy - 1.60f, 0); glScalef(1.0f, 1.0f, 0.88f); mBackDrape.draw(); glPopMatrix();
            glPushMatrix(); glTranslatef(0, hy - 0.34f, -0.15f); glRotatef(8.0f + 2.0f * std::sin(walk), 1, 0, 0);
            ellipsoid(V3(0, 0.0f, 0), 0.155f, 0.15f, 0.045f);
            glPopMatrix();
            g3d::color(Color{lk.scarf.r * 0.92f, lk.scarf.g * 0.85f, lk.scarf.b * 0.88f, 1});      // a fold line framing the face
            glPushMatrix(); glTranslatef(0, hy + hr * 0.02f, hr * 0.50f); glRotatef(90, 1, 0, 0); glScalef(0.92f, 1.0f, 1.12f); g3d::torus(V3(0, 0, 0), hr * 0.92f, hr * 0.08f); glPopMatrix();
            g3d::color(rgb(0.99f, 0.96f, 0.94f)); g3d::sphere(V3(hr * 0.95f, hy - hr * 0.55f, hr * 0.35f), hr * 0.07f);   // a pearl pin
        }
        if (o == Outfit::Sari || o == Outfit::SalwarWoman)
        {
            // the anchal / dupatta over the head: its border frames the face, and it falls down the back
            g3d::color(o == Outfit::Sari ? lk.trim : gfx::shade(lk.scarf, 0.85f));
            glPushMatrix(); glTranslatef(0, hy + hr * 0.02f, hr * 0.48f); glRotatef(90, 1, 0, 0); glScalef(0.95f, 1.0f, 1.12f); g3d::torus(V3(0, 0, 0), hr * 0.95f, hr * 0.10f); glPopMatrix();
            g3d::color(lk.scarf);
            g3d::box(V3(0, hy - 0.22f, -hr * 1.05f), V3(hr * 1.9f, 0.36f, 0.02f));
        }
        if (o == Outfit::Abaya && lk.veil)                                  // niqab: covers below the eyes
        {
            ellipsoid(V3(0, hy - hr * 0.35f, hr * 0.42f), hr * 0.95f, hr * 0.70f, hr * 0.62f);
        }
    }

    else if (o == Outfit::PalestinianMan && lk.hat == 0)
    {
        // the keffiyeh on the head: white with the black "fishnet" pattern, falling to the shoulders,
        // held by a black agal
        g3d::color(lk.scarf);
        ellipsoid(V3(0, hy + hr * 0.12f, -hr * 0.18f), hr * 1.18f, hr * 1.10f, hr * 1.10f);
        g3d::box(V3(0, hy - hr * 0.9f, -hr * 0.55f), V3(hr * 2.3f, hr * 1.8f, hr * 0.5f));
        g3d::color(lk.trim);
        for (int i = 0; i < 6; i++)                                             // the "fishnet" pattern: a diamond lattice of
            for (int j = 0; j < 16; j++)                                        // dark stitches over the top, sides and back
            {
                const float lat = -0.35f + i * 0.30f + (j & 1) * 0.15f, lon = j * 0.3927f;
                if (std::cos(lon) > 0.25f && lat < 1.0f) continue;              // keep the face free
                const V3 n(std::cos(lat) * std::sin(lon), std::sin(lat), std::cos(lat) * std::cos(lon));
                ellipsoid(V3(n.x * hr * 1.19f, hy + hr * 0.12f + n.y * hr * 1.11f, -hr * 0.18f + n.z * hr * 1.11f), hr * 0.075f, hr * 0.075f, hr * 0.075f);
            }
        for (int i = 0; i < 5; i++) g3d::box(V3(0, hy - hr * 0.2f - i * hr * 0.35f, -hr * 0.81f), V3(hr * 2.32f, hr * 0.05f, hr * 0.02f));   // the back
        for (int i = -3; i <= 3; i++) g3d::box(V3(i * hr * 0.32f, hy - hr * 0.9f, -hr * 0.81f), V3(hr * 0.05f, hr * 1.8f, hr * 0.02f));
        g3d::box(V3(0, hy - hr * 1.78f, -hr * 0.81f), V3(hr * 2.32f, hr * 0.10f, hr * 0.02f));                   // the fringe
        g3d::color(rgb(0.05f, 0.05f, 0.05f));
        glPushMatrix(); glTranslatef(0, hy + hr * 0.62f, -hr * 0.12f); g3d::torus(V3(0, 0, 0), hr * 0.84f, hr * 0.13f); glPopMatrix();
    }

    else if (o == Outfit::Thobe)
    {
        // ghutra (head cloth) falling to the shoulders, held by a black agal
        g3d::color(lk.scarf);
        ellipsoid(V3(0, hy + hr * 0.12f, -hr * 0.18f), hr * 1.18f, hr * 1.10f, hr * 1.10f);
        g3d::box(V3(0, hy - hr * 0.9f, -hr * 0.55f), V3(hr * 2.3f, hr * 1.8f, hr * 0.5f));
        g3d::color(rgb(0.08f, 0.08f, 0.08f));
        glPushMatrix(); glTranslatef(0, hy + hr * 0.62f, -hr * 0.12f); glScalef(1.0f, 1.0f, 1.0f); g3d::torus(V3(0, 0, 0), hr * 0.82f, hr * 0.12f); glPopMatrix();
    }
    else
    {
        g3d::color(lk.hair);
        ellipsoid(V3(0, hy + hr * 0.22f, -hr * 0.12f), hr * 1.04f, hr * 0.86f, hr * 1.02f);   // hair
        if (o == Outfit::Dishdasha)                                          // kumma: embroidered round cap
        {
            g3d::color(rgb(0.97f, 0.95f, 0.88f)); g3d::cylinder(V3(0, hy + hr * 0.45f, 0), hr * 0.98f, hr * 0.62f);
            g3d::color(lk.second);               g3d::cylinder(V3(0, hy + hr * 0.62f, 0), hr * 1.0f, hr * 0.16f);
        }
        else if (o == Outfit::SalwarMan && lk.hat == 0)
        {
            // Sindhi cap: a round embroidered cap in bright colours with mirror work and the front cut-out
            g3d::color(lk.scarf);                g3d::cylinder(V3(0, hy + hr * 0.40f, 0), hr * 1.02f, hr * 0.62f);
            g3d::color(rgb(0.95f, 0.78f, 0.25f)); g3d::cylinder(V3(0, hy + hr * 0.55f, 0), hr * 1.04f, hr * 0.12f);
            g3d::color(rgb(0.10f, 0.35f, 0.55f)); g3d::cylinder(V3(0, hy + hr * 0.82f, 0), hr * 1.03f, hr * 0.10f);
            g3d::color(rgb(0.92f, 0.95f, 1.0f));
            for (int i = 0; i < 8; i++) { const float a = i * 0.785f + 0.39f; if (std::cos(a) > 0.85f) continue; g3d::sphere(V3(std::sin(a) * hr * 1.03f, hy + hr * 0.70f, std::cos(a) * hr * 1.03f), hr * 0.07f); }
            g3d::color(lk.hair); g3d::box(V3(0, hy + hr * 0.58f, hr * 0.98f), V3(hr * 0.55f, hr * 0.36f, hr * 0.10f));   // the arch cut-out at the front
        }
        else if (o == Outfit::SalwarMan)
        {
            // karakul (Jinnah) cap: grey lamb's wool, boat-shaped, longer front to back
            g3d::color(rgb(0.42f, 0.40f, 0.40f));
            ellipsoid(V3(0, hy + hr * 0.62f, -hr * 0.02f), hr * 0.92f, hr * 0.45f, hr * 1.18f);
            g3d::color(rgb(0.50f, 0.48f, 0.47f)); g3d::box(V3(0, hy + hr * 0.98f, -hr * 0.02f), V3(hr * 0.15f, hr * 0.10f, hr * 1.6f));
        }
        else if ((o == Outfit::PanjabiLungi || ((o == Outfit::WesternMan || o == Outfit::KidBoy) && lk.cap)))
        {
            g3d::color(o == Outfit::SalwarMan ? lk.second : rgb(0.97f, 0.97f, 0.97f));        // tupi / kufi prayer cap
            ellipsoid(V3(0, hy + hr * 0.50f, -hr * 0.05f), hr * 0.98f, hr * 0.55f, hr * 0.98f);
        }
    }
    glPopMatrix();
    if (balloon) drawBalloon(p + V3(0.3f * k, 1.3f * k * (kid ? 0.8f : 1.0f), 0), lk.main, walk);
}

// ===========================================================================
void drawShelf(int rows, int cols, float w, float h)
{
    // a wooden display cabinet: back board, sides, shelves (textured), centred at x = 0, floor y = 0
    g3d::useTexture(texWood);
    color(rgb(0.95f, 0.85f, 0.70f));
    g3d::box(V3(0, h * 0.5f, -0.32f), V3(w, h, 0.06f));
    for (int s = -1; s <= 1; s += 2) g3d::box(V3(s * w * 0.5f, h * 0.5f, 0), V3(0.08f, h, 0.7f));
    for (int r = 0; r <= rows; r++) g3d::box(V3(0, r * h / rows, 0), V3(w, 0.06f, 0.7f));
    g3d::useTexture(0);
    (void)cols;
}

void drawBalloon(const V3& hand, const Color& c, float t)
{
    const V3 top = hand + V3(0.25f * std::sin(t * 0.8f), 1.5f, 0.2f * std::cos(t * 0.7f));
    glDisable(GL_LIGHTING);
    glColor4f(0.9f, 0.9f, 0.9f, 1.0f);
    glBegin(GL_LINES); glVertex3f(hand.x, hand.y, hand.z); glVertex3f(top.x, top.y, top.z); glEnd();
    glEnable(GL_LIGHTING);
    g3d::material(0.7f, 60.0f);
    color(c);
    glPushMatrix(); glTranslatef(top.x, top.y + 0.32f, top.z); glScalef(0.30f, 0.36f, 0.30f); g3d::sphere(V3(0, 0, 0), 1.0f); glPopMatrix();
    g3d::material(0.25f, 24.0f);
}

void drawPrize(fair::Prize p, float spin)
{
    glPushMatrix();
    glRotatef(spin * 57.2958f, 0, 1, 0);
    switch (p)
    {
    case fair::Prize::Teddy:
    {
        const Color b = rgb(0.65f, 0.42f, 0.22f), l = rgb(0.90f, 0.75f, 0.55f);
        color(b); g3d::sphere(V3(0, 0.17f, 0), 0.15f); g3d::sphere(V3(0, 0.38f, 0), 0.11f);
        g3d::sphere(V3(-0.08f, 0.47f, 0), 0.04f); g3d::sphere(V3(0.08f, 0.47f, 0), 0.04f);
        g3d::sphere(V3(-0.15f, 0.2f, 0.03f), 0.05f); g3d::sphere(V3(0.15f, 0.2f, 0.03f), 0.05f);
        g3d::sphere(V3(-0.08f, 0.04f, 0.06f), 0.06f); g3d::sphere(V3(0.08f, 0.04f, 0.06f), 0.06f);
        color(l); g3d::sphere(V3(0, 0.36f, 0.09f), 0.045f); g3d::sphere(V3(0, 0.17f, 0.11f), 0.08f);
        color(rgb(0.1f, 0.1f, 0.1f)); g3d::sphere(V3(-0.04f, 0.41f, 0.095f), 0.015f); g3d::sphere(V3(0.04f, 0.41f, 0.095f), 0.015f);
        color(rgb(0.85f, 0.15f, 0.20f)); g3d::box(V3(0, 0.29f, 0.07f), V3(0.12f, 0.04f, 0.04f));
        break;
    }
    case fair::Prize::Bunny:
    {
        color(rgb(0.97f, 0.96f, 0.98f));
        g3d::sphere(V3(0, 0.15f, 0), 0.14f); g3d::sphere(V3(0, 0.34f, 0), 0.1f);
        for (int s = -1; s <= 1; s += 2) { glPushMatrix(); glTranslatef(s * 0.05f, 0.5f, 0); glScalef(0.035f, 0.13f, 0.03f); g3d::sphere(V3(0, 0, 0), 1.0f); glPopMatrix(); }
        color(rgb(1.0f, 0.70f, 0.80f)); g3d::sphere(V3(0, 0.33f, 0.095f), 0.02f);
        color(rgb(0.1f, 0.1f, 0.1f)); g3d::sphere(V3(-0.035f, 0.37f, 0.085f), 0.013f); g3d::sphere(V3(0.035f, 0.37f, 0.085f), 0.013f);
        break;
    }
    case fair::Prize::StarWand:
    {
        color(rgb(0.85f, 0.85f, 0.90f)); g3d::beam(V3(0, 0, 0), V3(0, 0.4f, 0), 0.012f);
        color(rgb(1.0f, 0.85f, 0.20f));
        glBegin(GL_TRIANGLES);                                            // a five-pointed star, both faces
        for (int f = -1; f <= 1; f += 2)
            for (int k = 0; k < 10; k++)
            {
                const float a0 = gfx::TAU * k / 10.0f + gfx::PI * 0.5f, a1 = gfx::TAU * (k + 1) / 10.0f + gfx::PI * 0.5f;
                const float r0 = k % 2 ? 0.05f : 0.12f, r1 = k % 2 ? 0.12f : 0.05f;
                glNormal3f(0, 0, (float)f);
                glVertex3f(0, 0.47f, f * 0.015f);
                const V3 a(r0 * std::cos(a0), 0.47f + r0 * std::sin(a0), f * 0.015f), b(r1 * std::cos(a1), 0.47f + r1 * std::sin(a1), f * 0.015f);
                if (f > 0) { glVertex3f(a.x, a.y, a.z); glVertex3f(b.x, b.y, b.z); } else { glVertex3f(b.x, b.y, b.z); glVertex3f(a.x, a.y, a.z); }
            }
        glEnd();
        break;
    }
    case fair::Prize::RubberDuck:
    {
        color(rgb(1.0f, 0.85f, 0.15f));
        glPushMatrix(); glTranslatef(0, 0.1f, 0); glScalef(0.16f, 0.11f, 0.2f); g3d::sphere(V3(0, 0, 0), 1.0f); glPopMatrix();
        g3d::sphere(V3(0, 0.25f, 0.07f), 0.08f);
        color(rgb(1.0f, 0.50f, 0.10f));
        glPushMatrix(); glTranslatef(0, 0.24f, 0.14f); glRotatef(90, 1, 0, 0); g3d::cone(V3(0, 0, 0), 0.03f, 0.07f); glPopMatrix();
        color(rgb(0.1f, 0.1f, 0.1f)); g3d::sphere(V3(-0.04f, 0.28f, 0.12f), 0.012f); g3d::sphere(V3(0.04f, 0.28f, 0.12f), 0.012f);
        break;
    }
    case fair::Prize::Goldfish:
    {
        color(rgb(1.0f, 0.50f, 0.10f));
        glPushMatrix(); glTranslatef(0, 0.17f, 0); glScalef(0.07f, 0.045f, 0.035f); g3d::sphere(V3(0, 0, 0), 1.0f); glPopMatrix();
        g3d::cone(V3(-0.09f, 0.17f, 0), 0.03f, 0.0f);
        glPushMatrix(); glTranslatef(-0.08f, 0.17f, 0); glRotatef(90, 0, 0, 1); g3d::cone(V3(0, 0, 0), 0.04f, 0.05f); glPopMatrix();
        color(rgb(0.80f, 0.90f, 1.0f, 0.35f));                            // the water bag (transparent)
        glDepthMask(GL_FALSE);
        glPushMatrix(); glTranslatef(0, 0.16f, 0); glScalef(0.15f, 0.16f, 0.15f); g3d::sphere(V3(0, 0, 0), 1.0f); glPopMatrix();
        glDepthMask(GL_TRUE);
        color(rgb(0.95f, 0.25f, 0.30f)); g3d::cylinder(V3(0, 0.3f, 0), 0.03f, 0.06f);
        break;
    }
    default:   // pinwheel
    {
        color(rgb(0.85f, 0.85f, 0.90f)); g3d::beam(V3(0, 0, 0), V3(0, 0.42f, 0), 0.01f);
        const Color c[4] = {rgb(1, 0.3f, 0.3f), rgb(0.3f, 0.6f, 1), rgb(1, 0.85f, 0.2f), rgb(0.4f, 0.85f, 0.4f)};
        glPushAttrib(GL_ENABLE_BIT); glDisable(GL_CULL_FACE);
        glBegin(GL_TRIANGLES);
        for (int k = 0; k < 4; k++)
        {
            const float a = gfx::TAU * k / 4.0f + spin * 3.0f;
            glColor4f(c[k].r, c[k].g, c[k].b, 1.0f); glNormal3f(0, 0, 1);
            glVertex3f(0, 0.42f, 0.01f);
            glVertex3f(0.15f * std::cos(a), 0.42f + 0.15f * std::sin(a), 0.01f);
            glVertex3f(0.15f * std::cos(a + 0.9f), 0.42f + 0.15f * std::sin(a + 0.9f), 0.04f);
        }
        glEnd();
        glPopAttrib();
        break;
    }
    }
    glPopMatrix();
}

void drawHeldItem(fair::Attr food, int bitesLeft)
{
    const float k = 0.45f + 0.55f * bitesLeft / 3.0f;                   // shrinks with every bite
    switch (food)
    {
    case fair::Attr::CottonCandy:
        color(rgb(0.95f, 0.92f, 0.85f)); g3d::beam(V3(0, -0.25f, 0), V3(0, 0.05f, 0), 0.01f);
        color(rgb(1.0f, 0.62f, 0.82f)); g3d::sphere(V3(0, 0.12f, 0), 0.11f * k); g3d::sphere(V3(0.05f, 0.17f, 0.02f), 0.08f * k);
        break;
    case fair::Attr::Tea:
        color(rgb(0.97f, 0.97f, 0.95f)); g3d::cylinder(V3(0, -0.05f, 0), 0.05f, 0.09f);
        color(rgb(0.70f, 0.48f, 0.30f)); if (bitesLeft > 0) g3d::cylinder(V3(0, 0.035f, 0), 0.045f, 0.006f + 0.0f * bitesLeft);
        color(rgb(0.97f, 0.97f, 0.95f)); g3d::torus(V3(0.06f, 0.0f, 0), 0.025f, 0.008f);
        break;
    case fair::Attr::Juice:
        color(rgb(0.85f, 0.92f, 1.0f, 0.5f)); g3d::cylinder(V3(0, -0.08f, 0), 0.045f, 0.16f);
        color(rgb(0.98f, 0.62f, 0.12f)); g3d::cylinder(V3(0, -0.075f, 0), 0.04f, 0.04f * bitesLeft + 0.01f);
        color(rgb(0.95f, 0.30f, 0.35f)); g3d::beam(V3(0.0f, -0.02f, 0), V3(0.02f, 0.14f, 0), 0.006f);
        break;
    case fair::Attr::IceCream:
        color(rgb(0.88f, 0.70f, 0.45f));
        glPushMatrix(); glRotatef(180, 1, 0, 0); g3d::cone(V3(0, 0, 0), 0.05f, 0.18f); glPopMatrix();
        color(rgb(1.0f, 0.95f, 0.85f)); if (bitesLeft > 0) g3d::sphere(V3(0, 0.03f, 0), 0.055f);
        color(rgb(1.0f, 0.65f, 0.75f)); if (bitesLeft > 1) g3d::sphere(V3(0, 0.1f, 0), 0.05f);
        break;
    default:   // popcorn
        color(rgb(0.95f, 0.25f, 0.25f)); g3d::box(V3(0, -0.05f, 0), V3(0.12f, 0.16f, 0.1f));
        color(rgb(1.0f, 0.95f, 0.75f));
        for (int i = 0; i < 3 + 3 * bitesLeft; i++) g3d::sphere(V3(0.04f * std::cos(i * 2.4f), 0.04f + 0.01f * (i % 3), 0.03f * std::sin(i * 2.4f)), 0.022f);
        break;
    }
}

}   // namespace fairw
