// gfx3d.h - the 3D part of the renderer (OpenGL 2.1 fixed function, same as the 2D scenes)
//
// A 3D scene is drawn between g3d::begin(camera) and g3d::end(). In between:
//   - our OWN projection and viewing matrices (cgmath3d.h) are loaded with glLoadMatrixf
//     (no GLU), so every step of the 3D viewing pipeline is our code
//   - visible-surface detection: depth buffer (z-buffer) + back-face culling
//   - illumination: Phong reflection model of the fixed-function pipeline
//     (ambient + diffuse + specular), Gouraud or flat shading, a sun / moon that follows
//     the device clock (theme.cpp) and point lights (street lamps) with attenuation
//   - depth cueing: fog (linear or exponential-squared)
// After g3d::end() everything is back to the 2D state, so the HUD and buttons draw on top.
//
// Shapes are triangle meshes with per-vertex normals:
//   box, surfaces of revolution (lathe: cylinder, cone, sphere, any profile), torus,
//   heightmap terrain. Each unit shape is built once and compiled into a display list.
// Texture mapping: textures are generated procedurally in code (no image files), with
// mipmaps (GL_GENERATE_MIPMAP) and trilinear filtering; boxes carry (u, v) coordinates.
// Billboards (camera-facing quads) for clouds, glows and fireworks; spotlights for the circus.

#ifndef GFX3D_H
#define GFX3D_H

#include "cgmath3d.h"
#include "gfx.h"

#include <GL/glew.h>
#include <functional>
#include <vector>

namespace g3d
{
using cg::V3;
using gfx::Color;

// ---------------------------------------------------------------------------
// Camera + frame
// ---------------------------------------------------------------------------
struct Camera
{
    V3    eye{0, 2, 6}, target{0, 0, 0}, up{0, 1, 0};
    float fovy = 0.95f;          // vertical field of view (radians)
    float zNear = 0.1f, zFar = 300.0f;
    bool  ortho = false;         // parallel projection instead of perspective
    float orthoH = 6.0f;         // half height of the orthographic view volume
};

void begin(const Camera& cam);        // 3D on: matrices, depth buffer, culling, lighting
void end();                           // back to the 2D state of the rest of the program

const cg::Mat4&    proj();            // the matrices of the current frame (for picking / culling)
const cg::Mat4&    view();
const cg::Frustum& frustum();
cg::Ray mouseRay(float worldX, float worldY);   // 2D screen coords (x -W..W, y -1..1) -> 3D ray
bool    project(const V3& p, float& sx, float& sy);   // 3D point -> 2D screen coords (labels)

void setShading(bool smooth);         // Gouraud (smooth) or flat shading
void setCulling(bool on);             // back-face culling

// ---------------------------------------------------------------------------
// Light
// ---------------------------------------------------------------------------
struct Sun
{
    V3    dir{0.3f, 0.8f, 0.4f};      // direction TOWARD the light (unit)
    Color diffuse{1, 1, 1, 1}, ambient{0.3f, 0.3f, 0.35f, 1}, specular{0.6f, 0.6f, 0.6f, 1};
    float night = 0.0f;               // 0 day .. 1 night (moonlight)
};
Sun   sunFromClock();                 // from theme::localHour(): elevation, warmth, moon at night
void  applySun(const Sun& s);         // GL_LIGHT0, directional (w = 0)
void  pointLight(int i, const V3& pos, const Color& c, float quadAtten = 0.15f);   // i = 1..7
void  pointLightsOff();
void  material(float specular, float shininess);       // shininess = Phong exponent n
void  spotLight(int i, const V3& pos, const V3& dir, const Color& c, float cutoffDeg, float exponent);   // cone of light
void  emissive(const Color& c);                         // self-lit (bulbs, flames); emissive(black) = off
Color skyHorizon();                   // horizon colour of the current time of day (fog colour)
Color skyTop();

// ---------------------------------------------------------------------------
// Fog (depth cueing)
// ---------------------------------------------------------------------------
void fogLinear(const Color& c, float start, float end);
void fogExp2(const Color& c, float density);
void fogOff();

// ---------------------------------------------------------------------------
// Meshes
// ---------------------------------------------------------------------------
struct Mesh
{
    std::vector<V3>       p, n;       // positions, normals (one per vertex)
    std::vector<Color>    c;          // optional per-vertex colours (empty = current colour)
    std::vector<cg::V2>   t;          // optional texture coordinates (u, v)
    std::vector<unsigned> idx;        // triangles, counter-clockwise seen from outside
    GLuint list = 0;

    unsigned add(const V3& pos, const V3& nrm) { p.push_back(pos); n.push_back(nrm); return (unsigned)p.size() - 1; }
    // adds triangle a,b,c turned so it faces along `outward` (keeps back-face culling right)
    void tri(unsigned a, unsigned b, unsigned c, const V3& outward);
    void computeNormals();            // average of the adjacent face normals (for Gouraud shading)
    void draw() const;                // immediate mode, or the display list once compiled
    void compile();                   // record into a display list (geometry caching)
};

Mesh meshBox();                                                  // unit cube, centre at origin
Mesh meshLathe(const std::vector<cg::V2>& profile, int slices, bool capBottom, bool capTop);  // profile (r, y)
Mesh meshSphere(int slices, int stacks);                         // unit sphere
Mesh meshTorus(float R, float r, int segs, int sides);           // ring around the y axis
Mesh meshTerrain(const std::vector<float>& h, int size, float cell, float yScale,
                 const std::function<Color(float height, float slope)>& colorAt);   // centred on the origin

// ---------------------------------------------------------------------------
// Ready-made shapes (cached unit meshes, placed with glTranslate / glScale)
// ---------------------------------------------------------------------------
void color(const Color& c);                                      // plain glColor (lighting does the shading)
void box(const V3& centre, const V3& size);
void cylinder(const V3& base, float r, float h);                 // standing on `base`, along +y
void cone(const V3& base, float r, float h);
void sphere(const V3& centre, float r);
void torus(const V3& centre, float R, float r);                  // around the y axis
void beam(const V3& a, const V3& b, float r);                    // cylinder from a to b (spokes, poles)

// ---------------------------------------------------------------------------
// Textures (procedural) and billboards
// ---------------------------------------------------------------------------
GLuint makeTexture(int w, int h, const std::function<Color(int x, int y)>& texel);   // with mipmaps
void   useTexture(GLuint id);                            // 0 = texturing off
void   texturedGround(float x0, float z0, float x1, float z1, float y, float uvScale, int steps);   // tessellated, normal up
void   billboard(const V3& c, float size, const Color& centre, const Color& edge);   // round, faces the camera
V3     cameraRight();                                    // from the rows of the view matrix
V3     cameraUp();

// ---------------------------------------------------------------------------
// Planar shadows onto the ground plane y = groundY (darkened once per pixel with the stencil)
// ---------------------------------------------------------------------------
void shadowsBegin(const Sun& s, float groundY, float strength = 0.35f);
void shadowsEnd();
bool inShadowPass();                  // models skip their own glColor / textures while true

}   // namespace g3d

#endif
