// cgmath3d.h - 3D computer-graphics mathematics (header only, no OpenGL)
//
//   V3                   3D vectors: dot, cross, length, normalise
//   Mat4                 4x4 homogeneous matrices, COLUMN-MAJOR (same memory layout OpenGL
//                        expects in glLoadMatrixf / glMultMatrixf):
//                          translate, scale, rotateX/Y/Z, rotate about any axis (Rodrigues),
//                          composition, general inverse (cofactors), point / direction transform
//   perspective          perspective projection (symmetric frustum, like gluPerspective)
//   orthographic         parallel (orthographic) projection
//   lookAt               viewing transformation: world -> camera coordinates (u, v, n basis)
//   planarShadow         projects geometry onto a plane away from a light (planar shadows)
//   Frustum              6 clipping planes extracted from projection*view (Gribb-Hartmann),
//                        sphere / box tests for view-frustum culling
//   Ray                  picking ray through a pixel (inverse projection*view = unprojection),
//                        ray-plane, ray-sphere, ray-AABB (slab method) intersection
//   diamondSquare        2D fractal heightmap (Fournier-Fussell-Carpenter, extended from the
//                        1D midpoint displacement in cgmath.h) for 3D terrain
//   bilinear             height of a heightmap at any point (bilinear interpolation)
//   catmullRom3 / Path3  Catmull-Rom spline through 3D control points + arc-length table
//                        (constant-speed camera flights)
//   reflectPlane         mirror reflection matrix about a plane (hall of mirrors)
//   conicalAngle         chair-swing physics: tan(theta) = w^2 r / g

#ifndef CGMATH3D_H
#define CGMATH3D_H

#include "cgmath.h"

#include <cmath>
#include <cstdint>
#include <vector>

namespace cg
{

// ----------------------------------------------------------------------------
// 3D vector
// ----------------------------------------------------------------------------
struct V3
{
    float x = 0, y = 0, z = 0;
    V3() = default;
    V3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    V3 operator+(const V3& o) const { return V3(x + o.x, y + o.y, z + o.z); }
    V3 operator-(const V3& o) const { return V3(x - o.x, y - o.y, z - o.z); }
    V3 operator*(float k) const { return V3(x * k, y * k, z * k); }
    V3 operator/(float k) const { return V3(x / k, y / k, z / k); }
    V3 operator-() const { return V3(-x, -y, -z); }
    V3& operator+=(const V3& o) { x += o.x; y += o.y; z += o.z; return *this; }
};
inline float dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3    cross(const V3& a, const V3& b) { return V3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
inline float len(const V3& a) { return std::sqrt(dot(a, a)); }
inline V3    normalize(const V3& a) { const float l = len(a); return l > 1e-9f ? a / l : V3(0, 0, 0); }
inline V3    lerp(const V3& a, const V3& b, float t) { return a + (b - a) * t; }

// ----------------------------------------------------------------------------
// 4x4 homogeneous matrix, column-major:  element (row r, column c) = m[c * 4 + r]
//   | m0 m4 m8  m12 |      p' = M * [x y z 1]^T
//   | m1 m5 m9  m13 |      (m12, m13, m14) = translation
//   | m2 m6 m10 m14 |
//   | m3 m7 m11 m15 |
// ----------------------------------------------------------------------------
struct Mat4
{
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

    float& at(int r, int c)       { return m[c * 4 + r]; }
    float  at(int r, int c) const { return m[c * 4 + r]; }

    static Mat4 identity() { return Mat4(); }
    static Mat4 translate(float x, float y, float z) { Mat4 r; r.m[12] = x; r.m[13] = y; r.m[14] = z; return r; }
    static Mat4 translate(const V3& t) { return translate(t.x, t.y, t.z); }
    static Mat4 scale(float x, float y, float z) { Mat4 r; r.m[0] = x; r.m[5] = y; r.m[10] = z; return r; }
    static Mat4 rotateX(float a) { Mat4 r; const float c = std::cos(a), s = std::sin(a); r.at(1, 1) = c; r.at(1, 2) = -s; r.at(2, 1) = s; r.at(2, 2) = c; return r; }
    static Mat4 rotateY(float a) { Mat4 r; const float c = std::cos(a), s = std::sin(a); r.at(0, 0) = c; r.at(0, 2) = s; r.at(2, 0) = -s; r.at(2, 2) = c; return r; }
    static Mat4 rotateZ(float a) { Mat4 r; const float c = std::cos(a), s = std::sin(a); r.at(0, 0) = c; r.at(0, 1) = -s; r.at(1, 0) = s; r.at(1, 1) = c; return r; }

    // rotation by angle a about the unit axis k (Rodrigues):  R = c I + (1 - c) k k^T + s [k]x
    static Mat4 rotate(float a, V3 k)
    {
        k = normalize(k);
        const float c = std::cos(a), s = std::sin(a), t = 1.0f - c;
        Mat4 r;
        r.at(0, 0) = c + t * k.x * k.x;       r.at(0, 1) = t * k.x * k.y - s * k.z; r.at(0, 2) = t * k.x * k.z + s * k.y;
        r.at(1, 0) = t * k.y * k.x + s * k.z; r.at(1, 1) = c + t * k.y * k.y;       r.at(1, 2) = t * k.y * k.z - s * k.x;
        r.at(2, 0) = t * k.z * k.x - s * k.y; r.at(2, 1) = t * k.z * k.y + s * k.x; r.at(2, 2) = c + t * k.z * k.z;
        return r;
    }

    Mat4 operator*(const Mat4& b) const               // composition: (A*B) p = A (B p)
    {
        Mat4 r;
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++)
            {
                float v = 0;
                for (int k = 0; k < 4; k++) v += at(i, k) * b.at(k, j);
                r.at(i, j) = v;
            }
        return r;
    }

    // full homogeneous transform with the perspective divide (w)
    V3 point(const V3& p) const
    {
        const float x = at(0, 0) * p.x + at(0, 1) * p.y + at(0, 2) * p.z + at(0, 3);
        const float y = at(1, 0) * p.x + at(1, 1) * p.y + at(1, 2) * p.z + at(1, 3);
        const float z = at(2, 0) * p.x + at(2, 1) * p.y + at(2, 2) * p.z + at(2, 3);
        const float w = at(3, 0) * p.x + at(3, 1) * p.y + at(3, 2) * p.z + at(3, 3);
        return std::fabs(w) > 1e-12f ? V3(x / w, y / w, z / w) : V3(x, y, z);
    }
    V3 dir(const V3& d) const                            // directions ignore the translation
    {
        return V3(at(0, 0) * d.x + at(0, 1) * d.y + at(0, 2) * d.z,
                  at(1, 0) * d.x + at(1, 1) * d.y + at(1, 2) * d.z,
                  at(2, 0) * d.x + at(2, 1) * d.y + at(2, 2) * d.z);
    }

    // general inverse by cofactor expansion (adjugate / determinant); identity if singular
    Mat4 inverse() const
    {
        const float* a = m;
        float inv[16];
        inv[0]  =  a[5] * a[10] * a[15] - a[5] * a[11] * a[14] - a[9] * a[6] * a[15] + a[9] * a[7] * a[14] + a[13] * a[6] * a[11] - a[13] * a[7] * a[10];
        inv[4]  = -a[4] * a[10] * a[15] + a[4] * a[11] * a[14] + a[8] * a[6] * a[15] - a[8] * a[7] * a[14] - a[12] * a[6] * a[11] + a[12] * a[7] * a[10];
        inv[8]  =  a[4] * a[9]  * a[15] - a[4] * a[11] * a[13] - a[8] * a[5] * a[15] + a[8] * a[7] * a[13] + a[12] * a[5] * a[11] - a[12] * a[7] * a[9];
        inv[12] = -a[4] * a[9]  * a[14] + a[4] * a[10] * a[13] + a[8] * a[5] * a[14] - a[8] * a[6] * a[13] - a[12] * a[5] * a[10] + a[12] * a[6] * a[9];
        inv[1]  = -a[1] * a[10] * a[15] + a[1] * a[11] * a[14] + a[9] * a[2] * a[15] - a[9] * a[3] * a[14] - a[13] * a[2] * a[11] + a[13] * a[3] * a[10];
        inv[5]  =  a[0] * a[10] * a[15] - a[0] * a[11] * a[14] - a[8] * a[2] * a[15] + a[8] * a[3] * a[14] + a[12] * a[2] * a[11] - a[12] * a[3] * a[10];
        inv[9]  = -a[0] * a[9]  * a[15] + a[0] * a[11] * a[13] + a[8] * a[1] * a[15] - a[8] * a[3] * a[13] - a[12] * a[1] * a[11] + a[12] * a[3] * a[9];
        inv[13] =  a[0] * a[9]  * a[14] - a[0] * a[10] * a[13] - a[8] * a[1] * a[14] + a[8] * a[2] * a[13] + a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
        inv[2]  =  a[1] * a[6]  * a[15] - a[1] * a[7]  * a[14] - a[5] * a[2] * a[15] + a[5] * a[3] * a[14] + a[13] * a[2] * a[7]  - a[13] * a[3] * a[6];
        inv[6]  = -a[0] * a[6]  * a[15] + a[0] * a[7]  * a[14] + a[4] * a[2] * a[15] - a[4] * a[3] * a[14] - a[12] * a[2] * a[7]  + a[12] * a[3] * a[6];
        inv[10] =  a[0] * a[5]  * a[15] - a[0] * a[7]  * a[13] - a[4] * a[1] * a[15] + a[4] * a[3] * a[13] + a[12] * a[1] * a[7]  - a[12] * a[3] * a[5];
        inv[14] = -a[0] * a[5]  * a[14] + a[0] * a[6]  * a[13] + a[4] * a[1] * a[14] - a[4] * a[2] * a[13] - a[12] * a[1] * a[6]  + a[12] * a[2] * a[5];
        inv[3]  = -a[1] * a[6]  * a[11] + a[1] * a[7]  * a[10] + a[5] * a[2] * a[11] - a[5] * a[3] * a[10] - a[9]  * a[2] * a[7]  + a[9]  * a[3] * a[6];
        inv[7]  =  a[0] * a[6]  * a[11] - a[0] * a[7]  * a[10] - a[4] * a[2] * a[11] + a[4] * a[3] * a[10] + a[8]  * a[2] * a[7]  - a[8]  * a[3] * a[6];
        inv[11] = -a[0] * a[5]  * a[11] + a[0] * a[7]  * a[9]  + a[4] * a[1] * a[11] - a[4] * a[3] * a[9]  - a[8]  * a[1] * a[7]  + a[8]  * a[3] * a[5];
        inv[15] =  a[0] * a[5]  * a[10] - a[0] * a[6]  * a[9]  - a[4] * a[1] * a[10] + a[4] * a[2] * a[9]  + a[8]  * a[1] * a[6]  - a[8]  * a[2] * a[5];
        const float det = a[0] * inv[0] + a[1] * inv[4] + a[2] * inv[8] + a[3] * inv[12];
        Mat4 r;
        if (std::fabs(det) < 1e-12f) return r;
        for (int i = 0; i < 16; i++) r.m[i] = inv[i] / det;
        return r;
    }
};

// ----------------------------------------------------------------------------
// Projections (camera coordinates -> clip coordinates). The camera looks down -z.
// After the divide by w, the visible volume becomes the cube [-1, 1]^3 (normalised
// device coordinates): near plane -> z = -1, far plane -> z = +1.
// ----------------------------------------------------------------------------
// perspective: fovy = vertical field of view (radians), aspect = width / height
//   | f/aspect 0  0            0           |      f = 1 / tan(fovy / 2)
//   | 0        f  0            0           |
//   | 0        0  (F+N)/(N-F)  2FN/(N-F)   |
//   | 0        0  -1           0           |      w = -z  ->  farther points shrink
inline Mat4 perspective(float fovy, float aspect, float zNear, float zFar)
{
    const float f = 1.0f / std::tan(fovy * 0.5f);
    Mat4 r;
    r.at(0, 0) = f / aspect;
    r.at(1, 1) = f;
    r.at(2, 2) = (zFar + zNear) / (zNear - zFar);
    r.at(2, 3) = 2.0f * zFar * zNear / (zNear - zFar);
    r.at(3, 2) = -1.0f;
    r.at(3, 3) = 0.0f;
    return r;
}

// orthographic (parallel) projection of the box [l, r] x [b, t] x [-n, -f]
inline Mat4 orthographic(float l, float r, float b, float t, float n, float f)
{
    Mat4 o;
    o.at(0, 0) = 2.0f / (r - l); o.at(0, 3) = -(r + l) / (r - l);
    o.at(1, 1) = 2.0f / (t - b); o.at(1, 3) = -(t + b) / (t - b);
    o.at(2, 2) = -2.0f / (f - n); o.at(2, 3) = -(f + n) / (f - n);
    return o;
}

// viewing transformation: camera at `eye` looking at `target`.
//   n = normalize(eye - target)  (camera looks along -n)
//   u = normalize(up x n)        (camera right)
//   v = n x u                    (camera up)
// V = R * T(-eye), where the rows of R are u, v, n
inline Mat4 lookAt(const V3& eye, const V3& target, const V3& up)
{
    const V3 n = normalize(eye - target);
    const V3 u = normalize(cross(up, n));
    const V3 v = cross(n, u);
    Mat4 r;
    r.at(0, 0) = u.x; r.at(0, 1) = u.y; r.at(0, 2) = u.z; r.at(0, 3) = -dot(u, eye);
    r.at(1, 0) = v.x; r.at(1, 1) = v.y; r.at(1, 2) = v.z; r.at(1, 3) = -dot(v, eye);
    r.at(2, 0) = n.x; r.at(2, 1) = n.y; r.at(2, 2) = n.z; r.at(2, 3) = -dot(n, eye);
    return r;
}

// planar shadow: squashes geometry onto the plane  a x + b y + c z + d = 0  as seen from the
// light L = (lx, ly, lz, lw)  (lw = 0: directional light, lw = 1: point light).
//   S = (P . L) I - L P^T        (P = plane coefficients)
inline Mat4 planarShadow(float a, float b, float c, float d, float lx, float ly, float lz, float lw)
{
    const float P[4] = {a, b, c, d}, L[4] = {lx, ly, lz, lw};
    const float dt = a * lx + b * ly + c * lz + d * lw;
    Mat4 s;
    for (int r = 0; r < 4; r++)
        for (int col = 0; col < 4; col++)
            s.at(r, col) = (r == col ? dt : 0.0f) - L[r] * P[col];
    return s;
}

// ----------------------------------------------------------------------------
// View-frustum culling: the 6 planes of the view volume, read straight from the rows of
// M = projection * view (Gribb & Hartmann). A plane (a, b, c, d) keeps points with
// a x + b y + c z + d >= 0.
// ----------------------------------------------------------------------------
struct Frustum
{
    float p[6][4];   // left, right, bottom, top, near, far

    static Frustum fromMatrix(const Mat4& M)
    {
        Frustum f;
        for (int i = 0; i < 3; i++)
            for (int s = 0; s < 2; s++)
            {
                float* q = f.p[i * 2 + s];
                const float sg = s == 0 ? 1.0f : -1.0f;      // row4 + row_i  /  row4 - row_i
                for (int k = 0; k < 4; k++) q[k] = M.at(3, k) + sg * M.at(i, k);
                const float l = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
                for (int k = 0; k < 4; k++) q[k] /= l;
            }
        return f;
    }
    bool sphereVisible(const V3& c, float r) const
    {
        for (const auto& q : p) if (q[0] * c.x + q[1] * c.y + q[2] * c.z + q[3] < -r) return false;
        return true;
    }
    bool boxVisible(const V3& mn, const V3& mx) const    // AABB: test the corner farthest along each normal
    {
        for (const auto& q : p)
        {
            const V3 v(q[0] >= 0 ? mx.x : mn.x, q[1] >= 0 ? mx.y : mn.y, q[2] >= 0 ? mx.z : mn.z);
            if (q[0] * v.x + q[1] * v.y + q[2] * v.z + q[3] < 0) return false;
        }
        return true;
    }
};

// ----------------------------------------------------------------------------
// Picking: a ray from the camera through a point on the screen.
// ndc = normalised device coordinates of the mouse (-1..1). Unproject the near and far points
// with the inverse of (projection * view); the ray runs from one to the other.
// ----------------------------------------------------------------------------
struct Ray { V3 o, d; V3 at(float t) const { return o + d * t; } };

inline Ray rayFromScreen(const Mat4& proj, const Mat4& view, float ndcX, float ndcY)
{
    const Mat4 inv = (proj * view).inverse();
    const V3 a = inv.point(V3(ndcX, ndcY, -1.0f)), b = inv.point(V3(ndcX, ndcY, 1.0f));
    return Ray{a, normalize(b - a)};
}
// ray vs plane n.p + d = 0 ; returns t (< 0 = no hit)
inline float rayPlane(const Ray& r, const V3& n, float d)
{
    const float den = dot(n, r.d);
    if (std::fabs(den) < 1e-9f) return -1.0f;
    return -(dot(n, r.o) + d) / den;
}
// ray vs sphere: solve |o + t d - c|^2 = R^2 (quadratic); nearest t >= 0, or -1
inline float raySphere(const Ray& r, const V3& c, float R)
{
    const V3 oc = r.o - c;
    const float b = dot(oc, r.d), cc = dot(oc, oc) - R * R, disc = b * b - cc;
    if (disc < 0) return -1.0f;
    const float s = std::sqrt(disc), t0 = -b - s, t1 = -b + s;
    return t0 >= 0 ? t0 : (t1 >= 0 ? t1 : -1.0f);
}
// ray vs axis-aligned box (slab method); nearest t >= 0, or -1
inline float rayBox(const Ray& r, const V3& mn, const V3& mx)
{
    float t0 = 0.0f, t1 = 1e30f;
    const float o[3] = {r.o.x, r.o.y, r.o.z}, d[3] = {r.d.x, r.d.y, r.d.z};
    const float lo[3] = {mn.x, mn.y, mn.z}, hi[3] = {mx.x, mx.y, mx.z};
    for (int i = 0; i < 3; i++)
    {
        if (std::fabs(d[i]) < 1e-12f) { if (o[i] < lo[i] || o[i] > hi[i]) return -1.0f; continue; }
        float a = (lo[i] - o[i]) / d[i], b = (hi[i] - o[i]) / d[i];
        if (a > b) std::swap(a, b);
        t0 = std::max(t0, a); t1 = std::min(t1, b);
        if (t0 > t1) return -1.0f;
    }
    return t0;
}

// ----------------------------------------------------------------------------
// Diamond-square: fractal heightmap on a (2^n + 1)^2 grid.
//   diamond step: centre of each square = average of its 4 corners + random offset
//   square step : centre of each edge   = average of its 4 neighbours + random offset
// The random range shrinks by 2^-roughness every level (same idea as midpointDisplacement).
// Returned row-major, h[z * size + x], values roughly in [-1, 1].
// ----------------------------------------------------------------------------
inline std::vector<float> diamondSquare(int n, float roughness, uint32_t seed)
{
    const int size = (1 << n) + 1;
    std::vector<float> h((size_t)size * size, 0.0f);
    uint32_t cnt = 0;
    auto rnd = [&](float range) { return (hashU(seed * 7919u + (cnt++)) * 2.0f - 1.0f) * range; };
    auto H = [&](int x, int z) -> float& { return h[(size_t)z * size + x]; };
    H(0, 0) = rnd(1); H(size - 1, 0) = rnd(1); H(0, size - 1) = rnd(1); H(size - 1, size - 1) = rnd(1);
    float range = 1.0f;
    const float k = std::pow(2.0f, -roughness);
    for (int step = size - 1; step > 1; step /= 2)
    {
        const int half = step / 2;
        for (int z = half; z < size; z += step)                       // diamond step
            for (int x = half; x < size; x += step)
                H(x, z) = 0.25f * (H(x - half, z - half) + H(x + half, z - half) + H(x - half, z + half) + H(x + half, z + half)) + rnd(range);
        for (int z = 0; z < size; z += half)                          // square step
            for (int x = (z / half) % 2 == 0 ? half : 0; x < size; x += step)
            {
                float sum = 0; int c = 0;
                if (x - half >= 0)   { sum += H(x - half, z); c++; }
                if (x + half < size) { sum += H(x + half, z); c++; }
                if (z - half >= 0)   { sum += H(x, z - half); c++; }
                if (z + half < size) { sum += H(x, z + half); c++; }
                H(x, z) = sum / c + rnd(range);
            }
        range *= k;
    }
    return h;
}

// height of a row-major grid at a fractional position (bilinear interpolation)
inline float bilinear(const std::vector<float>& h, int size, float fx, float fz)
{
    fx = std::max(0.0f, std::min((float)(size - 1) - 1e-4f, fx));
    fz = std::max(0.0f, std::min((float)(size - 1) - 1e-4f, fz));
    const int x0 = (int)fx, z0 = (int)fz;
    const float tx = fx - x0, tz = fz - z0;
    const float a = h[(size_t)z0 * size + x0], b = h[(size_t)z0 * size + x0 + 1];
    const float c = h[(size_t)(z0 + 1) * size + x0], d = h[(size_t)(z0 + 1) * size + x0 + 1];
    return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * tz;
}

// ----------------------------------------------------------------------------
// Catmull-Rom spline in 3D: passes THROUGH every control point (C1 continuous).
//   p(t) = 0.5 [ 2P1 + (-P0 + P2) t + (2P0 - 5P1 + 4P2 - P3) t^2 + (-P0 + 3P1 - 3P2 + P3) t^3 ]
// ----------------------------------------------------------------------------
inline V3 catmullRom3(const V3& p0, const V3& p1, const V3& p2, const V3& p3, float t)
{
    const float t2 = t * t, t3 = t2 * t;
    return (p1 * 2.0f + (p2 - p0) * t + (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * t2 + (p1 * 3.0f - p0 - p2 * 3.0f + p3) * t3) * 0.5f;
}

// a whole spline through a list of points, re-parameterised by arc length so that
// at(s) moves at constant speed (equal distance for equal steps of s)
struct Path3
{
    std::vector<V3>    pts;
    std::vector<float> table;          // cumulative length at u = i / (N - 1)
    static constexpr int N = 400;

    V3 atParam(float u) const          // u in [0, 1] across all segments (NOT constant speed)
    {
        const int segs = (int)pts.size() - 1;
        u = std::max(0.0f, std::min(1.0f, u)) * segs;
        const int i = std::min(segs - 1, (int)u);
        const float t = u - i;
        const V3& a = pts[std::max(0, i - 1)];
        const V3& d = pts[std::min(segs, i + 2)];
        return catmullRom3(a, pts[i], pts[i + 1], d, t);
    }
    void build()
    {
        table.assign(N, 0.0f);
        V3 prev = atParam(0.0f);
        for (int i = 1; i < N; i++) { const V3 p = atParam((float)i / (N - 1)); table[i] = table[i - 1] + len(p - prev); prev = p; }
    }
    float length() const { return table.empty() ? 0.0f : table.back(); }
    float paramAtDistance(float d) const   // binary search in the table + linear interpolation
    {
        d = std::max(0.0f, std::min(length(), d));
        int lo = 0, hi = N - 1;
        while (hi - lo > 1) { const int mid = (lo + hi) / 2; (table[mid] < d ? lo : hi) = mid; }
        const float seg = table[hi] - table[lo];
        const float f = seg > 1e-9f ? (d - table[lo]) / seg : 0.0f;
        return (lo + f) / (N - 1);
    }
    V3 at(float s01) const { return atParam(paramAtDistance(s01 * length())); }   // s01 = fraction of the length
};

// ----------------------------------------------------------------------------
// Reflection about the plane n.p + d = 0 (n unit):  R = I - 2 n n^T  (with translation -2 d n)
// Draw the scene with this matrix (and the winding flipped) to get the mirror image.
// ----------------------------------------------------------------------------
inline Mat4 reflectPlane(const V3& n, float d)
{
    Mat4 r;
    const float N3[3] = {n.x, n.y, n.z};
    for (int i = 0; i < 3; i++)
    {
        for (int j = 0; j < 3; j++) r.at(i, j) = (i == j ? 1.0f : 0.0f) - 2.0f * N3[i] * N3[j];
        r.at(i, 3) = -2.0f * d * N3[i];
    }
    return r;
}

// conical pendulum (chair swing): a chair on a chain spinning at w rad/s at radius r
// hangs out at the angle where gravity and the centripetal force balance: tan(theta) = w^2 r / g
inline float conicalAngle(float w, float r, float g = 9.81f) { return std::atan(w * w * r / g); }

}   // namespace cg

#endif
