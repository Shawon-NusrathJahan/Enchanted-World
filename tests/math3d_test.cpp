// math3d_test.cpp - headless checks of the 3D maths in cgmath3d.h (no window, no OpenGL)
#include "cgmath3d.h"

#include <cmath>
#include <cstdio>

using namespace cg;

static int failures = 0;
#define CHECK(cond, msg) do { if (cond) std::printf("  ok:   %s\n", msg); else { std::printf("  FAIL: %s\n", msg); failures++; } } while (0)

static bool near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }
static bool near(const V3& a, const V3& b, float eps = 1e-4f) { return near(a.x, b.x, eps) && near(a.y, b.y, eps) && near(a.z, b.z, eps); }

int main()
{
    std::printf("== 1. vectors ==\n");
    CHECK(near(cross(V3(1, 0, 0), V3(0, 1, 0)), V3(0, 0, 1)), "x cross y = z (right-handed)");
    CHECK(near(len(normalize(V3(3, 4, 12))), 1.0f), "normalize gives unit length");

    std::printf("== 2. transformations ==\n");
    CHECK(near(Mat4::rotateY(1.5707963f).point(V3(1, 0, 0)), V3(0, 0, -1)), "rotateY(90) turns +x into -z");
    CHECK(near(Mat4::rotate(0.7f, V3(0, 0, 1)).point(V3(1, 2, 3)), Mat4::rotateZ(0.7f).point(V3(1, 2, 3))), "Rodrigues about z = rotateZ");
    const Mat4 M = Mat4::translate(1, 2, 3) * Mat4::rotate(0.9f, V3(1, 1, 0)) * Mat4::scale(2, 3, 0.5f);
    const Mat4 I = M * M.inverse();
    bool ident = true;
    for (int i = 0; i < 16; i++) ident = ident && near(I.m[i], (i % 5 == 0) ? 1.0f : 0.0f, 1e-4f);
    CHECK(ident, "M * inverse(M) = identity");
    CHECK(near(Mat4::translate(5, 0, 0).dir(V3(1, 0, 0)), V3(1, 0, 0)), "directions ignore translation");

    std::printf("== 3. viewing + projection ==\n");
    const V3 eye(3, 4, 5), target(0, 1, 0);
    const Mat4 V = lookAt(eye, target, V3(0, 1, 0));
    CHECK(near(V.point(eye), V3(0, 0, 0)), "lookAt moves the eye to the origin");
    const V3 t = V.point(target);
    CHECK(near(t.x, 0) && near(t.y, 0) && t.z < 0, "the target lies straight ahead, on -z");
    const Mat4 P = perspective(1.0f, 16.0f / 9.0f, 0.5f, 100.0f);
    CHECK(near(P.point(V3(0, 0, -0.5f)).z, -1.0f), "near plane -> NDC z = -1");
    CHECK(near(P.point(V3(0, 0, -100.0f)).z, 1.0f, 1e-3f), "far plane -> NDC z = +1");
    const float y1 = P.point(V3(0, 1, -2)).y, y2 = P.point(V3(0, 1, -4)).y;
    CHECK(near(y1, 2.0f * y2), "perspective: twice as far looks half as big");
    const Mat4 O = orthographic(-2, 2, -1, 1, 1, 10);
    CHECK(near(O.point(V3(0, 1, -2)).y, O.point(V3(0, 1, -9)).y), "orthographic: size does not change with distance");

    std::printf("== 4. frustum culling ==\n");
    const Frustum F = Frustum::fromMatrix(P * V);
    CHECK(F.sphereVisible(target, 0.1f), "an object in front of the camera is visible");
    CHECK(!F.sphereVisible(eye + (eye - target), 0.1f), "an object behind the camera is culled");
    CHECK(!F.boxVisible(V3(200, 0, 0), V3(201, 1, 1)), "a box far to the side is culled");

    std::printf("== 5. picking rays ==\n");
    const Ray r = rayFromScreen(P, V, 0.0f, 0.0f);
    CHECK(near(normalize(target - eye), r.d, 1e-3f), "the centre pixel's ray points at the look-at target");
    CHECK(near(raySphere(Ray{V3(0, 0, 0), V3(0, 0, -1)}, V3(0, 0, -5), 1.0f), 4.0f), "ray-sphere hits the front surface");
    CHECK(near(rayPlane(Ray{V3(0, 5, 0), V3(0, -1, 0)}, V3(0, 1, 0), 0.0f), 5.0f), "ray-plane hits the ground");
    CHECK(near(rayBox(Ray{V3(-5, 0.5f, 0.5f), V3(1, 0, 0)}, V3(0, 0, 0), V3(1, 1, 1)), 5.0f), "ray-box (slab) entry distance");
    CHECK(rayBox(Ray{V3(-5, 3, 0.5f), V3(1, 0, 0)}, V3(0, 0, 0), V3(1, 1, 1)) < 0, "ray-box miss");

    std::printf("== 6. planar shadow ==\n");
    const Mat4 S = planarShadow(0, 1, 0, 0, 1, 2, 0, 0);    // ground y = 0, light direction (1,2,0)
    const V3 sp = S.point(V3(0, 2, 0));
    CHECK(near(sp.y, 0.0f) && near(sp.x, -1.0f), "a point 2 up is squashed onto the ground, away from the light");

    std::printf("== 7. diamond-square terrain ==\n");
    const std::vector<float> h1 = diamondSquare(5, 1.0f, 7u), h2 = diamondSquare(5, 1.0f, 7u);
    CHECK(h1.size() == 33u * 33u, "grid is (2^n + 1)^2");
    CHECK(h1 == h2, "same seed -> same terrain (deterministic)");
    float mn = 9, mx = -9;
    for (float v : h1) { mn = std::min(mn, v); mx = std::max(mx, v); }
    CHECK(mn > -3.0f && mx < 3.0f && mx - mn > 0.2f, "heights are bounded but not flat");
    CHECK(near(bilinear(h1, 33, 4.0f, 7.0f), h1[7 * 33 + 4]), "bilinear = grid value on grid points");

    std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL TESTS PASSED (0 failures)\n", failures);
    return failures ? 1 : 0;
}
