// mosque.cpp - the village mosque: men's prayer hall and women's prayer hall (2D)
//
// CG techniques used here:
//  - hierarchical 2D skeletons (forward kinematics): hip -> thigh -> shin -> foot, hip -> torso ->
//    shoulder -> upper arm -> forearm, torso -> head. Each pose of salah is a set of joint angles.
//  - keyframe animation: the congregation moves through the poses of salah; between two keyframes
//    the joint angles are blended with smoothstep easing, and every follower lags the imam a little.
//    The key list is BUILT for each prayer: the right number of rak'ahs (Fajr 2, Dhuhr 4, Asr 4,
//    Maghrib 3, Isha 4), the first tashahhud after rak'ah 2, the final tashahhud and the salam.
//  - a timeline (a small state machine): before the prayer -> iqamah (everyone walks into the rows)
//    -> the congregation -> dhikr -> people go back to their places for the sunnah, nafl and Quran.
//  - a bilinear wall mapping: the mihrab arch is drawn flat in (u, v) and mapped onto the side wall
//    seen in perspective.
//  - perspective depth scale (people further back are smaller) and painter's order (back to front).
//  - additive blending for the lamp glows, the time-of-day tint and themed sky in the windows.

#include "mosque.h"

#include "gfx.h"
#include "theme.h"
#include "ui.h"
#include "cgmath.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace gfx;
using cg::V2;

namespace mosque
{
namespace
{

Side  side_ = Side::Men;
float clock_ = 0.0f;
Input mouse_;

// ---------------------------------------------------------------------------
// the skeleton: angles in radians, direction d(a) = (sin a, -cos a): 0 = down, PI/2 = forward, PI = up
// ---------------------------------------------------------------------------
struct Pose
{
    float hx, hy;            // hip position (height units, ground = 0)
    float thigh, shin;       // absolute angles of the leg segments
    float torso;             // absolute angle of the torso (PI = upright)
    float upper, fore;       // absolute angles of the arm segments
    float look;              // 0 profile, +1 face turned to us (salam right), -1 turned away (salam left)
    float finger;            // 0..1 the index finger raised (tashahhud)
    float stride = 0.0f;     // walking: the two legs swing apart by +-stride
};

const Pose STAND      = {0.00f, 0.50f, 0.00f, 0.00f, PI,          0.05f,  0.05f, 0, 0};
const Pose STAND_FOLD = {0.00f, 0.50f, 0.00f, 0.00f, PI,          0.25f,  2.00f, 0, 0};   // hands folded on the chest
const Pose RUKU       = {-0.03f, 0.50f, 0.06f, 0.06f, PI * 0.5f,  -0.75f, -0.75f, 0, 0};  // bowing, hands on the knees
const Pose SUJOOD     = {-0.02f, 0.30f, 0.25f, -PI * 0.5f, 1.02f, 0.30f,  PI * 0.5f, 0, 0}; // forehead on the floor
const Pose JALSA      = {-0.12f, 0.13f, 1.25f, -PI * 0.5f, PI - 0.08f, 0.25f, 1.45f, 0, 0}; // sitting on the heels
const Pose TASHAHHUD  = {-0.12f, 0.13f, 1.25f, -PI * 0.5f, PI - 0.08f, 0.25f, 1.45f, 0, 1};
const Pose SALAM_R    = {-0.12f, 0.13f, 1.25f, -PI * 0.5f, PI - 0.08f, 0.25f, 1.45f, 1, 0};
const Pose SALAM_L    = {-0.12f, 0.13f, 1.25f, -PI * 0.5f, PI - 0.08f, 0.25f, 1.45f, -1, 0};
const Pose SIT_READ   = {0.00f, 0.07f, 1.35f, -1.90f, PI - 0.25f, 0.60f,  1.70f, 0, 0};   // cross-legged, reading

Pose blend(const Pose& a, const Pose& b, float k)
{
    auto L = [k](float x, float y) { return x + (y - x) * k; };
    return Pose{L(a.hx, b.hx), L(a.hy, b.hy), L(a.thigh, b.thigh), L(a.shin, b.shin), L(a.torso, b.torso),
                L(a.upper, b.upper), L(a.fore, b.fore), L(a.look, b.look), L(a.finger, b.finger), L(a.stride, b.stride)};
}

// ---- the prayers ----
struct Prayer { const char* name; int fard, before, after; bool aloud; };
Prayer prayerOf(float h)
{
    if (h >= 4.5f && h < 9.0f)   return {"Fajr", 2, 2, 0, true};       // 2 sunnah before, 2 fard
    if (h >= 9.0f && h < 15.5f)  return {"Dhuhr", 4, 4, 2, false};    // 4 sunnah, 4 fard, 2 sunnah
    if (h >= 15.5f && h < 17.5f) return {"Asr", 4, 0, 0, false};      // 4 fard
    if (h >= 17.5f && h < 19.0f) return {"Maghrib", 3, 0, 2, true};   // 3 fard, 2 sunnah
    if (h >= 19.0f)              return {"Isha", 4, 0, 2, true};      // 4 fard, 2 sunnah (then witr)
    return {"Tahajjud", 0, 0, 0, false};                               // late night: voluntary prayer alone
}

struct Key { Pose pose; float hold; const char* say; int rakah; };
constexpr float MOVE = 0.9f;                              // seconds to move into each position

// the steps of n rak'ahs. full = in congregation (long recitation, the imam's words); otherwise a
// shorter prayer alone (sunnah / nafl)
std::vector<Key> buildSalah(int n, bool full)
{
    const float q12 = full ? 6.0f : 3.0f, q34 = full ? 4.0f : 2.0f, ruku = full ? 3.0f : 2.0f, up = full ? 1.6f : 1.0f;
    const float sj = full ? 2.6f : 1.8f, sit = full ? 1.6f : 1.0f;
    std::vector<Key> k;
    for (int r = 1; r <= n; r++)
    {
        k.push_back({STAND_FOLD, r <= 2 ? q12 : q34, "Allahu Akbar", r});               // takbir, Al-Fatiha (+ a surah in rak'ah 1-2)
        k.push_back({RUKU, ruku, "Allahu Akbar", r});
        k.push_back({STAND, up, "Sami' Allahu liman hamidah", r});
        k.push_back({SUJOOD, sj, "Allahu Akbar", r});
        k.push_back({JALSA, sit, "Allahu Akbar", r});
        k.push_back({SUJOOD, sj, "Allahu Akbar", r});
        if (r == 2 && n > 2) k.push_back({TASHAHHUD, full ? 4.0f : 2.0f, "Allahu Akbar", r});   // the first tashahhud, then stand up again
        if (r == n)
        {
            k.push_back({TASHAHHUD, full ? 6.0f : 3.0f, "Allahu Akbar", r});              // the final tashahhud
            k.push_back({SALAM_R, full ? 1.8f : 1.0f, "As-salamu alaikum wa rahmatullah", r});
            k.push_back({SALAM_L, full ? 1.8f : 1.0f, "As-salamu alaikum wa rahmatullah", r});
        }
    }
    return k;
}
float seqLength(const std::vector<Key>& k) { float s = 0; for (const Key& x : k) s += MOVE + x.hold; return s; }

// pose at time t of a key list that starts from `from` (before 0: `from`; after the end: the last pose)
Pose seqPose(const std::vector<Key>& K, float t, const Pose& from, const char** said = nullptr, float* since = nullptr, int* rakah = nullptr)
{
    if (said) *said = ""; if (since) *since = 99.0f; if (rakah) *rakah = 0;
    if (K.empty() || t < 0.0f) return from;
    for (size_t i = 0; i < K.size(); i++)
    {
        const float seg = MOVE + K[i].hold;
        if (t < seg)
        {
            if (said) *said = K[i].say;
            if (since) *since = t;
            if (rakah) *rakah = K[i].rakah;
            const Pose& prev = i == 0 ? from : K[i - 1].pose;
            if (t < MOVE) return blend(prev, K[i].pose, smoothstep(t / MOVE));
            return K[i].pose;
        }
        t -= seg;
    }
    return K.back().pose;
}

// ---------------------------------------------------------------------------
// people
// ---------------------------------------------------------------------------
struct Look
{
    Color dress, pants, skin, head;   // garment, trousers, skin, cap / hijab
    bool  woman = false, beard = false, kid = false;
};

V2   dirOf(float a) { return V2(std::sin(a), -std::cos(a)); }
void capsuleV(float x, float y0, float y1, float w) { thickLine(x, y0, x, y1, w); circle(x, y0, w * 0.5f, 10); circle(x, y1, w * 0.5f, 10); }
void capsule(const V2& a, const V2& b, float w) { thickLine(a.x, a.y, b.x, b.y, w); circle(a.x, a.y, w * 0.5f, 10); circle(b.x, b.y, w * 0.5f, 10); }

struct Box { float x0, y0, x1, y1; std::string label; };
std::vector<Box> boxes;

// a person in profile; (x, y) = the point on the floor under the hips, H = height, dir = -1 faces left
void drawPerson(float x, float y, float H, float dir, const Pose& p, const Look& lk, const std::string& label)
{
    auto W = [&](V2 v) { return V2(x + dir * v.x * H, y + v.y * H); };
    const V2 hip(p.hx, p.hy);
    const V2 knee = hip + dirOf(p.thigh) * 0.25f, ankle = knee + dirOf(p.shin) * 0.25f, toe = ankle + dirOf(p.shin + PI * 0.5f) * 0.075f;
    const V2 dT = dirOf(p.torso), shoulder = hip + dT * 0.27f, neck = hip + dT * 0.30f, headC = neck + dT * 0.085f;
    const V2 elbow = shoulder + dirOf(p.upper) * 0.15f, hand = elbow + dirOf(p.fore) * 0.14f;
    const V2 elbow2 = elbow + V2(-0.012f, 0.004f), hand2 = hand + V2(-0.015f, 0.004f);   // the far arm, a little behind

    // soft shadow on the carpet
    setColor(rgb(0, 0, 0, 0.16f)); ellipse(x + dir * (p.hx + 0.08f) * H, y + 0.005f, 0.24f * H, 0.03f * H, 18);

    const Color farDress = shade(lk.dress, 0.85f);
    // far arm
    setColor(lk.woman ? shade(lk.head, 0.85f) : farDress); capsule(W(shoulder), W(elbow2), 0.060f * H); capsule(W(elbow2), W(hand2), 0.054f * H);
    setColor(shade(lk.skin, 0.9f)); circle(W(hand2).x, W(hand2).y, 0.024f * H, 8);
    // legs: trousers for men (bare feet in the mosque), the long dress covers a woman's legs
    const Color legC = lk.woman ? lk.dress : lk.pants;
    for (int k = 0; k < 2; k++)
    {
        const V2 o(k == 0 ? -0.012f : 0.0f, 0);
        const float sg = k == 0 ? 1.0f : -1.0f;                             // walking: one leg forward, one back
        const V2 knee = hip + dirOf(p.thigh + sg * p.stride) * 0.25f;
        const V2 ankle = knee + dirOf(p.shin + sg * p.stride * 0.4f - std::fabs(p.stride) * 0.3f) * 0.25f;
        const V2 toe = ankle + dirOf(p.shin + PI * 0.5f) * 0.075f;
        setColor(k == 0 ? shade(legC, 0.85f) : legC);
        capsule(W(hip + o), W(knee + o), (lk.woman ? 0.14f : 0.090f) * H);
        capsule(W(knee + o), W(ankle + o), (lk.woman ? 0.13f : 0.080f) * H);
        setColor(lk.woman ? shade(lk.dress, 0.75f) : (k == 0 ? shade(lk.skin, 0.85f) : lk.skin));
        capsule(W(ankle + o), W(toe + o), 0.040f * H);
    }
    // body: kurta / thobe for men (down to the knees), the dress for women
    setColor(lk.dress);
    capsule(W(hip + dT * 0.03f), W(neck - dT * 0.045f), 0.175f * H);
    if (!lk.woman) capsule(W(hip), W(hip + dirOf(p.thigh) * 0.20f), 0.165f * H);       // the kurta's skirt over the thighs
    else
    {
        // the dress falls from the hips: a wide panel down to the ankles (or along the folded legs)
        const V2 mid = (knee + ankle) * 0.5f;
        capsule(W(hip), W(knee), 0.18f * H);
        capsule(W(knee), W(mid + V2(0, -0.02f)), 0.17f * H);
    }
    // head
    const V2 hc = W(headC);
    const float hr = 0.074f * H;
    if (lk.woman)
    {
        // prayer hijab (khimar): wraps the head and falls over the shoulders and back
        setColor(lk.head);
        capsule(W(neck + dT * 0.02f), W(hip + dT * 0.11f), 0.23f * H);
        circle(hc.x, hc.y, hr * 1.30f, 18);
    }
    setColor(lk.skin);
    if (lk.woman)
    {
        if (p.look > -0.5f) circle(hc.x + dir * hr * (p.look > 0.5f ? 0.0f : 0.40f) * (1.0f - std::fabs(p.look) * 0.0f), hc.y, hr * 0.78f, 14);   // the face in the hijab opening
    }
    else circle(hc.x, hc.y, hr, 16);
    // face details: an eye looking forward (profile), two eyes (turned to us), none (turned away)
    setColor(rgb(0.10f, 0.07f, 0.06f));
    const V2 f = dirOf(p.torso - PI * 0.5f * 1.0f);         // "forward" for the head (perpendicular to the torso)
    if (p.look > 0.5f) { circle(hc.x - 0.022f * H, hc.y + 0.01f * H, 0.008f * H, 6); circle(hc.x + 0.022f * H, hc.y + 0.01f * H, 0.008f * H, 6); }
    else if (p.look > -0.5f) circle(hc.x + dir * (-f.x) * hr * 0.55f + dT.x * 0.0f, hc.y + (-f.y) * hr * 0.55f * 0.0f + 0.012f * H, 0.009f * H, 6);
    if (!lk.woman)
    {
        if (lk.beard && p.look > -0.5f)
        {
            setColor(rgb(0.15f, 0.11f, 0.09f));
            circle(hc.x + dir * hr * (p.look > 0.5f ? 0.0f : 0.35f), hc.y - hr * 0.55f, hr * 0.55f, 12);
        }
        setColor(lk.head);                                     // the white tupi cap
        const V2 capC = W(headC + dT * 0.035f);
        ellipse(capC.x, capC.y, hr * 0.98f, hr * 0.55f, 14);
    }
    // near arm and hand (index finger raised in the tashahhud)
    setColor(lk.woman ? lk.head : lk.dress);
    capsule(W(shoulder), W(elbow), 0.062f * H); capsule(W(elbow), W(hand), 0.056f * H);
    setColor(lk.skin); circle(W(hand).x, W(hand).y, 0.026f * H, 8);
    if (p.finger > 0.5f) { const V2 a = W(hand), b = W(hand + V2(0.03f, 0.045f)); thickLine(a.x, a.y, b.x, b.y, 0.012f * H); }

    if (!label.empty()) boxes.push_back(Box{x - 0.22f * H, y, x + 0.22f * H, y + 0.95f * H, label});
}

// the rehal: a folding wooden Quran stand, with the open Quran on it (pages turn now and then)
void drawRehal(float x, float y, float H, float t, float dir)
{
    const float s = H;
    setColor(rgb(0.50f, 0.30f, 0.16f));
    thickLine(x - 0.09f * s, y, x + 0.09f * s, y + 0.17f * s, 0.022f * s);
    thickLine(x + 0.09f * s, y, x - 0.09f * s, y + 0.17f * s, 0.022f * s);
    // the open book: two pages in a shallow V facing the reader
    const float bx = x, by = y + 0.17f * s;
    setColor(rgb(0.10f, 0.42f, 0.28f));                       // green cover
    quad(bx - 0.13f * s, by + 0.035f * s, bx, by - 0.005f * s, bx + 0.13f * s, by + 0.035f * s, bx, by + 0.015f * s);
    setColor(rgb(0.98f, 0.95f, 0.86f));
    quad(bx - 0.12f * s, by + 0.045f * s, bx, by + 0.008f * s, bx, by + 0.03f * s, bx - 0.12f * s, by + 0.065f * s);
    quad(bx, by + 0.008f * s, bx + 0.12f * s, by + 0.045f * s, bx + 0.12f * s, by + 0.065f * s, bx, by + 0.03f * s);
    setColor(rgb(0.30f, 0.25f, 0.20f, 0.6f));                  // lines of text
    for (int i = 0; i < 3; i++)
    {
        const float k = 0.25f + i * 0.22f;
        thickLine(bx - 0.10f * s, by + (0.050f - 0.006f * i) * s + 0.0f, bx - 0.02f * s, by + (0.030f - 0.006f * i + 0.0f) * s + 0.006f * s * k, 0.004f * s);
        thickLine(bx + 0.02f * s, by + (0.030f - 0.006f * i) * s + 0.006f * s * k, bx + 0.10f * s, by + (0.050f - 0.006f * i) * s, 0.004f * s);
    }
    // a page turning: a page whose width shrinks to zero and grows on the other side (cos of its angle)
    const float u = std::fmod(t + x * 7.0f, 9.0f);
    if (u < 1.0f)
    {
        const float c = std::cos(u * PI) * dir;
        setColor(rgb(1.0f, 0.98f, 0.92f));
        quad(bx, by + 0.008f * s, bx + c * 0.12f * s, by + (0.045f + 0.03f * std::sin(u * PI)) * s, bx + c * 0.12f * s, by + (0.068f + 0.03f * std::sin(u * PI)) * s, bx, by + 0.03f * s);
    }
}

// ---------------------------------------------------------------------------
// the hall
// ---------------------------------------------------------------------------
constexpr float FLOOR_BACK = -0.30f;                 // where the floor meets the back wall
constexpr float WALL_X = -1.30f;                     // the qibla wall's far edge
float depthScale(float y) { return 1.0f - (y + 0.80f) * 0.55f; }

// a pointed (Islamic) arch: springing at height ys, width w, as a convex outline
std::vector<V2> archPath(float x, float y0, float ys, float w)
{
    std::vector<V2> v;
    const float r = 0.6f * w, a1 = std::acos(-1.0f / 6.0f);
    v.push_back(V2(x - w * 0.5f, y0));
    for (int i = 0; i <= 10; i++) { const float a = PI + (a1 - PI) * i / 10.0f; v.push_back(V2(x + 0.1f * w + r * std::cos(a), ys + r * std::sin(a))); }
    for (int i = 10; i >= 0; i--) { const float a = PI + (a1 - PI) * i / 10.0f; v.push_back(V2(x - 0.1f * w - r * std::cos(a), ys + r * std::sin(a))); }
    v.push_back(V2(x + w * 0.5f, y0));
    return v;
}
void fillPoly(const std::vector<V2>& v)
{
    V2 c(0, 0); for (const V2& p : v) c = c + p; c = c * (1.0f / v.size());
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(c.x, c.y);
    for (const V2& p : v) glVertex2f(p.x, p.y);
    glVertex2f(v[0].x, v[0].y);
    glEnd();
}
void outlinePoly(const std::vector<V2>& v, float w, bool closed)
{
    for (size_t i = 0; i + 1 < v.size(); i++) thickLine(v[i].x, v[i].y, v[i + 1].x, v[i + 1].y, w);
    if (closed) thickLine(v.back().x, v.back().y, v[0].x, v[0].y, w);
}

// the side (qibla) wall in perspective: (u, v) on the wall -> screen (a bilinear mapping)
V2 wallMap(float u, float v)
{
    const float x = -WORLD_W + (WALL_X + WORLD_W) * u;
    const float yFloor = -1.0f + (FLOOR_BACK + 1.0f) * u, yTop = 1.0f + (0.75f - 1.0f) * u;
    return V2(x, yFloor + (yTop - yFloor) * v);
}
std::vector<V2> mapToWall(const std::vector<V2>& uv) { std::vector<V2> v; for (const V2& p : uv) v.push_back(wallMap(p.x, p.y)); return v; }

void drawLamp(float x, float y, float t)
{
    setColor(rgb(0.55f, 0.45f, 0.25f)); thickLine(x, 1.0f, x, y + 0.06f, 0.006f);
    setColor(rgb(0.80f, 0.62f, 0.25f));
    quad(x - 0.035f, y + 0.06f, x + 0.035f, y + 0.06f, x + 0.05f, y, x - 0.05f, y);
    quad(x - 0.05f, y, x + 0.05f, y, x + 0.03f, y - 0.06f, x - 0.03f, y - 0.06f);
    setColor(rgb(1.0f, 0.88f, 0.55f)); rect(x - 0.03f, y - 0.035f, x + 0.03f, y + 0.035f);
    const float lit = 0.35f + 0.65f * theme::cur().windowsLit;
    const bool o = gfx::useTint; gfx::useTint = false;
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glow(x, y, 0.20f, rgb(1.0f, 0.80f, 0.45f, (0.18f + 0.02f * std::sin(t * 3.0f + x * 5.0f)) * lit), 30);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    gfx::useTint = o;
}

void drawHall(float t)
{
    const bool men = side_ == Side::Men;
    const Color wall = men ? rgb(0.95f, 0.92f, 0.84f) : rgb(0.96f, 0.91f, 0.90f);
    const Color accent = men ? rgb(0.08f, 0.40f, 0.30f) : rgb(0.45f, 0.28f, 0.52f);     // green (men) / plum (women)
    const Color gold = rgb(0.88f, 0.70f, 0.28f);

    // ---- back wall ----
    rectV(-WORLD_W, FLOOR_BACK, WORLD_W, 1.0f, wall, shade(wall, 0.92f));
    // tiled dado along the bottom of the wall
    setColor(accent); rect(-WORLD_W, FLOOR_BACK, WORLD_W, FLOOR_BACK + 0.14f);
    setColor(rgb(0.96f, 0.94f, 0.88f));
    for (float x = -WORLD_W + 0.04f; x < WORLD_W; x += 0.09f)
    {
        const float cy = FLOOR_BACK + 0.07f;
        quad(x, cy - 0.045f, x + 0.035f, cy, x, cy + 0.045f, x - 0.035f, cy);
    }
    setColor(gold); rect(-WORLD_W, FLOOR_BACK + 0.14f, WORLD_W, FLOOR_BACK + 0.155f);
    // arched windows showing the sky of this time of day
    const float winX[] = {-0.85f, -0.30f, 0.25f, 0.80f};
    for (float wx : winX)
    {
        std::vector<V2> a = archPath(wx, 0.02f, 0.36f, 0.30f);
        setColor(shade(wall, 0.80f)); fillPoly(archPath(wx, 0.0f, 0.36f, 0.36f));
        {
            const bool o = gfx::useTint; gfx::useTint = false;
            glBegin(GL_TRIANGLE_FAN);
            const Color top = theme::skyColor(rgb(0.35f, 0.60f, 0.92f), 0.9f), bot = theme::skyColor(rgb(0.75f, 0.88f, 0.98f), 0.1f);
            vtx(mix(top, bot, 0.5f), wx, 0.25f);
            for (const V2& p : a) vtx(mix(bot, top, (p.y - 0.02f) / 0.55f), p.x, p.y);
            vtx(bot, a[0].x, a[0].y);
            glEnd();
            if (theme::cur().starAlpha > 0.2f)
            {
                setColor(rgb(1, 1, 1, theme::cur().starAlpha));
                for (int i = 0; i < 4; i++) circle(wx - 0.10f + 0.065f * i, 0.30f + 0.12f * hash1(i + wx * 9.0f), 0.004f, 5);
            }
            gfx::useTint = o;
        }
        setColor(shade(wall, 0.55f));                                     // the window bars
        thickLine(wx, 0.02f, wx, 0.53f, 0.008f); thickLine(wx - 0.15f, 0.22f, wx + 0.15f, 0.22f, 0.008f);
        setColor(men ? rgb(0.20f, 0.55f, 0.45f, 0.6f) : rgb(0.70f, 0.45f, 0.70f, 0.6f));   // coloured glass in the arch
        fillPoly(archPath(wx, 0.40f, 0.40f, 0.18f));
        setColor(gold); outlinePoly(a, 0.010f, false);
    }
    // calligraphy band: a stylised, flowing gold pattern on the accent colour (not real text)
    setColor(accent); rect(-WORLD_W, 0.62f, WORLD_W, 0.72f);
    setColor(gold);
    for (float x = -1.25f; x < WORLD_W - 0.05f; x += 0.16f)
    {
        glBegin(GL_LINE_STRIP);
        for (int i = 0; i <= 12; i++) { const float u = i / 12.0f; glVertex2f(x + u * 0.13f, 0.67f + 0.025f * std::sin(u * 9.0f + x * 3.0f)); }
        glEnd();
        circle(x + 0.065f, 0.645f, 0.006f, 6); thickLine(x + 0.10f, 0.64f, x + 0.10f, 0.70f, 0.006f);
    }
    // ceiling with a row of small arches (muqarnas-like)
    rectV(-WORLD_W, 0.72f, WORLD_W, 1.0f, shade(wall, 0.85f), shade(wall, 0.7f));
    setColor(shade(wall, 0.75f));
    for (float x = -1.25f; x < WORLD_W; x += 0.14f) fillPoly(archPath(x, 0.72f, 0.74f, 0.12f));

    // bookshelf with copies of the Quran (right of the windows)
    {
        const float x0 = 1.02f, x1 = 1.38f, y0 = FLOOR_BACK + 0.16f, y1 = 0.42f;
        setColor(rgb(0.45f, 0.28f, 0.15f)); rect(x0, y0, x1, y1);
        setColor(rgb(0.30f, 0.18f, 0.10f)); rect(x0 + 0.02f, y0 + 0.02f, x1 - 0.02f, y1 - 0.02f);
        for (int r = 0; r < 3; r++)
        {
            const float sy = y0 + 0.03f + r * 0.13f;
            setColor(rgb(0.45f, 0.28f, 0.15f)); rect(x0, sy - 0.015f, x1, sy);
            for (int b = 0; b < 7; b++)
            {
                const float bx = x0 + 0.035f + b * 0.042f, h = 0.08f + 0.02f * hash1(b * 3.0f + r);
                const int c = (int)(hash1(b * 7.1f + r * 2.3f) * 3.0f);
                setColor(c == 0 ? rgb(0.10f, 0.42f, 0.28f) : c == 1 ? rgb(0.60f, 0.15f, 0.18f) : rgb(0.15f, 0.25f, 0.50f));
                rect(bx, sy, bx + 0.034f, sy + h);
                setColor(gold); rect(bx + 0.006f, sy + h * 0.55f, bx + 0.028f, sy + h * 0.62f);
            }
        }
    }

    // ---- the entrance of this hall (its own door, on its own side of the mosque) ----
    {
        const float dx = 1.58f;
        setColor(shade(wall, 0.80f)); fillPoly(archPath(dx, FLOOR_BACK, 0.20f, 0.34f));
        setColor(rgb(0.40f, 0.25f, 0.14f)); fillPoly(archPath(dx, FLOOR_BACK, 0.20f, 0.28f));
        setColor(rgb(0.30f, 0.18f, 0.10f)); rect(dx - 0.003f, FLOOR_BACK, dx + 0.003f, 0.30f);
        setColor(gold); circle(dx - 0.03f, FLOOR_BACK + 0.22f, 0.010f, 8); circle(dx + 0.03f, FLOOR_BACK + 0.22f, 0.010f, 8);
        // a little sign above the door: a man with a cap / a woman in a hijab
        const float sy = 0.48f;
        setColor(accent); rect(dx - 0.07f, sy - 0.06f, dx + 0.07f, sy + 0.06f);
        setColor(rgb(1, 1, 1));
        circle(dx, sy + 0.025f, 0.016f, 10);
        if (men) { quad(dx - 0.025f, sy - 0.045f, dx + 0.025f, sy - 0.045f, dx + 0.02f, sy + 0.005f, dx - 0.02f, sy + 0.005f); rect(dx - 0.017f, sy + 0.035f, dx + 0.017f, sy + 0.045f); }
        else { tri(dx - 0.035f, sy - 0.045f, dx + 0.035f, sy - 0.045f, dx, sy + 0.045f); circle(dx, sy + 0.025f, 0.022f, 10); setColor(accent); circle(dx, sy + 0.022f, 0.011f, 8); }
        boxes.push_back(Box{dx - 0.17f, FLOOR_BACK, dx + 0.17f, 0.56f, men ? "The men's entrance (west side of the mosque)" : "The women's own entrance (east side of the mosque)"});
    }

    // ---- the qibla wall (left) with the mihrab, or the solid wall of the women's hall ----
    {
        std::vector<V2> w = {wallMap(0, 0), wallMap(1, 0), wallMap(1, 1), wallMap(0, 1)};
        setColor(shade(wall, 0.88f)); fillPoly(w);
        std::vector<V2> dado = {wallMap(0, 0), wallMap(1, 0), wallMap(1, 0.075f), wallMap(0, 0.075f)};
        setColor(shade(accent, 0.9f)); fillPoly(dado);
        if (men)
        {
            // the mihrab: a niche in the qibla wall, framed with gold and tiles, a lamp inside
            std::vector<V2> outer, inner;
            for (const V2& p : archPath(0.55f, 0.0f, 0.38f, 0.42f)) outer.push_back(V2(p.x, p.y));
            for (const V2& p : archPath(0.55f, 0.0f, 0.38f, 0.30f)) inner.push_back(V2(p.x, p.y));
            setColor(accent); fillPoly(mapToWall(outer));
            setColor(gold); outlinePoly(mapToWall(outer), 0.010f, false);
            setColor(rgb(0.30f, 0.22f, 0.16f)); fillPoly(mapToWall(inner));
            setColor(rgb(0.45f, 0.33f, 0.22f));                       // the recess is lit from the front
            std::vector<V2> inner2; for (const V2& p : archPath(0.58f, 0.0f, 0.38f, 0.20f)) inner2.push_back(p);
            fillPoly(mapToWall(inner2));
            setColor(gold); outlinePoly(mapToWall(inner), 0.008f, false);
            const V2 lamp = wallMap(0.55f, 0.50f); drawLamp(lamp.x, lamp.y, t);
        }
        else
        {
            // a SOLID wall: the men's hall is on its other side (side by side, separate doors), and
            // the two halls cannot see each other. A tiled arch panel marks the direction of prayer.
            std::vector<V2> panel, inner;
            for (const V2& p : archPath(0.55f, 0.08f, 0.40f, 0.40f)) panel.push_back(p);
            for (const V2& p : archPath(0.55f, 0.08f, 0.40f, 0.30f)) inner.push_back(p);
            setColor(accent); fillPoly(mapToWall(panel));
            setColor(gold); outlinePoly(mapToWall(panel), 0.010f, false);
            setColor(rgb(0.93f, 0.88f, 0.92f)); fillPoly(mapToWall(inner));
            setColor(accent);
            for (int j = 0; j < 4; j++) { const V2 c = wallMap(0.55f, 0.18f + j * 0.09f); circle(c.x, c.y, 0.012f, 8); }
            boxes.push_back(Box{-WORLD_W, -0.55f, WALL_X - 0.02f, 0.70f, "A solid wall: the men's hall is on the other side. The halls cannot see each other."});
            // the speaker that carries the imam's voice
            const V2 sp = wallMap(0.55f, 0.86f);
            setColor(rgb(0.25f, 0.25f, 0.28f)); rect(sp.x - 0.05f, sp.y - 0.035f, sp.x + 0.05f, sp.y + 0.035f);
            setColor(rgb(0.45f, 0.45f, 0.50f)); circle(sp.x, sp.y, 0.025f, 14);
        }
    }

    // ---- the minbar (men's hall): steps up to a small domed canopy, beside the mihrab ----
    if (men)
    {
        const float x0 = -1.18f, yb = FLOOR_BACK - 0.02f;
        setColor(rgb(0.52f, 0.33f, 0.18f));
        quad(x0, yb, x0 + 0.30f, yb, x0 + 0.30f, yb + 0.06f, x0, yb + 0.36f);        // the side of the stair
        setColor(rgb(0.42f, 0.26f, 0.14f));
        for (int i = 0; i < 5; i++) rect(x0 + 0.30f - (i + 1) * 0.055f, yb + i * 0.06f, x0 + 0.30f - i * 0.055f, yb + (i + 1) * 0.06f);
        setColor(rgb(0.52f, 0.33f, 0.18f)); rect(x0 - 0.02f, yb, x0 + 0.02f, yb + 0.55f); rect(x0 + 0.06f, yb + 0.36f, x0 + 0.09f, yb + 0.55f);
        setColor(gold); fillPoly(archPath(x0 + 0.035f, yb + 0.55f, yb + 0.55f, 0.14f));
        thickLine(x0 + 0.30f, yb + 0.10f, x0 + 0.02f, yb + 0.42f, 0.01f);           // the rail
    }

    // ---- floor: prayer carpet with the row (saff) lines ----
    {
        const Color carpet = men ? rgb(0.62f, 0.14f, 0.18f) : rgb(0.20f, 0.50f, 0.50f);
        std::vector<V2> f = {wallMap(0, 0), V2(WORLD_W, -1.0f), V2(WORLD_W, FLOOR_BACK), wallMap(1, 0)};
        glBegin(GL_QUADS);
        vtx(shade(carpet, 1.08f), f[0].x, f[0].y); vtx(shade(carpet, 1.08f), f[1].x, f[1].y);
        vtx(shade(carpet, 0.80f), f[2].x, f[2].y); vtx(shade(carpet, 0.80f), f[3].x, f[3].y);
        glEnd();
        setColor(men ? rgb(0.90f, 0.72f, 0.35f, 0.75f) : rgb(0.95f, 0.90f, 0.75f, 0.75f));
        for (float x = -1.00f; x < WORLD_W; x += 0.36f) thickLine(x * 0.88f - 0.04f, FLOOR_BACK, x, -1.0f, 0.010f);   // rows, converging toward the back
        // little arch motifs (each prayer place points to the qibla, on the left)
        setColor(men ? rgb(0.72f, 0.20f, 0.24f, 0.6f) : rgb(0.26f, 0.57f, 0.56f, 0.6f));
        for (float x = -1.00f; x < WORLD_W - 0.3f; x += 0.36f)
            for (float y = -0.92f; y < FLOOR_BACK - 0.05f; y += 0.16f)
            {
                const float k = depthScale(y), cx = x * (1.0f - (y + 1.0f) * 0.17f) + 0.18f * k;
                tri(cx - 0.10f * k, y, cx + 0.06f * k, y + 0.04f * k, cx + 0.06f * k, y - 0.04f * k);
            }
    }

    // ---- hanging lamps ----
    for (float lx : {-0.58f, 0.0f, 0.55f, 1.10f}) drawLamp(lx, 0.82f - 0.04f * (lx > 0.3f), t);
}

// ---- the people of each hall ----
Look man(float seed)
{
    const Color skins[4] = {rgb(0.93f, 0.76f, 0.60f), rgb(0.80f, 0.60f, 0.44f), rgb(0.66f, 0.47f, 0.32f), rgb(0.50f, 0.35f, 0.24f)};
    const Color robes[4] = {rgb(0.97f, 0.97f, 0.95f), rgb(0.90f, 0.92f, 0.95f), rgb(0.80f, 0.86f, 0.80f), rgb(0.93f, 0.89f, 0.80f)};
    Look l; l.skin = skins[(int)(hash1(seed) * 4) % 4]; l.dress = robes[(int)(hash1(seed + 3) * 4) % 4];
    l.pants = rgb(0.92f, 0.92f, 0.90f); l.head = rgb(1, 1, 1); l.beard = hash1(seed + 7) > 0.3f;
    return l;
}
Look woman(float seed)
{
    const Color skins[4] = {rgb(0.93f, 0.76f, 0.60f), rgb(0.80f, 0.60f, 0.44f), rgb(0.66f, 0.47f, 0.32f), rgb(0.50f, 0.35f, 0.24f)};
    const Color veils[5] = {rgb(0.97f, 0.97f, 0.97f), rgb(0.95f, 0.78f, 0.85f), rgb(0.75f, 0.85f, 0.95f), rgb(0.80f, 0.90f, 0.80f), rgb(0.88f, 0.82f, 0.95f)};
    const Color dress[5] = {rgb(0.30f, 0.32f, 0.45f), rgb(0.55f, 0.30f, 0.45f), rgb(0.25f, 0.45f, 0.50f), rgb(0.45f, 0.35f, 0.30f), rgb(0.85f, 0.85f, 0.88f)};
    Look l; l.woman = true; l.skin = skins[(int)(hash1(seed) * 4) % 4]; l.head = veils[(int)(hash1(seed + 5) * 5) % 5]; l.dress = dress[(int)(hash1(seed + 9) * 5) % 5];
    return l;
}

// ---- the timeline: each waqt has a fixed congregation time (jama'ah, see mosque.h) ----------
// before -> iqamah -> the congregation (2 / 3 / 5 minutes) -> dhikr -> some leave, the rest stay
enum class Phase { Free, Before, Iqamah, Congregation, Dhikr, Disperse, After, Night };
constexpr float IQAMAH = 4.0f, DHIKR = 6.0f, DISPERSE = 4.0f;
constexpr float ROW_VIEW_AFTER = 8.0f;   // seconds of the whole hall before your view moves into the 3rd row

double simSec_ = 0.0;                    // game seconds since the start (drives the prayer clock)
double forcedStart_ = -1e9;              // test: a congregation started by hand (J key)
float  forcedHour_ = 13.6f;

// 2.5 minutes per rak'ah: Fajr (2) 5 min, Maghrib (3) 7.5 min, Dhuhr / Asr / Isha (4) 10 min
float congregationLength(int rakahs) { return rakahs * 150.0f; }
float jamaahHour(const Prayer& p)
{
    const std::string n = p.name;
    return n == "Fajr" ? JAMAAH_FAJR : n == "Dhuhr" ? JAMAAH_DHUHR : n == "Asr" ? JAMAAH_ASR : n == "Maghrib" ? JAMAAH_MAGHRIB : JAMAAH_ISHA;
}

// stretch the steps to the real length of the congregation: most of the extra time goes to the
// recitation while standing (longer in rak'ah 1-2: Al-Fatiha and a surah), some to the
// tashahhud, and a little to every other position, so the order of the prayer stays exact
void fitSalah(std::vector<Key>& K, float length)
{
    const float extra = length - seqLength(K);
    if (extra <= 0) return;
    float wQ = 0, wT = 0, wO = 0;
    for (const Key& k : K)
    {
        if (k.pose.torso > 3.0f && k.pose.upper > 0.2f && k.pose.hy > 0.4f) wQ += k.rakah <= 2 ? 1.5f : 1.0f;   // qiyam (hands folded)
        else if (k.pose.finger > 0.5f) wT += (&k == &K.back() - 2) ? 2.0f : 1.0f;                             // tashahhud (the final one is longer)
        else wO += k.hold;
    }
    for (Key& k : K)
    {
        if (k.pose.torso > 3.0f && k.pose.upper > 0.2f && k.pose.hy > 0.4f) k.hold += extra * 0.70f * (k.rakah <= 2 ? 1.5f : 1.0f) / wQ;
        else if (k.pose.finger > 0.5f) k.hold += extra * 0.20f * ((&k == &K.back() - 2) ? 2.0f : 1.0f) / wT;
        else k.hold += extra * 0.10f * k.hold / wO;
    }
}

struct Timeline
{
    Prayer pr;
    std::vector<Key> salah;              // the congregation, built for this prayer and fitted to its length
    float before, cong, after;
};
Timeline makeTimeline(float hour)
{
    Timeline T;
    T.pr = prayerOf(hour);
    T.salah = buildSalah(T.pr.fard, true);
    fitSalah(T.salah, congregationLength(T.pr.fard));
    const float solo2 = seqLength(buildSalah(2, false));
    T.before = std::max(16.0f, T.pr.before / 2.0f * solo2 + 8.0f);            // time for the sunnah before
    T.cong = seqLength(T.salah);
    T.after = std::max(60.0f, T.pr.after / 2.0f * solo2 + 20.0f);
    return T;
}

// the prayer clock: the real time, or - when a time of day is fixed for a demo - that time, moving on
float clockHour()
{
    static float lastFixed = -99.0f; static double base = 0.0;
    const float h = theme::localHour();
    if (!theme::isOverridden() && theme::DEMO_HOUR < 0.0f) return h;
    if (std::fabs(h - lastFixed) > 1e-4f) { base = lastFixed < -50.0f ? 0.0 : simSec_; lastFixed = h; }   // a new fixed time starts moving from now
    return std::fmod(h + (float)((simSec_ - base) / 3600.0), 24.0f);
}

// which prayer, and how many seconds since its congregation began (negative = still before it)
Timeline currentTimeline(float& tIn)
{
    const double since = simSec_ - forcedStart_;
    if (since > -60.0 && since < 600.0)                                      // a congregation started by hand (J key)
    {
        tIn = (float)since;
        return makeTimeline(forcedHour_);
    }
    const float h = clockHour();
    Timeline T = makeTimeline(h);
    tIn = T.pr.fard > 0 ? (h - jamaahHour(T.pr)) * 3600.0f : 0.0f;
    return T;
}

Phase phaseAt(const Timeline& T, float tIn, float& local)
{
    if (T.pr.fard == 0) { local = (float)simSec_; return Phase::Night; }
    const float b[7] = {-IQAMAH - T.before, -IQAMAH, 0.0f, T.cong, T.cong + DHIKR, T.cong + DHIKR + DISPERSE, T.cong + DHIKR + DISPERSE + T.after};
    const Phase ph[6] = {Phase::Before, Phase::Iqamah, Phase::Congregation, Phase::Dhikr, Phase::Disperse, Phase::After};
    for (int i = 0; i < 6; i++) if (tIn >= b[i] && tIn < b[i + 1]) { local = tIn - b[i]; return ph[i]; }
    local = (float)simSec_;
    return Phase::Free;                                                     // between the prayers
}

// ---- the people: what each one does while there is no congregation ----
enum class Act { Imam, Read, Teach, Child, Tasbih, SunnahBefore, SunnahAfter, Nafl };
struct Person
{
    float sx, sy, sdir;              // their own place (free time)
    float rx, ry;                    // their place in the rows (congregation)
    Act   before, after;             // what they do before / after the congregation
    float lag;                       // a follower moves a moment after the imam
    float seed;
};
// slots in the rows: three saffs, front to back, each with three places in depth
const Person MEN[] = {
    {-1.02f, -0.60f, -1, -1.06f, -0.62f, Act::Imam,   Act::Imam,   0.00f, 1.0f},
    { 0.62f, -0.48f, -1, -0.72f, -0.45f, Act::Read,   Act::Read,   0.25f, 10.0f},
    { 0.30f, -0.80f, -1, -0.72f, -0.62f, Act::SunnahBefore, Act::SunnahAfter, 0.30f, 11.0f},
    { 1.00f, -0.82f,  1, -0.72f, -0.80f, Act::Teach,  Act::Teach,  0.35f, 12.0f},
    {-0.20f, -0.56f, -1, -0.34f, -0.45f, Act::SunnahBefore, Act::Nafl, 0.40f, 13.0f},
    { 1.48f, -0.82f, -1,  0.04f, -0.62f, Act::Child,  Act::Child,  0.55f, 14.0f},
    { 1.42f, -0.44f, -1, -0.34f, -0.62f, Act::Tasbih, Act::SunnahAfter, 0.45f, 15.0f},
    {-0.55f, -0.82f, -1, -0.34f, -0.80f, Act::SunnahBefore, Act::Nafl, 0.50f, 16.0f},
};
constexpr int NPEOPLE = (int)(sizeof(MEN) / sizeof(MEN[0]));
constexpr float DOOR_X = 1.58f, DOOR_Y = -0.33f;                          // this hall's own entrance

const char* bubbleText = "";
float       bubbleAge = 99.0f;
V2          bubbleAt(0, 0);
std::string phaseLine;               // the line under the title: what is happening now

const char* actName(Act a, int n, const Prayer& pr, bool before)
{
    static char b[96];
    switch (a)
    {
    case Act::SunnahBefore: std::snprintf(b, sizeof(b), "Praying the sunnah before %s (%d rak'ahs)", pr.name, n); break;
    case Act::SunnahAfter:  std::snprintf(b, sizeof(b), "Praying the sunnah after %s (%d rak'ahs)", pr.name, n); break;
    case Act::Nafl:         std::snprintf(b, sizeof(b), "Praying nafl, a voluntary prayer (%d rak'ahs)", n); break;
    default: return "";
    }
    (void)before;
    return b;
}

void drawPeople(float t)
{
    const bool men = side_ == Side::Men;
    float tIn = 0, local = 0;
    const Timeline T = currentTimeline(tIn);
    const Phase ph = phaseAt(T, tIn, local);
    const int cycleNo = (int)(simSec_ / 300.0);
    const float solo2 = seqLength(buildSalah(2, false));
    bubbleText = ""; bubbleAge = 99.0f;

    // the line under the title
    char line[160];
    switch (ph)
    {
    case Phase::Before:
        if (T.pr.before > 0) std::snprintf(line, sizeof(line), "Before %s: the sunnah (%d rak'ahs), Quran reading - waiting for the congregation", T.pr.name, T.pr.before);
        else std::snprintf(line, sizeof(line), "Before %s: Quran reading and dhikr - waiting for the congregation", T.pr.name);
        break;
    case Phase::Iqamah: std::snprintf(line, sizeof(line), "Iqamah: everyone stops and stands in straight rows for %s", T.pr.name); break;
    case Phase::Congregation:
    {
        int rk = 0; seqPose(T.salah, local, STAND, nullptr, nullptr, &rk);
        std::snprintf(line, sizeof(line), "%s in congregation  -  rak'ah %d of %d  (the imam recites %s)", T.pr.name, std::max(1, rk), T.pr.fard,
                      T.pr.aloud && rk <= 2 ? "aloud" : "silently");
        break;
    }
    case Phase::Dhikr: std::snprintf(line, sizeof(line), "After %s: dhikr together (SubhanAllah, Alhamdulillah, Allahu Akbar)", T.pr.name); break;
    case Phase::Disperse: case Phase::After:
        if (T.pr.after > 0) std::snprintf(line, sizeof(line), "After %s: the sunnah (%d rak'ahs), nafl prayers and Quran reading", T.pr.name, T.pr.after);
        else std::snprintf(line, sizeof(line), "After %s: nafl prayers, Quran reading and dhikr", T.pr.name);
        break;
    case Phase::Free:
    {
        const float jh = jamaahHour(T.pr), h = clockHour();
        if (h < jh) std::snprintf(line, sizeof(line), "%s time: the congregation is at %02d:%02d - Quran reading, nafl and dhikr until then", T.pr.name, (int)jh, (int)((jh - (int)jh) * 60.0f + 0.5f));
        else std::snprintf(line, sizeof(line), "%s time: the congregation is over - Quran reading, nafl prayers and dhikr", T.pr.name);
        break;
    }
    default: std::snprintf(line, sizeof(line), "Late night: Tahajjud, the voluntary night prayer, and Quran reading"); break;
    }
    phaseLine = line;

    struct Item { float y; int idx; };
    auto it_leaves = [](int i) { return i == 4 || i == 7; };                // these two go home after the congregation
    std::vector<Item> items;
    for (int i = 0; i < NPEOPLE; i++)
    {
        const Person& P = MEN[i];
        if (!men && P.before == Act::Imam) continue;                        // the imam leads from the men's hall
        if (ph == Phase::Night && (P.before == Act::Imam || P.before == Act::Teach || P.before == Act::Child)) continue;   // children are asleep
        const bool leaver = it_leaves(i);
        if (leaver && (ph == Phase::After || ph == Phase::Free || ph == Phase::Night)) continue;   // they went home after the prayer
        const bool inRows = ph == Phase::Iqamah || ph == Phase::Congregation || ph == Phase::Dhikr || ph == Phase::Disperse;
        float y = inRows ? P.ry : P.sy;
        if (ph == Phase::Iqamah) y = P.sy + (P.ry - P.sy) * smoothstep(std::min(1.0f, local / 3.2f));
        if (ph == Phase::Disperse) y = P.ry + (P.sy - P.ry) * smoothstep(local / DISPERSE);
        items.push_back({y, i});
    }
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.y > b.y; });

    for (const Item& it : items)
    {
        const Person& P = MEN[it.idx];
        Look lk = men ? man(P.seed) : woman(P.seed);
        const float rowShift = men ? 0.0f : -0.20f;                            // no imam in front in the women's hall
        float x = P.sx, y = P.sy, dir = P.sdir;
        Pose pose = STAND;
        std::string label;
        bool rehal = false;
        float Hk = 1.0f;
        if (P.before == Act::Child) { Hk = 0.72f; lk.beard = false; }
        if (P.before == Act::Imam) { lk.dress = rgb(0.97f, 0.97f, 0.95f); lk.head = rgb(1, 1, 1); lk.beard = true; }

        // the free activities (before and after the congregation, and at night)
        auto freeAct = [&](Act a, float tl, bool beforePhase)
        {
            const float tt = tl;
            switch (a)
            {
            case Act::Imam: case Act::Tasbih:
            {
                pose = JALSA; pose.upper = 0.35f; pose.fore = 2.2f;
                label = a == Act::Imam ? "The imam: dhikr while waiting for the prayer" : "Remembering Allah with prayer beads (tasbih)";
                break;
            }
            case Act::Read: pose = SIT_READ; pose.torso += 0.06f * std::sin(tt * 2.3f); rehal = true; label = "Reading the Quran"; break;
            case Act::Teach:
                pose = SIT_READ; pose.torso += 0.03f * std::sin(tt * 1.1f); pose.upper = 0.9f + 0.15f * std::sin(tt * 0.8f); pose.fore = 1.75f;
                rehal = true; label = "The teacher helps a child read the Quran"; break;
            case Act::Child: pose = SIT_READ; pose.torso += 0.07f * std::sin(tt * 2.6f + 1.0f); label = "A child learning to read the Quran"; break;
            case Act::SunnahBefore: case Act::SunnahAfter: case Act::Nafl:
            {
                int n = a == Act::SunnahBefore ? T.pr.before : a == Act::SunnahAfter ? T.pr.after : 0;
                if (a == Act::Nafl || ph == Phase::Night || ph == Phase::Free)   // nafl: 2 or 4 rak'ahs, different for everyone
                    n = cg::hashU((uint32_t)(cycleNo * 131 + it.idx * 17 + (int)(tt / 40.0f) * 7)) < 0.5f ? 2 : 4;
                if (n == 0) { pose = SIT_READ; label = "Waiting quietly for the prayer"; pose.upper = 0.3f; pose.fore = 0.6f; break; }
                const std::vector<Key> K = buildSalah(n, false);
                const bool loop = ph == Phase::Night || ph == Phase::Free;
                const float start = loop ? 0.0f : (beforePhase ? 4.5f + P.lag * 4.0f : 1.5f + P.lag * 6.0f);
                const float len = seqLength(K);
                float u = tt - start;
                if (loop) u = std::fmod(tt + P.seed * 9.0f, len + 12.0f);           // between prayers: pray, rest a little, pray again
                if (u >= 0 && u < len) { pose = seqPose(K, u, STAND); label = actName(ph == Phase::Night ? Act::Nafl : a, n, T.pr, beforePhase); }
                else if (u >= len) { pose = JALSA; pose.upper = 0.35f; pose.fore = 2.2f; label = "Dhikr after the prayer"; }
                else { pose = STAND; label = "Getting ready to pray"; }
                if (ph == Phase::Night && label.rfind("Praying nafl", 0) == 0) label = "Tahajjud: " + label;
                (void)solo2;
                break;
            }
            }
        };

        switch (ph)
        {
        case Phase::Before:
            freeAct(P.before, local, true);
            if (it_leaves(it.idx) && local < 4.0f)                               // arriving through the door
            {
                const float e = smoothstep(local / 4.0f);
                x = DOOR_X + (P.sx - DOOR_X) * e; y = DOOR_Y + (P.sy - DOOR_Y) * e;
                pose = STAND; pose.stride = 0.35f * std::sin(local * 7.0f + P.seed); dir = -1; label = "Arriving for the prayer";
            }
            break;
        case Phase::After:  freeAct(P.after, local, false); break;
        case Phase::Free:   freeAct(P.before == Act::SunnahBefore || P.after == Act::SunnahAfter ? Act::Nafl : P.before, local, false); break;
        case Phase::Night:  freeAct(P.before == Act::Read ? Act::Read : P.before == Act::Tasbih ? Act::Tasbih : Act::Nafl, t, false); break;
        case Phase::Iqamah:
        {
            const float k = std::min(1.0f, local / 3.2f), e = smoothstep(k);
            const float tx = P.rx + (P.before == Act::Imam ? 0.0f : rowShift);
            x = P.sx + (tx - P.sx) * e; y = P.sy + (P.ry - P.sy) * e;
            if (k < 1.0f) { pose = STAND; pose.stride = 0.35f * std::sin(local * 7.0f + P.seed); dir = tx < P.sx ? -1.0f : 1.0f; label = "Walking to the rows for the congregation"; }
            else { pose = STAND; dir = -1; label = "Standing in the row, waiting for the takbir"; }
            if (P.before == Act::Imam) { bubbleText = "Qad qamatis-salah (the prayer has begun)"; bubbleAge = local < 3.0f ? 0.5f : 99.0f; }
            break;
        }
        case Phase::Congregation:
        {
            x = P.rx + (P.before == Act::Imam ? 0.0f : rowShift); y = P.ry; dir = -1;
            const char* say = ""; float since = 99.0f;
            pose = seqPose(T.salah, local - P.lag, STAND, P.before == Act::Imam ? &say : nullptr, P.before == Act::Imam ? &since : nullptr);
            if (P.before == Act::Imam) { label = "The imam leads the prayer"; if (men) { bubbleText = say; bubbleAge = since; } }
            else label = std::string("Praying ") + T.pr.name + " in congregation (jama'ah)";
            if (!men && P.before == Act::Read)                                   // the women hear the imam through the speaker
            {
                const char* s2 = ""; float since2 = 99.0f;
                seqPose(T.salah, local, STAND, &s2, &since2);
                bubbleText = s2; bubbleAge = since2;
            }
            break;
        }
        case Phase::Dhikr:
            x = P.rx + (P.before == Act::Imam ? 0.0f : rowShift); y = P.ry; dir = -1;
            pose = JALSA; pose.upper = 0.35f; pose.fore = 2.2f; label = "Dhikr after the prayer";
            break;
        case Phase::Disperse:
        {
            const float sx = P.rx + (P.before == Act::Imam ? 0.0f : rowShift), e = smoothstep(local / DISPERSE);
            const bool go = it_leaves(it.idx);
            const float gx = go ? DOOR_X : P.sx, gy = go ? DOOR_Y : P.sy;
            x = sx + (gx - sx) * e; y = P.ry + (gy - P.ry) * e;
            pose = STAND; pose.stride = 0.35f * std::sin(local * 7.0f + P.seed); dir = gx < sx ? -1.0f : 1.0f;
            label = go ? "Leaving the mosque after the prayer" : "Staying for the sunnah and the Quran";
            if (go && e > 0.97f) continue;                                       // out of the door
            break;
        }
        }
        if ((ph == Phase::Before && !(it_leaves(it.idx) && local < 4.0f)) || ph == Phase::After || ph == Phase::Free || ph == Phase::Night) dir = P.sdir;
        const float H = 0.46f * depthScale(y) * Hk;
        if (rehal) drawRehal(x + dir * (P.before == Act::Teach ? 0.42f : 0.36f) * 0.46f * depthScale(y), y, 0.46f * depthScale(y), t, dir);
        drawPerson(x, y, H, dir, pose, lk, label);
        if ((ph == Phase::Before || ph == Phase::After || ph == Phase::Free) && (P.before == Act::Tasbih || P.before == Act::Imam) && pose.fore > 2.0f)
        {
            // the beads: a loop of small dots; one bead moves on every second
            const V2 hd(x + dir * (pose.hx + 0.27f * std::sin(pose.torso) + 0.15f * std::sin(pose.upper) + 0.14f * std::sin(pose.fore)) * H,
                        y + (pose.hy - 0.27f * std::cos(pose.torso) - 0.15f * std::cos(pose.upper) - 0.14f * std::cos(pose.fore)) * H);
            const int hl = (int)(t * 1.5f) % 11;
            for (int b = 0; b < 11; b++)
            {
                const float a = -PI * 0.5f + b * TAU / 11.0f;
                setColor(b == hl ? rgb(1.0f, 0.85f, 0.40f) : rgb(0.45f, 0.25f, 0.55f));
                circle(hd.x + 0.025f * H * std::cos(a), hd.y - 0.04f * H + 0.035f * H * std::sin(a), 0.007f * H + (b == hl ? 0.002f * H : 0.0f), 6);
            }
        }
        if (P.before == Act::Imam && men && (ph == Phase::Congregation || ph == Phase::Iqamah)) bubbleAt = V2(x, y + H * 1.15f);
    }
    if (!men && (ph == Phase::Congregation || ph == Phase::Iqamah))
    {
        const V2 sp = wallMap(0.55f, 0.86f);
        bubbleAt = V2(sp.x + 0.30f, sp.y - 0.06f);
        if (ph == Phase::Iqamah) { bubbleText = "Qad qamatis-salah (the prayer has begun)"; bubbleAge = local < 3.0f ? 0.5f : 99.0f; }
    }
}

// ===========================================================================
// "You are in the 3rd row": the congregation seen from behind, facing the qibla wall
// ===========================================================================
double enteredSim_ = -1e9;               // when the visitor came into the hall (game seconds)
float  rowBlend_ = 0.0f;                 // 0 = side view of the hall, 1 = your view from the 3rd row

// one worshipper seen from BEHIND (orthographic from the back): the same pose (joint angles)
// as the side view, projected onto the screen plane - only heights survive, depth is hidden
void drawFromBehind(float x, float y, float H, const Pose& p, const Look& lk)
{
    const float dTy = -std::cos(p.torso);                                // the torso's upward part (1 = upright)
    const float hipY = y + p.hy * H, shY = hipY + 0.27f * std::max(0.0f, dTy) * H;
    const Color legC = lk.woman ? lk.dress : lk.pants, body = lk.dress, skin = lk.skin;
    setColor(rgb(0, 0, 0, 0.18f)); ellipse(x, y, 0.20f * H, 0.03f * H, 14);
    if (p.hy > 0.40f)                                                     // standing or bowing: the legs
    {
        setColor(legC);
        if (lk.woman) quad(x - 0.13f * H, y, x + 0.13f * H, y, x + 0.09f * H, hipY, x - 0.09f * H, hipY);
        else { rect(x - 0.085f * H, y, x - 0.01f * H, hipY); rect(x + 0.01f * H, y, x + 0.085f * H, hipY); }
        setColor(lk.woman ? shade(lk.dress, 0.8f) : skin);               // the heels
        ellipse(x - 0.05f * H, y + 0.01f * H, 0.035f * H, 0.015f * H, 8); ellipse(x + 0.05f * H, y + 0.01f * H, 0.035f * H, 0.015f * H, 8);
        if (!lk.woman) { setColor(body); quad(x - 0.11f * H, hipY - 0.20f * H, x + 0.11f * H, hipY - 0.20f * H, x + 0.10f * H, hipY, x - 0.10f * H, hipY); }   // the kurta's skirt
    }
    else                                                                   // sitting on the heels or prostrating:
    {                                                                      // the soles of the feet show under the body
        setColor(lk.woman ? shade(lk.dress, 0.8f) : shade(skin, 0.9f));
        ellipse(x - 0.06f * H, y + 0.02f * H, 0.035f * H, 0.025f * H, 8); ellipse(x + 0.06f * H, y + 0.02f * H, 0.035f * H, 0.025f * H, 8);
        setColor(legC); ellipse(x, y + 0.07f * H, 0.17f * H, 0.07f * H, 16);
    }
    // the back: upright = a tall torso; bowing / prostrating = the rounded back seen from behind
    setColor(body);
    if (dTy > 0.55f)
    {
        capsuleV(x, hipY, shY, 0.21f * H);
        // arms at the sides (hands folded in front, hands on the thighs when sitting)
        setColor(shade(body, 0.9f));
        capsuleV(x - 0.12f * H, shY - 0.17f * H, shY - 0.01f * H, 0.055f * H); capsuleV(x + 0.12f * H, shY - 0.17f * H, shY - 0.01f * H, 0.055f * H);
    }
    else
    {
        const float by = p.hy > 0.40f ? hipY + 0.04f * H : hipY - 0.04f * H;   // ruku: level back; sujood: the back slopes down
        ellipse(x, by, 0.13f * H, (p.hy > 0.40f ? 0.09f : 0.11f) * H, 16);
        setColor(shade(body, 0.85f)); ellipse(x, by - 0.04f * H, 0.12f * H, 0.05f * H, 14);   // shade under the curve of the back
        setColor(shade(body, 0.75f)); thickLine(x, by - 0.06f * H, x, by + 0.08f * H, 0.012f * H);   // the line of the spine / the robe's seam
        if (p.hy > 0.40f) { setColor(shade(body, 0.9f)); capsuleV(x - 0.11f * H, y + 0.26f * H, by, 0.05f * H); capsuleV(x + 0.11f * H, y + 0.26f * H, by, 0.05f * H); }   // hands on the knees
    }
    // the back of the head (hidden in front of the body when bowing or prostrating)
    if (dTy > 0.55f)
    {
        const float hy = shY + 0.11f * H, hr = 0.075f * H;
        if (lk.woman)
        {
            setColor(lk.head); ellipse(x, shY - 0.05f * H, 0.17f * H, 0.16f * H, 18); circle(x, hy, hr * 1.30f, 16);   // the khimar over head and shoulders
            if (std::fabs(p.look) > 0.5f) { setColor(skin); ellipse(x + p.look * hr * 0.95f, hy - hr * 0.1f, hr * 0.28f, hr * 0.55f, 10); }   // salam: the face turns
        }
        else
        {
            setColor(skin); circle(x, hy, hr, 16);
            setColor(rgb(0.12f, 0.10f, 0.09f)); ellipse(x, hy - hr * 0.15f, hr * 0.85f, hr * 0.55f, 12);   // hair
            setColor(lk.head); ellipse(x, hy + hr * 0.45f, hr * 0.95f, hr * 0.55f, 14);                    // the white cap
            if (std::fabs(p.look) > 0.5f) { setColor(skin); ellipse(x + p.look * hr * 0.92f, hy - hr * 0.1f, hr * 0.25f, hr * 0.5f, 10); }
        }
    }
}

void drawRowView(float t)
{
    const bool men = side_ == Side::Men;
    const Color wall = men ? rgb(0.95f, 0.92f, 0.84f) : rgb(0.96f, 0.91f, 0.90f);
    const Color accent = men ? rgb(0.08f, 0.40f, 0.30f) : rgb(0.45f, 0.28f, 0.52f);
    const Color gold = rgb(0.88f, 0.70f, 0.28f);
    const Color carpet = men ? rgb(0.62f, 0.14f, 0.18f) : rgb(0.20f, 0.50f, 0.50f);
    const float FY = -0.05f, FX = 1.25f;                                   // where the floor meets the qibla wall
    // the qibla wall ahead, the side walls in perspective, the ceiling
    rectV(-WORLD_W, FY, WORLD_W, 1.0f, wall, shade(wall, 0.92f));
    setColor(shade(wall, 0.80f)); quad(-WORLD_W, -1.0f, -FX, FY, -FX, 0.78f, -WORLD_W, 1.0f); quad(FX, FY, WORLD_W, -1.0f, WORLD_W, 1.0f, FX, 0.78f);
    setColor(shade(wall, 0.70f)); quad(-WORLD_W, 1.0f, -FX, 0.78f, FX, 0.78f, WORLD_W, 1.0f);
    setColor(accent); rect(-FX, FY, FX, FY + 0.10f);                       // tiled dado
    setColor(rgb(0.96f, 0.94f, 0.88f)); for (float x = -FX + 0.05f; x < FX; x += 0.10f) quad(x, FY + 0.01f, x + 0.04f, FY + 0.05f, x, FY + 0.09f, x - 0.04f, FY + 0.05f);
    setColor(accent); rect(-FX, 0.62f, FX, 0.72f);                         // calligraphy band
    setColor(gold);
    for (float x = -FX + 0.05f; x < FX - 0.1f; x += 0.16f)
    {
        glBegin(GL_LINE_STRIP);
        for (int i = 0; i <= 12; i++) { const float u = i / 12.0f; glVertex2f(x + u * 0.13f, 0.67f + 0.025f * std::sin(u * 9.0f + x * 3.0f)); }
        glEnd();
    }
    if (men)
    {
        for (float wx : {-0.95f, -0.62f, 0.62f, 0.95f})                     // windows beside the mihrab
        {
            std::vector<V2> a = archPath(wx, 0.12f, 0.40f, 0.20f);
            const bool o = gfx::useTint; gfx::useTint = false;
            setColor(theme::skyColor(rgb(0.45f, 0.68f, 0.95f), 0.6f)); fillPoly(a);
            gfx::useTint = o;
            setColor(gold); outlinePoly(a, 0.008f, false);
        }
        // the mihrab, straight ahead, and the minbar on its right
        setColor(accent); fillPoly(archPath(0.0f, FY, 0.34f, 0.42f));
        setColor(gold); outlinePoly(archPath(0.0f, FY, 0.34f, 0.42f), 0.012f, false);
        setColor(rgb(0.30f, 0.22f, 0.16f)); fillPoly(archPath(0.0f, FY, 0.34f, 0.30f));
        setColor(rgb(0.45f, 0.33f, 0.22f)); fillPoly(archPath(0.0f, FY, 0.34f, 0.18f));
        setColor(gold); outlinePoly(archPath(0.0f, FY, 0.34f, 0.30f), 0.008f, false);
        drawLamp(0.0f, 0.42f, t);
        setColor(rgb(0.52f, 0.33f, 0.18f));
        for (int i = 0; i < 5; i++) rect(0.30f + i * 0.045f, FY, 0.345f + i * 0.045f, FY + 0.06f + i * 0.06f);
        rect(0.52f, FY, 0.55f, FY + 0.50f); setColor(gold); fillPoly(archPath(0.535f, FY + 0.50f, FY + 0.50f, 0.10f));
    }
    else
    {
        // the women's front wall: a tiled arch panel and the speaker that carries the imam's voice
        setColor(accent); fillPoly(archPath(0.0f, FY + 0.02f, 0.34f, 0.40f));
        setColor(gold); outlinePoly(archPath(0.0f, FY + 0.02f, 0.34f, 0.40f), 0.010f, false);
        setColor(rgb(0.93f, 0.88f, 0.92f)); fillPoly(archPath(0.0f, FY + 0.02f, 0.34f, 0.30f));
        for (float px : {-0.75f, 0.75f}) { setColor(shade(accent, 1.2f)); rect(px - 0.18f, 0.08f, px + 0.18f, 0.48f); setColor(gold); rect(px - 0.18f, 0.08f, px + 0.18f, 0.095f); rect(px - 0.18f, 0.465f, px + 0.18f, 0.48f); }
        setColor(rgb(0.25f, 0.25f, 0.28f)); rect(-0.06f, 0.52f, 0.06f, 0.58f);
        setColor(rgb(0.45f, 0.45f, 0.50f)); circle(0.0f, 0.55f, 0.022f, 12);
    }
    for (float lx : {-0.70f, 0.70f}) drawLamp(lx, 0.86f, t);
    // the carpet: from the wall to your feet, with the row lines in perspective
    glBegin(GL_QUADS);
    vtx(shade(carpet, 0.82f), -FX, FY); vtx(shade(carpet, 0.82f), FX, FY);
    vtx(shade(carpet, 1.08f), WORLD_W, -1.0f); vtx(shade(carpet, 1.08f), -WORLD_W, -1.0f);
    glEnd();
    setColor(men ? rgb(0.90f, 0.72f, 0.35f, 0.7f) : rgb(0.95f, 0.90f, 0.75f, 0.7f));
    for (float ry : {-0.12f, -0.30f, -0.62f})
    {
        const float k = (ry - FY) / (-1.0f - FY), hw = FX + (WORLD_W - FX) * k;
        thickLine(-hw, ry, hw, ry, 0.006f + 0.006f * k);
    }

    // the people, in time with the imam (everyone a moment behind him)
    float tIn = 0, local = 0;
    const Timeline T = currentTimeline(tIn);
    const Phase ph = phaseAt(T, tIn, local);
    auto poseFor = [&](float lag) { return ph == Phase::Congregation ? seqPose(T.salah, local - lag, STAND) : STAND; };
    auto L = [&](float seed) { return men ? man(seed) : woman(seed); };
    if (men)
    {
        Look im = man(1.0f); im.dress = rgb(0.97f, 0.97f, 0.95f); im.beard = true;
        drawFromBehind(0.0f, -0.07f, 0.30f, poseFor(0.0f), im);
        const char* say = ""; float since = 99.0f;
        seqPose(T.salah, local, STAND, &say, &since);
        if (ph == Phase::Congregation) { bubbleText = say; bubbleAge = since; bubbleAt = V2(0.0f, 0.30f); }
    }
    else if (ph == Phase::Congregation)
    {
        const char* say = ""; float since = 99.0f;
        seqPose(T.salah, local, STAND, &say, &since);
        bubbleText = say; bubbleAge = since; bubbleAt = V2(0.30f, 0.50f);
    }
    for (int i = 0; i < 7; i++) drawFromBehind(-0.78f + 0.26f * i, -0.20f, 0.40f, poseFor(0.25f + 0.04f * i), L(40.0f + i));   // the 1st row
    for (int i = 0; i < 6; i++) drawFromBehind(-1.00f + 0.40f * i, -0.50f, 0.58f, poseFor(0.30f + 0.05f * i), L(50.0f + i));  // the 2nd row
    for (int i = 0; i < 4; i++)                                           // your row: the people beside you
    {
        const float x = (i < 2 ? -1.0f : 1.0f) * (i % 2 ? 1.45f : 0.72f);
        drawFromBehind(x, -0.99f, 0.88f, poseFor(0.35f + 0.05f * i), L(60.0f + i));
    }
    // your own place in the row: a prayer mat edge at the bottom
    setColor(men ? rgb(0.10f, 0.45f, 0.32f) : rgb(0.55f, 0.30f, 0.55f)); quad(-0.30f, -1.0f, 0.30f, -1.0f, 0.24f, -0.90f, -0.24f, -0.90f);
    setColor(gold); thickLine(-0.24f, -0.905f, 0.24f, -0.905f, 0.006f);
}

}   // namespace

// ---------------------------------------------------------------------------
const char* prayerNow(float h) { return prayerOf(h).name; }

void enter(Side s) { side_ = s; enteredSim_ = simSec_; rowBlend_ = 0.0f; }

void tickClock(double dt) { simSec_ += dt; }
float prayerClock() { return clockHour(); }

Jamaah jamaahNow()
{
    float tIn = 0, local = 0;
    const Timeline T = currentTimeline(tIn);
    const Phase ph = phaseAt(T, tIn, local);
    Jamaah j;
    j.active = ph == Phase::Iqamah || ph == Phase::Congregation;
    j.name = T.pr.name; j.rakahs = T.pr.fard;
    j.length = T.cong; j.elapsed = ph == Phase::Congregation ? local : 0.0f;
    j.secondsLeft = ph == Phase::Iqamah ? T.cong + IQAMAH - local : T.cong - local;
    return j;
}

int jamaahPose()
{
    float tIn = 0, local = 0;
    const Timeline T = currentTimeline(tIn);
    const Phase ph = phaseAt(T, tIn, local);
    if (ph == Phase::Iqamah) return 0;
    if (ph != Phase::Congregation) return -1;
    const Pose p = seqPose(T.salah, local, STAND);
    if (p.hy > 0.4f) return p.torso > 2.4f ? 0 : 1;                        // standing / bowing
    return p.torso < 1.3f ? 2 : 3;                                            // prostrating / sitting
}

void startJamaahNow()
{
    const Prayer p = prayerOf(clockHour());
    forcedHour_ = p.fard > 0 ? clockHour() : 13.6f;                           // late night: show Dhuhr
    forcedStart_ = simSec_ + IQAMAH + 0.5;                                    // the iqamah starts right away
}
Side side() { return side_; }

void update(double dt, const Input& in)
{
    clock_ += (float)dt;
    mouse_ = in;
    // during the congregation you are part of it: after a few seconds of the whole hall, the view
    // moves into the 3rd row; when the prayer is over it comes back to the hall
    float tIn = 0, local = 0;
    const Timeline T = currentTimeline(tIn);
    const Phase ph = phaseAt(T, tIn, local);
    const bool inRow = ph == Phase::Congregation && std::min((double)local, simSec_ - enteredSim_) >= ROW_VIEW_AFTER;
    rowBlend_ += ((inRow ? 1.0f : 0.0f) - rowBlend_) * std::min(1.0f, (float)dt * 2.0f);
}

void draw(float)
{
    boxes.clear();
    // indoors: the lamps keep the hall warm and bright, so only part of the time-of-day tint is used
    const Color oldTint = gfx::tintColor;
    gfx::tintColor = mix(gfx::tintColor, rgb(1.0f, 0.96f, 0.88f), 0.65f);
    drawHall(clock_);
    drawPeople(clock_);
    if (rowBlend_ > 0.01f)                                               // cross-fade into your view from the 3rd row
    {
        boxes.clear();
        gfx::alphaMul = rowBlend_;
        drawRowView(clock_);
        gfx::alphaMul = 1.0f;
    }
    gfx::tintColor = oldTint;
}

void drawOverlay()
{
    const bool old = gfx::useTint;
    gfx::useTint = false;
    const bool men = side_ == Side::Men;
    // title + which prayer it is now
    {
        const char* title = men ? "THE MOSQUE  -  MEN'S PRAYER HALL" : "THE MOSQUE  -  WOMEN'S PRAYER HALL";
        char sub[200];
        if (rowBlend_ > 0.5f) std::snprintf(sub, sizeof(sub), "You are praying in the 3rd row   -   %s", phaseLine.c_str());
        else std::snprintf(sub, sizeof(sub), "%s   -   facing the qibla (west, left)", phaseLine.c_str());
        const float w = std::max(ui::textWidth(title, 0.0080f), ui::textWidth(sub, 0.0052f)) * 0.5f + 0.06f;
        setColor(rgb(0.05f, 0.18f, 0.14f, 0.78f)); rect(-w, 0.72f, w, 0.96f);
        setColor(rgb(0.88f, 0.70f, 0.28f)); rect(-w, 0.72f, w, 0.728f);
        ui::drawText(0, 0.86f, 0.0080f, rgb(1.0f, 0.94f, 0.75f), title, true);
        ui::drawText(0, 0.765f, 0.0052f, rgb(0.92f, 0.95f, 0.92f), sub, true);
    }
    // what the imam says, in a speech bubble for a moment after each move
    if (bubbleText && bubbleText[0] && bubbleAge < MOVE + 1.4f)
    {
        const float a = std::min(1.0f, bubbleAge / 0.2f) * std::min(1.0f, (MOVE + 1.4f - bubbleAge) / 0.4f);
        const float px = 0.0050f, w = ui::textWidth(bubbleText, px) * 0.5f + 0.03f;
        const float cx = std::max(-WORLD_W + w + 0.02f, bubbleAt.x), cy = bubbleAt.y + 0.06f;
        setColor(rgb(1, 1, 1, 0.92f * a)); rect(cx - w, cy - 0.04f, cx + w, cy + 0.045f);
        tri(bubbleAt.x - 0.02f, cy - 0.04f, bubbleAt.x + 0.02f, cy - 0.04f, bubbleAt.x, cy - 0.075f);
        ui::drawText(cx, cy - 0.012f, px, rgb(0.10f, 0.25f, 0.18f, a), bubbleText, true);
    }
    // hover: what is this person doing?
    if (mouse_.valid)
    {
        const char* hit = nullptr;
        for (auto it = boxes.rbegin(); it != boxes.rend(); ++it)                // front-most first
            if (mouse_.x > it->x0 && mouse_.x < it->x1 && mouse_.y > it->y0 && mouse_.y < it->y1) { hit = it->label.c_str(); break; }
        if (hit)
        {
            const float px = 0.0055f, w = ui::textWidth(hit, px) + 0.05f;
            const float x0 = std::min(mouse_.x + 0.04f, WORLD_W - w - 0.02f), y0 = mouse_.y + 0.04f;
            setColor(rgb(0.08f, 0.10f, 0.16f, 0.85f)); rect(x0, y0, x0 + w, y0 + 0.075f);
            ui::drawText(x0 + 0.025f, y0 + 0.022f, px, rgb(1, 1, 1), hit);
        }
    }
    ui::drawText(0, -0.965f, 0.0044f, rgb(1, 1, 1, 0.8f), rowBlend_ > 0.5f ? "MAP or Esc: back to the village" : "Point at someone to see what they are doing   -   MAP or Esc: back to the village", true);
    gfx::useTint = old;
}

}   // namespace mosque
