// gfx3d.cpp - see gfx3d.h
#include "gfx3d.h"

#include "theme.h"

#include <cmath>
#include <map>

namespace g3d
{
using cg::Mat4;

namespace
{
Mat4        P, V;                 // projection and viewing matrices of the current frame
cg::Frustum F;
bool        smoothShading = true;
bool        culling = true;
bool        shadowMode = false;   // drawing shadows: colours are ignored (all shadow-dark)

Mesh unitBox, unitCyl, unitCone, unitSphere;
std::map<int, Mesh> tori;         // unit tori, keyed by tube ratio r/R (x1000)

void ensureUnitShapes()
{
    if (unitBox.list) return;
    unitBox = meshBox();                                                          unitBox.compile();
    unitCyl = meshLathe({cg::V2(1, 0), cg::V2(1, 1)}, 24, true, true);            unitCyl.compile();
    unitCone = meshLathe({cg::V2(1, 0), cg::V2(0, 1)}, 24, true, false);          unitCone.compile();
    unitSphere = meshSphere(24, 16);                                              unitSphere.compile();
}

void glColorC(const Color& c) { if (!shadowMode) glColor4f(c.r, c.g, c.b, c.a); }
}   // namespace

// ===========================================================================
// Camera + frame
// ===========================================================================
void begin(const Camera& cam)
{
    ensureUnitShapes();
    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    const float aspect = vp[3] > 0 ? (float)vp[2] / (float)vp[3] : gfx::WORLD_W;

    P = cam.ortho ? cg::orthographic(-cam.orthoH * aspect, cam.orthoH * aspect, -cam.orthoH, cam.orthoH, cam.zNear, cam.zFar)
                  : cg::perspective(cam.fovy, aspect, cam.zNear, cam.zFar);
    V = cg::lookAt(cam.eye, cam.target, cam.up);
    F = cg::Frustum::fromMatrix(P * V);

    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadMatrixf(P.m);    // OUR projection matrix
    glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadMatrixf(V.m);    // OUR viewing matrix

    glClear(GL_DEPTH_BUFFER_BIT);                     // z-buffer: visible-surface detection
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    if (culling) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);   // back-face culling
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    glEnable(GL_LIGHTING);
    glEnable(GL_NORMALIZE);                           // keeps normals unit length under glScale
    glEnable(GL_COLOR_MATERIAL);                      // glColor = ambient + diffuse reflectance
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    const GLfloat zero[4] = {0, 0, 0, 1};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, zero);     // ambient comes from the sun / moon only
    glLightModeli(GL_LIGHT_MODEL_LOCAL_VIEWER, GL_TRUE);   // true view vector for the specular term
    glShadeModel(smoothShading ? GL_SMOOTH : GL_FLAT);
    material(0.25f, 24.0f);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void end()
{
    shadowMode = false;
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);  glPopMatrix();
    glPopAttrib();                                    // lights, fog, depth, culling: all back to 2D
}

const Mat4&        proj()    { return P; }
const Mat4&        view()    { return V; }
const cg::Frustum& frustum() { return F; }

cg::Ray mouseRay(float worldX, float worldY)
{
    return cg::rayFromScreen(P, V, worldX / gfx::WORLD_W, worldY);
}

bool project(const V3& p, float& sx, float& sy)
{
    if (V.point(p).z >= 0.0f) return false;           // behind the camera
    const V3 ndc = (P * V).point(p);
    sx = ndc.x * gfx::WORLD_W;
    sy = ndc.y;
    return ndc.z > -1.0f && ndc.z < 1.0f;
}

void setShading(bool smooth) { smoothShading = smooth; }
void setCulling(bool on)     { culling = on; }

// ===========================================================================
// Light
// ===========================================================================
Sun sunFromClock()
{
    // the sun rises at 06:00 in the east (+x), is highest at noon, sets at 18:00 in the west (-x)
    const float h = theme::localHour();
    const float u = (h - 6.0f) / 12.0f;                       // 0 sunrise .. 1 sunset
    const float elev = std::sin(gfx::PI * u) * 1.10f;         // radians (max ~63 deg)
    const float az = gfx::PI * u;
    Sun s;
    const float day = gfx::smoothstep(-0.10f, 0.12f, elev);   // 0 night .. 1 day
    s.night = 1.0f - day;
    const V3 sunDir = cg::normalize(V3(std::cos(az) * std::cos(std::max(elev, 0.05f)), std::sin(std::max(elev, 0.05f)), 0.45f));
    const V3 moonDir = cg::normalize(V3(-0.35f, 0.80f, 0.40f));
    s.dir = cg::normalize(cg::lerp(moonDir, sunDir, day));
    // low sun = warm (evening light), high sun = white
    const float warm = 1.0f - gfx::smoothstep(0.05f, 0.55f, elev);
    const Color sunC = gfx::mix(gfx::rgb(0.86f, 0.83f, 0.76f), gfx::rgb(0.95f, 0.58f, 0.32f), warm);
    const Color sunA = gfx::mix(gfx::rgb(0.36f, 0.39f, 0.46f), gfx::rgb(0.38f, 0.29f, 0.33f), warm);
    s.diffuse  = gfx::mix(gfx::rgb(0.22f, 0.27f, 0.45f), sunC, day);
    s.ambient  = gfx::mix(gfx::rgb(0.10f, 0.12f, 0.22f), sunA, day);
    s.specular = gfx::mix(gfx::rgb(0.20f, 0.22f, 0.35f), gfx::rgb(0.70f, 0.66f, 0.60f), day);
    return s;
}

void applySun(const Sun& s)
{
    glEnable(GL_LIGHT0);
    const GLfloat pos[4] = {s.dir.x, s.dir.y, s.dir.z, 0.0f};    // w = 0: directional light
    const GLfloat d[4] = {s.diffuse.r, s.diffuse.g, s.diffuse.b, 1}, a[4] = {s.ambient.r, s.ambient.g, s.ambient.b, 1};
    const GLfloat sp[4] = {s.specular.r, s.specular.g, s.specular.b, 1};
    glLightfv(GL_LIGHT0, GL_POSITION, pos);                     // transformed by the current view matrix
    glLightfv(GL_LIGHT0, GL_DIFFUSE, d);
    glLightfv(GL_LIGHT0, GL_AMBIENT, a);
    glLightfv(GL_LIGHT0, GL_SPECULAR, sp);
}

void pointLight(int i, const V3& pos, const Color& c, float quadAtten)
{
    if (i < 1 || i > 7) return;
    const GLenum L = GL_LIGHT0 + i;
    glEnable(L);
    const GLfloat p[4] = {pos.x, pos.y, pos.z, 1.0f};           // w = 1: positional light
    const GLfloat d[4] = {c.r, c.g, c.b, 1}, sp[4] = {c.r * 0.5f, c.g * 0.5f, c.b * 0.5f, 1}, zero[4] = {0, 0, 0, 1};
    glLightfv(L, GL_POSITION, p);
    glLightfv(L, GL_DIFFUSE, d);
    glLightfv(L, GL_SPECULAR, sp);
    glLightfv(L, GL_AMBIENT, zero);
    // intensity falls off as 1 / (kc + kl d + kq d^2)
    glLightf(L, GL_CONSTANT_ATTENUATION, 1.0f);
    glLightf(L, GL_LINEAR_ATTENUATION, 0.0f);
    glLightf(L, GL_QUADRATIC_ATTENUATION, quadAtten);
}

void pointLightsOff()
{
    for (int i = 1; i < 8; i++)
    {
        glDisable(GL_LIGHT0 + i);
        glLightf(GL_LIGHT0 + i, GL_SPOT_CUTOFF, 180.0f);       // back to an ordinary point light
    }
}

// spotlight: a point light limited to a cone; intensity falls off as (cos angle)^exponent
void spotLight(int i, const V3& pos, const V3& dir, const Color& c, float cutoffDeg, float exponent)
{
    if (i < 1 || i > 7) return;
    pointLight(i, pos, c, 0.002f);
    const GLenum L = GL_LIGHT0 + i;
    const GLfloat d[3] = {dir.x, dir.y, dir.z};
    glLightfv(L, GL_SPOT_DIRECTION, d);
    glLightf(L, GL_SPOT_CUTOFF, cutoffDeg);
    glLightf(L, GL_SPOT_EXPONENT, exponent);
}

void emissive(const Color& c)
{
    const GLfloat e[4] = {c.r, c.g, c.b, 1};
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, e);
}

void material(float specular, float shininess)
{
    const GLfloat s[4] = {specular, specular, specular, 1};
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, s);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, shininess);   // Phong exponent n in (R.V)^n
}

Color skyHorizon() { return theme::skyColor(gfx::rgb(0.86f, 0.90f, 0.99f), 0.0f); }
Color skyTop()     { return theme::skyColor(gfx::rgb(0.42f, 0.62f, 0.94f), 1.3f); }

// ===========================================================================
// Fog
// ===========================================================================
void fogLinear(const Color& c, float start, float endD)
{
    const GLfloat fc[4] = {c.r, c.g, c.b, 1};
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);                 // f = (end - d) / (end - start)
    glFogfv(GL_FOG_COLOR, fc);
    glFogf(GL_FOG_START, start);
    glFogf(GL_FOG_END, endD);
    glHint(GL_FOG_HINT, GL_NICEST);
}
void fogExp2(const Color& c, float density)
{
    const GLfloat fc[4] = {c.r, c.g, c.b, 1};
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_EXP2);                   // f = exp(-(density * d)^2)
    glFogfv(GL_FOG_COLOR, fc);
    glFogf(GL_FOG_DENSITY, density);
    glHint(GL_FOG_HINT, GL_NICEST);
}
void fogOff() { glDisable(GL_FOG); }

// ===========================================================================
// Meshes
// ===========================================================================
void Mesh::tri(unsigned a, unsigned b, unsigned c, const V3& outward)
{
    const V3 fn = cg::cross(p[b] - p[a], p[c] - p[a]);
    if (cg::dot(fn, fn) < 1e-14f) return;                       // degenerate (e.g. at a pole)
    if (cg::dot(fn, outward) < 0.0f) std::swap(b, c);           // counter-clockwise from outside
    idx.push_back(a); idx.push_back(b); idx.push_back(c);
}

void Mesh::computeNormals()
{
    n.assign(p.size(), V3(0, 0, 0));
    for (size_t i = 0; i + 2 < idx.size(); i += 3)
    {
        const V3 fn = cg::cross(p[idx[i + 1]] - p[idx[i]], p[idx[i + 2]] - p[idx[i]]);   // length = 2 x area
        n[idx[i]] += fn; n[idx[i + 1]] += fn; n[idx[i + 2]] += fn;
    }
    for (V3& v : n) v = cg::normalize(v);
}

void Mesh::draw() const
{
    if (list) { glCallList(list); return; }
    const bool col = !c.empty() && !shadowMode;
    const bool tex = !t.empty();
    glBegin(GL_TRIANGLES);
    for (unsigned i : idx)
    {
        if (col) glColor4f(c[i].r, c[i].g, c[i].b, c[i].a);
        if (tex) glTexCoord2f(t[i].x, t[i].y);
        glNormal3f(n[i].x, n[i].y, n[i].z);
        glVertex3f(p[i].x, p[i].y, p[i].z);
    }
    glEnd();
}

void Mesh::compile()
{
    if (list) return;
    const GLuint l = glGenLists(1);
    glNewList(l, GL_COMPILE);
    draw();
    glEndList();
    list = l;
}

Mesh meshBox()
{
    Mesh m;
    for (int axis = 0; axis < 3; axis++)
        for (int sg = -1; sg <= 1; sg += 2)
        {
            V3 nrm(0, 0, 0);
            (axis == 0 ? nrm.x : axis == 1 ? nrm.y : nrm.z) = (float)sg;
            unsigned v[4];
            for (int k = 0; k < 4; k++)
            {
                const float a = (k == 0 || k == 3) ? -0.5f : 0.5f, b = (k < 2) ? -0.5f : 0.5f;
                V3 q;
                if (axis == 0) q = V3(0.5f * sg, a, b);
                else if (axis == 1) q = V3(a, 0.5f * sg, b);
                else q = V3(a, b, 0.5f * sg);
                v[k] = m.add(q, nrm);                           // flat faces: one normal per face
                m.t.push_back(cg::V2((k == 1 || k == 2) ? 1.0f : 0.0f, k >= 2 ? 1.0f : 0.0f));   // (u, v) per corner
            }
            m.tri(v[0], v[1], v[2], nrm);
            m.tri(v[0], v[2], v[3], nrm);
        }
    return m;
}

// surface of revolution: the profile (r, y) is swept around the y axis
Mesh meshLathe(const std::vector<cg::V2>& prof, int slices, bool capBottom, bool capTop)
{
    Mesh m;
    const int np = (int)prof.size();
    std::vector<cg::V2> pn(np);                                  // 2D profile normals (outward)
    for (int i = 0; i < np; i++)
    {
        const cg::V2 a = prof[std::max(0, i - 1)], b = prof[std::min(np - 1, i + 1)];
        const float tx = b.x - a.x, ty = b.y - a.y, l = std::sqrt(tx * tx + ty * ty);
        pn[i] = l > 1e-9f ? cg::V2(ty / l, -tx / l) : cg::V2(1, 0);
    }
    for (int i = 0; i < np; i++)
        for (int j = 0; j <= slices; j++)
        {
            const float a = gfx::TAU * j / slices, c = std::cos(a), s = std::sin(a);
            m.add(V3(prof[i].x * c, prof[i].y, prof[i].x * s), V3(pn[i].x * c, pn[i].y, pn[i].x * s));
        }
    const int row = slices + 1;
    for (int i = 0; i + 1 < np; i++)
        for (int j = 0; j < slices; j++)
        {
            const unsigned a = i * row + j, b = i * row + j + 1, c = (i + 1) * row + j + 1, d = (i + 1) * row + j;
            const V3 out = m.n[a] + m.n[b] + m.n[c] + m.n[d];
            m.tri(a, b, c, out);
            m.tri(a, c, d, out);
        }
    auto cap = [&](const cg::V2& pr, float ny)
    {
        if (pr.x <= 1e-6f) return;
        const V3 nrm(0, ny, 0);
        const unsigned ctr = m.add(V3(0, pr.y, 0), nrm);
        const unsigned first = (unsigned)m.p.size();
        for (int j = 0; j <= slices; j++) { const float a = gfx::TAU * j / slices; m.add(V3(pr.x * std::cos(a), pr.y, pr.x * std::sin(a)), nrm); }
        for (int j = 0; j < slices; j++) m.tri(ctr, first + j, first + j + 1, nrm);
    };
    if (capBottom) cap(prof.front(), -1.0f);
    if (capTop)    cap(prof.back(), 1.0f);
    return m;
}

Mesh meshSphere(int slices, int stacks)
{
    std::vector<cg::V2> prof;
    for (int i = 0; i <= stacks; i++) { const float t = gfx::PI * i / stacks; prof.push_back(cg::V2(std::sin(t), -std::cos(t))); }
    Mesh m = meshLathe(prof, slices, false, false);
    for (size_t i = 0; i < m.p.size(); i++) m.n[i] = cg::normalize(m.p[i]);    // exact sphere normals
    return m;
}

Mesh meshTorus(float R, float r, int segs, int sides)
{
    Mesh m;
    for (int i = 0; i <= segs; i++)
        for (int j = 0; j <= sides; j++)
        {
            const float u = gfx::TAU * i / segs, v = gfx::TAU * j / sides;
            const V3 nrm(std::cos(v) * std::cos(u), std::sin(v), std::cos(v) * std::sin(u));
            m.add(V3((R + r * std::cos(v)) * std::cos(u), r * std::sin(v), (R + r * std::cos(v)) * std::sin(u)), nrm);
        }
    const int row = sides + 1;
    for (int i = 0; i < segs; i++)
        for (int j = 0; j < sides; j++)
        {
            const unsigned a = i * row + j, b = i * row + j + 1, c = (i + 1) * row + j + 1, d = (i + 1) * row + j;
            const V3 out = m.n[a] + m.n[c];
            m.tri(a, b, c, out);
            m.tri(a, c, d, out);
        }
    return m;
}

Mesh meshTerrain(const std::vector<float>& h, int size, float cell, float yScale,
                 const std::function<Color(float, float)>& colorAt)
{
    Mesh m;
    const float half = 0.5f * (size - 1) * cell;
    auto H = [&](int x, int z) { x = std::max(0, std::min(size - 1, x)); z = std::max(0, std::min(size - 1, z)); return h[(size_t)z * size + x] * yScale; };
    for (int z = 0; z < size; z++)
        for (int x = 0; x < size; x++)
        {
            // normal from central differences of the height field
            const V3 nrm = cg::normalize(V3(H(x - 1, z) - H(x + 1, z), 2.0f * cell, H(x, z - 1) - H(x, z + 1)));
            m.add(V3(x * cell - half, H(x, z), z * cell - half), nrm);
            m.c.push_back(colorAt(H(x, z), 1.0f - nrm.y));
        }
    const V3 up(0, 1, 0);
    for (int z = 0; z + 1 < size; z++)
        for (int x = 0; x + 1 < size; x++)
        {
            const unsigned a = z * size + x, b = a + 1, c = a + size + 1, d = a + size;
            m.tri(a, b, c, up);
            m.tri(a, c, d, up);
        }
    return m;
}

// ===========================================================================
// Ready-made shapes
// ===========================================================================
void color(const Color& c) { glColorC(c); }

void box(const V3& c, const V3& s)
{
    glPushMatrix(); glTranslatef(c.x, c.y, c.z); glScalef(s.x, s.y, s.z); unitBox.draw(); glPopMatrix();
}
void cylinder(const V3& b, float r, float h)
{
    glPushMatrix(); glTranslatef(b.x, b.y, b.z); glScalef(r, h, r); unitCyl.draw(); glPopMatrix();
}
void cone(const V3& b, float r, float h)
{
    glPushMatrix(); glTranslatef(b.x, b.y, b.z); glScalef(r, h, r); unitCone.draw(); glPopMatrix();
}
void sphere(const V3& c, float r)
{
    glPushMatrix(); glTranslatef(c.x, c.y, c.z); glScalef(r, r, r); unitSphere.draw(); glPopMatrix();
}
void torus(const V3& c, float R, float r)
{
    const int key = (int)std::lround(1000.0f * r / R);
    auto it = tori.find(key);
    if (it == tori.end())
    {
        Mesh t = meshTorus(1.0f, key / 1000.0f, 48, 12);
        t.compile();
        it = tori.emplace(key, t).first;
    }
    glPushMatrix(); glTranslatef(c.x, c.y, c.z); glScalef(R, R, R); it->second.draw(); glPopMatrix();
}
void beam(const V3& a, const V3& b, float r)
{
    const V3 d = b - a;
    const float L = cg::len(d);
    if (L < 1e-6f) return;
    const V3 dn = d / L, y(0, 1, 0);
    V3 axis = cg::cross(y, dn);
    float ang = std::acos(std::max(-1.0f, std::min(1.0f, cg::dot(y, dn))));
    if (cg::len(axis) < 1e-6f) axis = V3(1, 0, 0);                     // parallel to y (or opposite)
    glPushMatrix();
    glTranslatef(a.x, a.y, a.z);
    glRotatef(ang * 57.2957795f, axis.x, axis.y, axis.z);              // turn +y onto the beam direction
    glScalef(r, L, r);
    unitCyl.draw();
    glPopMatrix();
}

// ===========================================================================
// Textures + billboards
// ===========================================================================
GLuint makeTexture(int w, int h, const std::function<Color(int, int)>& texel)
{
    std::vector<unsigned char> px((size_t)w * h * 4);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            const Color c = texel(x, y);
            unsigned char* p = &px[((size_t)y * w + x) * 4];
            p[0] = (unsigned char)(255.0f * std::max(0.0f, std::min(1.0f, c.r)));
            p[1] = (unsigned char)(255.0f * std::max(0.0f, std::min(1.0f, c.g)));
            p[2] = (unsigned char)(255.0f * std::max(0.0f, std::min(1.0f, c.b)));
            p[3] = (unsigned char)(255.0f * std::max(0.0f, std::min(1.0f, c.a)));
        }
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);   // trilinear
    glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_TRUE);                       // mipmap pyramid
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}

void useTexture(GLuint id)
{
    if (shadowMode) return;
    if (id) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, id); glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE); }
    else    { glBindTexture(GL_TEXTURE_2D, 0); glDisable(GL_TEXTURE_2D); }
}

void texturedGround(float x0, float z0, float x1, float z1, float y, float uvScale, int steps)
{
    glNormal3f(0, 1, 0);
    for (int j = 0; j < steps; j++)
    {
        const float za = z0 + (z1 - z0) * j / steps, zb = z0 + (z1 - z0) * (j + 1) / steps;
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i <= steps; i++)
        {
            const float x = x0 + (x1 - x0) * i / steps;
            glTexCoord2f(x * uvScale, za * uvScale); glVertex3f(x, y, za);    // counter-clockwise seen from above
            glTexCoord2f(x * uvScale, zb * uvScale); glVertex3f(x, y, zb);
        }
        glEnd();
    }
}

V3 cameraRight() { return V3(V.at(0, 0), V.at(0, 1), V.at(0, 2)); }   // first row of the view matrix = u
V3 cameraUp()    { return V3(V.at(1, 0), V.at(1, 1), V.at(1, 2)); }   // second row = v

void billboard(const V3& c, float size, const Color& centre, const Color& edge)
{
    const V3 r = cameraRight() * size, u = cameraUp() * size;
    glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glDisable(GL_TEXTURE_2D);
    glDepthMask(GL_FALSE);                                    // transparent: test depth, do not write it
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(centre.r, centre.g, centre.b, centre.a);
    glVertex3f(c.x, c.y, c.z);
    glColor4f(edge.r, edge.g, edge.b, edge.a);
    for (int k = 0; k <= 16; k++)
    {
        const float a = gfx::TAU * k / 16.0f;
        const V3 p = c + r * std::cos(a) + u * std::sin(a);
        glVertex3f(p.x, p.y, p.z);
    }
    glEnd();
    glPopAttrib();
}

// ===========================================================================
// Planar shadows
// ===========================================================================
void shadowsBegin(const Sun& s, float groundY, float strength)
{
    V3 L = s.dir;
    L.y = std::max(L.y, 0.30f);                       // very low sun: keep shadows a sensible length
    L = cg::normalize(L);
    const Mat4 S = cg::planarShadow(0, 1, 0, -(groundY + 0.004f), L.x, L.y, L.z, 0.0f);
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT | GL_POLYGON_BIT);
    glPushMatrix();
    glMultMatrixf(S.m);                               // world -> squashed onto the ground
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);                          // the projection can flip the winding
    glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.0f, -1.0f);
    glClearStencil(0);
    glClear(GL_STENCIL_BUFFER_BIT);
    glEnable(GL_STENCIL_TEST);                        // darken every pixel only ONCE
    glStencilFunc(GL_EQUAL, 0, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_INCR);
    glColor4f(0.0f, 0.02f, 0.06f, strength * (1.0f - 0.6f * s.night));
    shadowMode = true;
}

bool inShadowPass() { return shadowMode; }

void shadowsEnd()
{
    shadowMode = false;
    glPopMatrix();
    glPopAttrib();
}

}   // namespace g3d
