// fair3d.cpp - see fair3d.h
#include "fair3d.h"

#include "fair_models.h"
#include "fairlogic.h"
#include "game.h"
#include "mosque.h"

#include "gfx3d.h"
#include "theme.h"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using cg::V3;
using gfx::Color;
using gfx::rgb;
using fair::Attr;
using namespace fairw;

namespace fair3d
{
namespace
{
GLFWwindow* win = nullptr;

// ---------------------------------------------------------------------------
// state
// ---------------------------------------------------------------------------
enum class Mode { Enter, Walk, Booth, Ride, Circus, Game };
Mode   mode = Mode::Walk;
float  modeT = 0;                       // seconds in the current mode
float  simT = 0;                        // fair clock

// the player (a villager): position on the ground, viewing direction
V3    pos = SPAWN;
float yaw = 0, pitch = -0.05f;          // yaw 0 = looking north (-z)
float lookYaw = 0, lookPitch = 0;       // extra look while sitting on a ride
constexpr float EYE = 1.62f, BODY_R = 0.4f;

// cursor handling: hidden while walking with the keys, back as soon as the mouse moves
bool   cursorHidden = false;
double lastCx = 0, lastCy = 0;
// touchpad / mouse: a tap uses things, press-and-drag looks around
bool   pressing = false, dragging = false;
float  pressX = 0, pressY = 0, dragX = 0, dragY = 0;
float  walkPhase = 0;

// views: first person (default), behind you (you see yourself), angled from above, top view
enum class View { First, Behind, Angled, Top };
View  view = View::First;
const char* viewName(View v) { return v == View::First ? "First person" : v == View::Behind ? "Behind me" : v == View::Angled ? "Angled" : "Top view"; }
bool  helpOpen = false, helpSeen = false;
float crowd = 1.0f;                      // how many people are out at this hour (0..1)

// on-screen buttons (bottom right): VIEW and ? (help)
constexpr float VB_X0 = 1.06f, VB_X1 = 1.74f, VB_Y0 = -0.93f, VB_Y1 = -0.84f;     // view button
constexpr float HB_X0 = 0.94f, HB_X1 = 1.03f;                                    // help button (same height)
bool overButton(const ui::Mouse& m)
{
    return m.y > VB_Y0 - 0.12f && m.y < VB_Y1 + 0.0f && m.x > HB_X0 - 0.02f;   // view, help and the ticket badge above them
}

// held things (they stay in the fair)
Attr  held = Attr::COUNT; int bites = 0;
bool  hasBalloon = false; Color balloonColor = rgb(1, 0.3f, 0.3f);

// messages
char  toastText[120] = ""; float toastT = -100;
void toast(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void toast(const char* fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    std::vsnprintf(toastText, sizeof(toastText), fmt, ap);
    va_end(ap);
    toastT = simT;
}

// animated rides (they always run; you join them)
float ferrisAngle = 0, carouselAngle = 0, chairPhi = 0, chairW = 0.6f, chairTheta = 0;
constexpr float FERRIS_W = 0.17f, CAROUSEL_W = 0.45f;

// the ride you are on
Attr  ride = Attr::COUNT;
int   seat = -1;                         // gondola / horse / chair index
float rideLen = 0;

// the mirror hall ticket (lets you through the door for a while)
float mirrorPass = 0;

// hover / picking
struct Spot { Attr a; V3 c; float r; };
std::vector<Spot> spots;
int hoverSpot = -1;
bool lineup = false;                     // test view: one villager of every outfit in a row

// ---------------------------------------------------------------------------
// games
// ---------------------------------------------------------------------------
struct Shot { V3 p, v; bool live = false; float t = 0; };
struct Target { V3 p; bool hit = false; float fallT = 0; V3 fallV; Color c; };
Attr  gameA = Attr::COUNT;
int   throwsLeft = 0, gameHits = 0;
float gameOverT = -1;                    // > 0: showing the result
std::vector<Target> targets;
std::vector<V3> ringsOnTable;             // where the rings ended (on a bottle or the table)
Shot  shot;
int   pickedDuck = -1;
struct Spark { V3 p, v; float life; Color c; };
std::vector<Spark> sparks;                // balloon pops + fireworks
float fireworkT = 0;

V3 gameStall(Attr a)
{
    switch (a)
    {
    case Attr::Darts:    return DARTS;
    case Attr::Coconut:  return COCONUT;
    case Attr::RingToss: return RINGTOSS;
    default:             return DUCKPOND;
    }
}
V3 gameEye(Attr a)                          // where you stand to play
{
    if (a == Attr::DuckPond) return DUCKPOND + V3(-3.6f, EYE + 0.4f, 0);
    return gameStall(a) + V3(-3.1f, EYE, 0);
}

float frand(uint32_t& s) { s = s * 1664525u + 1013904223u; return (s >> 8) * (1.0f / 16777216.0f); }

// ---------------------------------------------------------------------------
// villagers walking around (crowd)
// ---------------------------------------------------------------------------
struct Npc { V3 p, goal; float speed, phase, wait, yaw; Look look; bool balloon; };
std::vector<Npc> npcs;
const V3 POIS[] = {CANDY + V3(3, 0, 0), ICECREAM + V3(3, 0, 0), POPCORN + V3(3, 0, 0), DARTS + V3(-3.2f, 0, 0), COCONUT + V3(-3.2f, 0, 0),
                   RINGTOSS + V3(-3.2f, 0, 0), FOUNTAIN + V3(0, 0, 7.5f), FOUNTAIN + V3(-7, 0, -2), FOUNTAIN + V3(7, 0, 2),
                   FERRIS + V3(0, 0, 4.2f), CAROUSEL + V3(0, 0, 7.5f), HELTER + V3(-5.5f, 0, 2), CHAIRS + V3(10.5f, 0, 0),
                   CIRCUS + V3(0, 0, CIRCUS_R + 2.5f), MIRRORS + V3(-MIRRORS_HW - 2.5f, 0, 0), DUCKPOND + V3(-3.5f, 0, 0), BOOTH + V3(-3, 0, 0)};
constexpr int NPOI = (int)(sizeof(POIS) / sizeof(POIS[0]));

void initNpcs()
{
    uint32_t s = 4242u;
    for (int i = 0; i < 40; i++)
    {
        Npc n;
        n.p = POIS[i % NPOI] + V3((frand(s) - 0.5f) * 4.0f, 0, (frand(s) - 0.5f) * 4.0f);
        n.goal = POIS[(i * 7 + 3) % NPOI];
        n.speed = 1.0f + 0.5f * frand(s);
        n.phase = frand(s) * 6.0f;
        n.wait = frand(s) * 4.0f;
        n.yaw = 0;
        n.look = lookFor(40 + i);
        n.balloon = i % 6 == 0;
        npcs.push_back(n);
    }
}

// push a circle out of the obstacles (circle-circle and circle-AABB collision)
void resolve(V3& p, float r)
{
    for (const Circle& c : circles())
    {
        const float dx = p.x - c.x, dz = p.z - c.z, d = std::sqrt(dx * dx + dz * dz), m = c.r + r;
        if (d < m && d > 1e-5f) { p.x = c.x + dx / d * m; p.z = c.z + dz / d * m; }
    }
    auto boxPush = [&](const Box& b)
    {
        const float cx = std::max(b.x0, std::min(b.x1, p.x)), cz = std::max(b.z0, std::min(b.z1, p.z));   // closest point
        const float dx = p.x - cx, dz = p.z - cz, d = std::sqrt(dx * dx + dz * dz);
        if (d < r)
        {
            if (d > 1e-5f) { p.x = cx + dx / d * r; p.z = cz + dz / d * r; }
            else                                                                       // centre inside: out the nearest side
            {
                const float l = p.x - b.x0, rr = b.x1 - p.x, t = p.z - b.z0, bb = b.z1 - p.z, m = std::min(std::min(l, rr), std::min(t, bb));
                if (m == l) p.x = b.x0 - r; else if (m == rr) p.x = b.x1 + r; else if (m == t) p.z = b.z0 - r; else p.z = b.z1 + r;
            }
        }
    };
    for (const Box& b : boxes()) boxPush(b);
    if (mirrorPass <= 0.0f)                                                            // turnstile closed
        boxPush(Box{MIRRORS.x - MIRRORS_HW - 0.3f, MIRRORS.z - 1.2f, MIRRORS.x - MIRRORS_HW + 0.3f, MIRRORS.z + 1.2f});
    p.x = std::max(-EDGE + 0.6f, std::min(EDGE - 0.6f, p.x));
    p.z = std::max(-EDGE + 0.6f, std::min(EDGE - 0.6f, p.z));
}

bool insideHall(const V3& p)
{
    return p.x > MIRRORS.x - MIRRORS_HW && p.x < MIRRORS.x + MIRRORS_HW && p.z > MIRRORS.z - MIRRORS_HD && p.z < MIRRORS.z + MIRRORS_HD;
}

bool npcOut(int i) { return cg::hashU((uint32_t)i * 2654435761u + 11u) < crowd; }   // is this villager at the fair now?

void updateNpcs(float dt)
{
    for (size_t i = 0; i < npcs.size(); i++)
    {
        Npc& n = npcs[i];
        if (!npcOut((int)i)) continue;
        if (n.wait > 0) { n.wait -= dt; continue; }
        V3 d = n.goal - n.p; d.y = 0;
        const float L = cg::len(d);
        if (L < 0.6f)
        {
            n.wait = 2.0f + 5.0f * cg::hashU((uint32_t)(i * 31 + (int)(simT * 3)));
            n.goal = POIS[(int)(cg::hashU((uint32_t)(i * 17 + (int)(simT * 7))) * NPOI) % NPOI] + V3((cg::hashU((uint32_t)i * 3u + (uint32_t)simT) - 0.5f) * 3.0f, 0, 0);
            continue;
        }
        V3 step = d / L;
        for (size_t j = 0; j < npcs.size(); j++)                                        // separation from the others
        {
            if (j == i || !npcOut((int)j)) continue;
            V3 o = n.p - npcs[j].p; o.y = 0;
            const float ol = cg::len(o);
            if (ol < 1.0f && ol > 1e-4f) step += o / ol * (1.0f - ol);
        }
        V3 o = n.p - pos; o.y = 0;                                                       // ... and from you
        if (cg::len(o) < 1.2f && cg::len(o) > 1e-4f) step += o / cg::len(o);
        step = cg::normalize(step);
        n.p += step * (n.speed * dt);
        resolve(n.p, 0.35f);
        n.phase += dt * n.speed * 5.0f;
        const float want = std::atan2(step.x, step.z);                                   // villager model faces +z at yaw 0
        float dy = want - n.yaw;
        while (dy > gfx::PI) dy -= gfx::TAU;
        while (dy < -gfx::PI) dy += gfx::TAU;
        n.yaw += dy * std::min(1.0f, dt * 6.0f);
    }
}

// ---------------------------------------------------------------------------
// camera
// ---------------------------------------------------------------------------
V3 forwardOf(float y, float p) { return V3(std::sin(y) * std::cos(p), std::sin(p), -std::cos(y) * std::cos(p)); }

g3d::Camera camera()
{
    g3d::Camera c;
    c.fovy = 1.05f;
    c.zNear = 0.08f;
    c.zFar = 400.0f;
    V3 eye = pos + V3(0, EYE, 0);
    V3 fwd = forwardOf(yaw, pitch);
    V3 up(0, 1, 0);
    if (mode == Mode::Walk && view != View::First)
    {
        const V3 fh(std::sin(yaw), 0, -std::cos(yaw));                    // forward along the ground
        const V3 head = pos + V3(0, 1.5f, 0);
        if (view == View::Behind) { eye = head - fh * 3.8f + V3(0, 1.1f + 2.0f * std::max(0.0f, -pitch), 0); fwd = cg::normalize(head + fh * 3.0f + V3(0, 2.5f * pitch, 0) - eye); }
        if (view == View::Angled) { eye = pos - fh * 11.0f + V3(0, 10.0f, 0); fwd = cg::normalize(pos + V3(0, 1.0f, 0) - eye); }
        if (view == View::Top)    { eye = pos + V3(0, 34.0f, 0); fwd = V3(0, -1, 0); up = fh; }   // the way you face points up the screen
    }
    else switch (mode)
    {
    case Mode::Enter:                                                     // fly down from above the gate
    {
        const float u = std::min(1.0f, modeT / 2.5f), e = u * u * (3 - 2 * u);
        eye = cg::lerp(V3(0, 26, 78), pos + V3(0, EYE, 0), e);
        fwd = cg::normalize(cg::lerp(cg::normalize(V3(0, -0.45f, -1)), forwardOf(yaw, pitch), e));
        break;
    }
    case Mode::Ride:
    {
        V3 base(0, 0, 0), dir(0, 0, 1);
        float roll = 0;
        if (ride == Attr::FerrisWheel)  { base = ferrisGondola(ferrisAngle, seat) - V3(0, 0.75f, 0.1f); dir = V3(0, -0.15f, 1); }
        if (ride == Attr::Carousel)
        {
            base = carouselHorse(carouselAngle, simT, seat) + V3(0, 1.05f, 0);
            const float a = carouselAngle + gfx::TAU * seat / 8.0f;
            dir = V3(-std::sin(a), -0.05f, std::cos(a));
        }
        if (ride == Attr::ChairSwing)
        {
            base = chairPos(chairPhi, chairTheta, seat) + V3(0, 0.75f, 0);
            const float a = chairPhi + gfx::TAU * seat / 12.0f;
            dir = V3(-std::sin(a), -0.1f, std::cos(a));
            roll = -0.5f * chairTheta;                                    // you lean out with the chair
        }
        if (ride == Attr::HelterSkelter)
        {
            if (modeT < 2.5f)      { base = HELTER + V3(-3.0f, EYE, 0); dir = V3(1, 0.4f, 0); }            // climbing (screen dims)
            else if (modeT < 4.0f) { base = helterSlide(0.0f) + V3(0, 1.0f, 0); V3 t; helterSlide(0.02f, &t); dir = t + V3(0, 0.3f, 0); }
            else
            {
                const float u = std::min(1.0f, std::pow((modeT - 4.0f) / 6.5f, 1.35f));   // speeding up as you go down
                V3 t; base = helterSlide(u, &t) + V3(0, 0.85f, 0);
                dir = t;
                roll = 0.22f;
            }
        }
        dir = cg::normalize(dir);
        const float by = std::atan2(dir.x, -dir.z), bp = std::asin(std::max(-1.0f, std::min(1.0f, dir.y)));
        eye = base;
        fwd = forwardOf(by + lookYaw, std::max(-1.3f, std::min(1.3f, bp + lookPitch)));
        up = cg::Mat4::rotate(roll, fwd).dir(V3(0, 1, 0));
        break;
    }
    case Mode::Circus:
        eye = CIRCUS + V3(0, 2.6f, 7.4f);
        fwd = forwardOf(lookYaw, 0.05f + lookPitch);                       // facing the ring (north)
        break;
    case Mode::Game:
    {
        eye = gameEye(gameA);
        const V3 tgt = gameA == Attr::DuckPond ? DUCKPOND + V3(0, 0.6f, 0) : gameStall(gameA) + V3(1.2f, 1.45f, 0);
        fwd = cg::normalize(tgt - eye);
        break;
    }
    default: break;
    }
    c.eye = eye;
    c.target = eye + fwd;
    c.up = up;
    return c;
}

// ---------------------------------------------------------------------------
// spots you can click (bounding spheres for ray picking)
// ---------------------------------------------------------------------------
void buildSpots()
{
    spots = {
        {Attr::Booth, BOOTH + V3(-1.2f, 1.5f, 0), 1.4f},
        {Attr::CottonCandy, CANDY + V3(1.5f, 1.4f, 0), 1.6f}, {Attr::IceCream, ICECREAM + V3(1.5f, 1.4f, 0), 1.6f},
        {Attr::Popcorn, POPCORN + V3(1.5f, 1.4f, 0), 1.6f}, {Attr::Balloon, BALLOONS + V3(0.3f, 2.2f, 0.2f), 1.4f},
        {Attr::Tea, TEA + V3(1.5f, 1.4f, 0), 1.6f}, {Attr::Juice, JUICE + V3(1.5f, 1.4f, 0), 1.6f},
        {Attr::Darts, DARTS + V3(-1.0f, 1.6f, 0), 2.0f}, {Attr::Coconut, COCONUT + V3(-1.0f, 1.6f, 0), 2.0f},
        {Attr::RingToss, RINGTOSS + V3(-1.0f, 1.6f, 0), 2.0f}, {Attr::DuckPond, DUCKPOND + V3(0, 0.9f, 0), 2.6f},
        {Attr::FerrisWheel, FERRIS + V3(0, 1.5f, 2.5f), 3.0f}, {Attr::Carousel, CAROUSEL + V3(0, 2.0f, 0), CAROUSEL_R},
        {Attr::HelterSkelter, HELTER + V3(-2.2f, 1.5f, 0), 2.6f}, {Attr::ChairSwing, CHAIRS + V3(0, 3.0f, 0), 5.0f},
        {Attr::Circus, CIRCUS + V3(0, 2.0f, CIRCUS_R), 2.6f}, {Attr::Mirrors, MIRRORS + V3(-MIRRORS_HW, 2.0f, 0), 2.0f},
    };
}

// ---------------------------------------------------------------------------
// starting things
// ---------------------------------------------------------------------------
void startGame(Attr a)
{
    mode = Mode::Game; modeT = 0;
    gameA = a; throwsLeft = a == Attr::DuckPond ? 1 : fair::THROWS; gameHits = 0; gameOverT = -1;
    targets.clear(); ringsOnTable.clear(); shot.live = false; pickedDuck = -1;
    const V3 S = gameStall(a);
    const Color pal[5] = {rgb(0.95f, 0.25f, 0.30f), rgb(0.30f, 0.55f, 0.95f), rgb(0.98f, 0.82f, 0.25f), rgb(0.45f, 0.85f, 0.45f), rgb(0.85f, 0.45f, 0.90f)};
    if (a == Attr::Darts)
        for (int r = 0; r < 3; r++) for (int c = 0; c < 5; c++) targets.push_back(Target{S + V3(1.2f, 1.45f + r * 0.5f, -1.4f + c * 0.7f), false, 0, V3(), pal[(r * 5 + c) % 5]});
    if (a == Attr::Coconut)
        for (int k = 0; k < 3; k++) targets.push_back(Target{S + V3(0.9f, 1.42f, -1.2f + k * 1.2f), false, 0, V3(), rgb(0.45f, 0.30f, 0.18f)});
    if (a == Attr::RingToss)
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) targets.push_back(Target{S + V3(0.05f + i * 0.38f, 1.12f, -0.57f + j * 0.38f), false, 0, V3(), pal[(i + j) % 5]});
    if (a == Attr::DuckPond)
        for (int k = 0; k < 10; k++) targets.push_back(Target{V3(), false, 0, V3(), pal[k % 5]});
}

void startRide(Attr a)
{
    mode = a == Attr::Circus ? Mode::Circus : Mode::Ride;
    modeT = 0; ride = a; lookYaw = 0; lookPitch = 0;
    switch (a)
    {
    case Attr::FerrisWheel:                                               // board the gondola now at the bottom
    {
        float best = 1e9f;
        for (int k = 0; k < 12; k++) { const float y = ferrisGondola(ferrisAngle, k).y; if (y < best) { best = y; seat = k; } }
        rideLen = gfx::TAU / FERRIS_W;                                    // one full turn
        break;
    }
    case Attr::Carousel:    seat = 1; rideLen = 26.0f; break;
    case Attr::ChairSwing:  seat = 0; rideLen = 24.0f; break;
    case Attr::HelterSkelter: seat = 0; rideLen = 12.0f; break;
    case Attr::Circus:      seat = 0; rideLen = 34.0f; break;
    default: break;
    }
}

void endRide()
{
    // step off next to the ride
    switch (ride)
    {
    case Attr::FerrisWheel:   pos = FERRIS + V3(0, 0, 4.5f); yaw = 0; break;
    case Attr::Carousel:      pos = CAROUSEL + V3(0, 0, 8.0f); yaw = 0; break;
    case Attr::ChairSwing:    pos = CHAIRS + V3(10.6f, 0, 0); yaw = -1.57f; break;
    case Attr::HelterSkelter: pos = HELTER + V3(3.4f, 0, 4.2f); yaw = 0.0f; break;
    case Attr::Circus:        pos = CIRCUS + V3(0, 0, CIRCUS_R + 2.0f); yaw = gfx::PI; break;
    default: break;
    }
    pitch = -0.05f;
    resolve(pos, BODY_R);
    mode = Mode::Walk; modeT = 0; ride = Attr::COUNT; seat = -1;
    toast("Hope you enjoyed it!");
}

void use(Attr a)
{
    const fair::Info& in = fair::info(a);
    if (a == Attr::Booth) { mode = Mode::Booth; modeT = 0; return; }
    if (!fair::pay(a))
    {
        toast("%s costs %d ticket%s - you have %d. Buy more at the ticket booth by the gate.", in.name, in.price, in.price > 1 ? "s" : "", fair::tickets());
        return;
    }
    switch (in.kind)
    {
    case fair::Kind::Food:
        if (a == Attr::Balloon)
        {
            const Color bc[5] = {rgb(0.95f, 0.25f, 0.30f), rgb(0.30f, 0.55f, 0.95f), rgb(0.98f, 0.82f, 0.25f), rgb(0.45f, 0.85f, 0.45f), rgb(0.85f, 0.45f, 0.90f)};
            hasBalloon = true; balloonColor = bc[(int)(simT * 3) % 5];
            toast("A balloon! It floats along with you.");
        }
        else { held = a; bites = 3; toast("Yum! Click anywhere to take a bite."); }
        break;
    case fair::Kind::Game: startGame(a); break;
    case fair::Kind::Ride: startRide(a); break;
    case fair::Kind::Show:
        if (a == Attr::Mirrors) { mirrorPass = 90.0f; toast("The turnstile is open - walk in and look at the mirrors!"); }
        else startRide(a);
        break;
    default: break;
    }
}

// ---------------------------------------------------------------------------
// game play: throws, flight, hits
// ---------------------------------------------------------------------------
void finishGame()
{
    bool win = false;
    fair::Prize prize = fair::Prize::Teddy;
    switch (gameA)
    {
    case Attr::Darts:    win = fair::dartsWin(gameHits);   prize = fair::Prize::Teddy; break;
    case Attr::Coconut:  win = fair::coconutWin(gameHits); prize = fair::Prize::Bunny; break;
    case Attr::RingToss: win = gameHits >= 1;              prize = fair::Prize::StarWand; break;
    default:             win = true;                       prize = fair::duckPrize(pickedDuck); break;
    }
    if (win) { fair::addPrize(prize); toast("You won a %s! It is on your prize shelf (gift button, top right).", fair::prizeName(prize)); }
    else       toast("So close! Try again for %d ticket%s.", fair::info(gameA).price, fair::info(gameA).price > 1 ? "s" : "");
    gameOverT = 2.8f;
}

void throwAt(const cg::Ray& r)
{
    const V3 S = gameStall(gameA);
    const V3 eye = gameEye(gameA);
    const V3 start = eye + r.d * 0.4f + V3(0, -0.15f, 0);
    if (gameA == Attr::DuckPond)
    {
        float best = 1e9f;
        for (int k = 0; k < (int)targets.size(); k++)
        {
            const float d = cg::raySphere(r, targets[k].p, 0.35f);
            if (d >= 0 && d < best) { best = d; pickedDuck = k; }
        }
        if (pickedDuck >= 0) { targets[pickedDuck].hit = true; throwsLeft = 0; gameHits = 1; finishGame(); }
        return;
    }
    // aim point: where the ray meets the target plane (board / posts / table)
    V3 aim;
    float flight = 0.4f;
    if (gameA == Attr::RingToss)
    {
        const float t = cg::rayPlane(r, V3(0, 1, 0), -1.25f);
        if (t < 0) return;
        aim = r.at(t);
        uint32_t s = (uint32_t)(simT * 1000.0f);
        aim += V3((frand(s) - 0.5f) * 0.10f, 0, (frand(s) - 0.5f) * 0.10f);      // a little scatter: it is a real throw
        flight = 0.75f;
    }
    else
    {
        const float planeX = gameA == Attr::Darts ? S.x + 1.2f : S.x + 0.9f;
        const float t = cg::rayPlane(r, V3(-1, 0, 0), planeX);
        if (t < 0) return;
        aim = r.at(t);
        flight = gameA == Attr::Darts ? 0.30f : 0.55f;
    }
    shot.p = start;
    shot.v = fair::launchVelocity(start, aim, flight);                    // a real arc that ends at the aim point
    shot.live = true; shot.t = 0;
    throwsLeft--;
}

void popSparks(const V3& p, const Color& c, int n, float speed)
{
    uint32_t s = (uint32_t)(p.x * 1000 + p.y * 7000 + simT * 100);
    for (int i = 0; i < n; i++)
    {
        const V3 d = cg::normalize(V3(frand(s) - 0.5f, frand(s) - 0.5f, frand(s) - 0.5f));
        sparks.push_back(Spark{p, d * (speed * (0.5f + frand(s))), 1.0f + 0.6f * frand(s), c});
    }
}

void updateGame(float dt)
{
    // ducks circle in the trough
    if (gameA == Attr::DuckPond)
        for (int k = 0; k < (int)targets.size(); k++)
        {
            Target& d = targets[k];
            const float a = simT * 0.35f + gfx::TAU * k / targets.size();
            const V3 p = DUCKPOND + V3(1.55f * std::cos(a), 0.85f, 1.55f * std::sin(a));
            d.p = d.hit ? cg::lerp(d.p, DUCKPOND + V3(-1.8f, 1.9f, 0), std::min(1.0f, dt * 3.0f)) : p;
        }
    // falling coconuts
    for (Target& t : targets)
        if (t.hit && gameA == Attr::Coconut && t.fallT < 1.5f)
        {
            t.fallT += dt;
            t.fallV.y -= 9.81f * dt;
            t.p += t.fallV * dt;
            if (t.p.y < 0.2f) { t.p.y = 0.2f; t.fallV = V3(0, 0, 0); }
        }
    // the flying dart / ball / ring
    if (shot.live)
    {
        const V3 prev = shot.p;
        shot.t += dt;
        shot.v.y -= 9.81f * dt;
        shot.p += shot.v * dt;
        const V3 S = gameStall(gameA);
        bool stop = false;
        if (gameA == Attr::Darts || gameA == Attr::Coconut)
        {
            for (Target& t : targets)
                if (!t.hit && fair::segmentHitsSphere(prev, shot.p, t.p, gameA == Attr::Darts ? 0.2f : 0.22f))
                {
                    t.hit = true; gameHits++;
                    if (gameA == Attr::Darts) popSparks(t.p, t.c, 40, 2.5f);
                    else t.fallV = V3(2.2f, 1.5f, 0);
                    stop = gameA == Attr::Darts ? false : true;
                }
            if (shot.p.x > S.x + (gameA == Attr::Darts ? 1.25f : 1.6f) || shot.p.y < 0.1f) stop = true;
        }
        if (gameA == Attr::RingToss && shot.v.y < 0 && shot.p.y <= 1.25f)
        {
            // landed: does it ring a bottle?
            int best = -1; float bd = 1e9f;
            for (int k = 0; k < (int)targets.size(); k++)
            {
                const float dx = shot.p.x - targets[k].p.x, dz = shot.p.z - targets[k].p.z, d = dx * dx + dz * dz;
                if (d < bd) { bd = d; best = k; }
            }
            if (best >= 0 && fair::ringOnBottle(shot.p.x - targets[best].p.x, shot.p.z - targets[best].p.z) && !targets[best].hit)
            {
                targets[best].hit = true; gameHits++;
                ringsOnTable.push_back(targets[best].p + V3(0, 0.22f, 0));
                toast("Ringed it!");
            }
            else ringsOnTable.push_back(V3(shot.p.x, 1.05f, shot.p.z));
            stop = true;
        }
        if (shot.t > 2.0f) stop = true;
        if (stop) shot.live = false;
        if (!shot.live && throwsLeft == 0 && gameOverT < 0) finishGame();
    }
    if (gameOverT > 0)
    {
        gameOverT -= dt;
        if (gameOverT <= 0)
        {
            mode = Mode::Walk; modeT = 0;
            pos = V3(gameEye(gameA).x, 0, gameEye(gameA).z);
            yaw = gameA == Attr::DuckPond ? 1.57f : 1.57f;
            gameA = Attr::COUNT;
        }
    }
}

void drawGame()
{
    if (gameA == Attr::COUNT) return;
    const V3 S = gameStall(gameA);
    if (gameA == Attr::Darts)
    {
        g3d::color(rgb(0.95f, 0.92f, 0.85f)); g3d::box(S + V3(1.32f, 1.95f, 0), V3(0.05f, 1.8f, 3.8f));   // board
        g3d::material(0.8f, 60.0f);
        for (const Target& t : targets) if (!t.hit) { g3d::color(t.c); glPushMatrix(); glTranslatef(t.p.x, t.p.y, t.p.z); glScalef(0.17f, 0.21f, 0.17f); g3d::sphere(V3(0, 0, 0), 1.0f); glPopMatrix(); }
        g3d::material(0.25f, 24.0f);
    }
    if (gameA == Attr::Coconut)
    {
        g3d::color(rgb(0.55f, 0.40f, 0.25f));
        for (int k = 0; k < 3; k++) g3d::cylinder(S + V3(0.9f, 0, -1.2f + k * 1.2f), 0.06f, 1.25f);
        g3d::color(rgb(0.45f, 0.30f, 0.18f));
        for (const Target& t : targets) g3d::sphere(t.p, 0.17f);
    }
    if (gameA == Attr::RingToss)
    {
        g3d::color(rgb(0.30f, 0.20f, 0.45f)); g3d::box(S + V3(0.62f, 0.5f, 0), V3(1.8f, 1.0f, 1.8f));      // table
        g3d::material(0.9f, 90.0f);
        for (const Target& t : targets)
        {
            g3d::color(Color{t.c.r * 0.6f, t.c.g * 0.8f, t.c.b * 0.6f, 1.0f});
            g3d::cylinder(V3(t.p.x, 1.0f, t.p.z), 0.07f, 0.2f);
            g3d::cylinder(V3(t.p.x, 1.2f, t.p.z), 0.03f, 0.12f);
        }
        g3d::material(0.25f, 24.0f);
        g3d::color(rgb(0.98f, 0.82f, 0.25f));
        for (const V3& r : ringsOnTable) g3d::torus(r, 0.12f, 0.018f);
    }
    if (gameA == Attr::DuckPond)
    {
        for (int k = 0; k < (int)targets.size(); k++)
        {
            glPushMatrix();
            glTranslatef(targets[k].p.x, targets[k].p.y, targets[k].p.z);
            glScalef(1.6f, 1.6f, 1.6f);
            fairw::drawPrize(fair::Prize::RubberDuck, simT * 0.35f + gfx::TAU * k / targets.size() + gfx::PI);
            glPopMatrix();
        }
    }
    if (shot.live)
    {
        if (gameA == Attr::Darts) { g3d::color(rgb(0.9f, 0.2f, 0.2f)); g3d::beam(shot.p - cg::normalize(shot.v) * 0.25f, shot.p, 0.015f); }
        if (gameA == Attr::Coconut) { g3d::color(rgb(0.95f, 0.95f, 0.95f)); g3d::sphere(shot.p, 0.07f); }
        if (gameA == Attr::RingToss) { g3d::color(rgb(0.98f, 0.82f, 0.25f)); g3d::torus(shot.p, 0.12f, 0.018f); }
    }
}

// ---------------------------------------------------------------------------
// fireworks (night): a rocket climbs, then bursts into a particle shell
// ---------------------------------------------------------------------------
void updateSparks(float dt, bool night)
{
    const float hr = theme::localHour();
    if (night && (hr >= 19.0f || hr < 1.0f))                                 // fireworks in the evening, until 1 am
    {
        fireworkT -= dt;
        if (fireworkT <= 0)
        {
            fireworkT = 2.8f;
            uint32_t s = (uint32_t)(simT * 977.0f);
            const Color cs[5] = {rgb(1, 0.3f, 0.3f), rgb(1, 0.85f, 0.3f), rgb(0.4f, 0.7f, 1), rgb(0.5f, 1, 0.5f), rgb(1, 0.5f, 1)};
            const Color c = cs[(int)(frand(s) * 5) % 5];
            // always over the fairground: the burst stays well inside the fence (EDGE), so no spark leaves the fair
            const float inner = EDGE - 16.0f;
            const float bx = (frand(s) - 0.5f) * 2.0f * inner, bz = (frand(s) - 0.5f) * 2.0f * inner;
            if (frand(s) < 0.6f)
            {
                // high in the sky: a round shell that blooms in every direction (vertically too)
                popSparks(V3(bx, 28.0f + 8.0f * frand(s), bz), c, 140, 9.0f);
            }
            else
            {
                // low over the fair: a flat ring that blooms horizontally, parallel to the ground
                const V3 at(bx, 13.0f + 3.0f * frand(s), bz);
                for (int i = 0; i < 110; i++)
                {
                    const float a = 6.2832f * i / 110.0f, sp = 7.0f * (0.85f + 0.3f * frand(s));
                    sparks.push_back(Spark{at, V3(std::cos(a) * sp, (frand(s) - 0.5f) * 1.2f, std::sin(a) * sp), 1.1f + 0.5f * frand(s), c});
                }
            }
        }
    }
    for (Spark& p : sparks)
    {
        p.v.y -= 9.81f * 0.35f * dt;
        p.v = p.v * (1.0f - 0.8f * dt);                                       // air drag
        p.p += p.v * dt;
        p.life -= dt;
    }
    sparks.erase(std::remove_if(sparks.begin(), sparks.end(), [](const Spark& s) { return s.life <= 0; }), sparks.end());
}

void drawSparks()
{
    glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_POINT_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDepthMask(GL_FALSE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);                                        // additive glow
    glPointSize(3.0f);
    glBegin(GL_POINTS);
    for (const Spark& s : sparks) { glColor4f(s.c.r, s.c.g, s.c.b, std::min(1.0f, s.life)); glVertex3f(s.p.x, s.p.y, s.p.z); }
    glEnd();
    glPopAttrib();
}

// ---------------------------------------------------------------------------
// hall of mirrors: planar reflections with the stencil buffer
// ---------------------------------------------------------------------------
struct Mirror { V3 c, n, u; float w, h; float stretchU, stretchV; const char* name; };
const Mirror MIRRORS_LIST[] = {
    {V3(MIRRORS.x - 2.4f, 2.0f, MIRRORS.z - MIRRORS_HD + 0.21f), V3(0, 0, 1), V3(1, 0, 0), 3.0f, 3.2f, 1.0f, 1.0f, "plain"},
    {V3(MIRRORS.x + 2.0f, 2.0f, MIRRORS.z - MIRRORS_HD + 0.21f), V3(0, 0, 1), V3(1, 0, 0), 3.0f, 3.2f, 0.75f, 1.45f, "tall"},
    {V3(MIRRORS.x + MIRRORS_HW - 0.21f, 2.0f, MIRRORS.z), V3(-1, 0, 0), V3(0, 0, 1), 4.0f, 3.2f, 1.45f, 0.65f, "wide"},
    {V3(MIRRORS.x + 1.0f, 2.0f, MIRRORS.z + MIRRORS_HD - 0.21f), V3(0, 0, -1), V3(1, 0, 0), 4.0f, 3.2f, 1.0f, 1.0f, "plain"},
};

void mirrorQuad(const Mirror& m)
{
    const V3 v(0, 1, 0);
    const V3 a = m.c - m.u * (m.w * 0.5f) - v * (m.h * 0.5f), b = m.c + m.u * (m.w * 0.5f) - v * (m.h * 0.5f);
    const V3 c = m.c + m.u * (m.w * 0.5f) + v * (m.h * 0.5f), d = m.c - m.u * (m.w * 0.5f) + v * (m.h * 0.5f);
    glNormal3f(m.n.x, m.n.y, m.n.z);
    glBegin(GL_QUADS);
    glVertex3f(a.x, a.y, a.z); glVertex3f(b.x, b.y, b.z); glVertex3f(c.x, c.y, c.z); glVertex3f(d.x, d.y, d.z);
    glEnd();
}

void drawHallContents(bool withMe)
{
    drawMirrorHall(false);
    if (withMe) drawVillager(pos, std::atan2(std::sin(yaw), -std::cos(yaw)), 0.0f, lookPlayer(game::playerWoman()), hasBalloon);   // you
}

void drawMirrors()
{
    for (const Mirror& m : MIRRORS_LIST)
    {
        if (cg::dot(pos + V3(0, EYE, 0) - m.c, m.n) <= 0) continue;        // you are behind it
        // 1) mark the mirror's pixels in the stencil buffer (no colour, no depth)
        glClearStencil(0);
        glClear(GL_STENCIL_BUFFER_BIT);
        glEnable(GL_STENCIL_TEST);
        glStencilFunc(GL_ALWAYS, 1, 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glDepthMask(GL_FALSE);
        mirrorQuad(m);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_TRUE);
        // 2) clear the depth there, then draw the room reflected about the mirror plane (only where stencil = 1)
        glStencilFunc(GL_EQUAL, 1, 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
        glDepthFunc(GL_ALWAYS); glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glDepthRange(1.0, 1.0); mirrorQuad(m); glDepthRange(0.0, 1.0);    // push the mirror area to the far plane
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glDepthFunc(GL_LEQUAL);
        const float d = -cg::dot(m.n, m.c);
        cg::Mat4 R = cg::reflectPlane(m.n, d);
        // funny mirrors: stretch the reflection along the mirror's own axes, about its centre
        const V3 v(0, 1, 0);
        cg::Mat4 S;
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++)
        {
            const float U[3] = {m.u.x, m.u.y, m.u.z}, Vv[3] = {v.x, v.y, v.z}, Nn[3] = {m.n.x, m.n.y, m.n.z};
            S.at(i, j) = m.stretchU * U[i] * U[j] + m.stretchV * Vv[i] * Vv[j] + Nn[i] * Nn[j];
        }
        const cg::Mat4 M = cg::Mat4::translate(m.c) * S * cg::Mat4::translate(m.c * -1.0f) * R;
        const GLdouble plane[4] = {-m.n.x, -m.n.y, -m.n.z, cg::dot(m.n, m.c)};   // keep only what is behind the glass
        glClipPlane(GL_CLIP_PLANE0, plane);
        glEnable(GL_CLIP_PLANE0);
        glPushMatrix();
        glMultMatrixf(M.m);
        glFrontFace(GL_CW);                                                   // a reflection flips the winding
        drawHallContents(true);
        glFrontFace(GL_CCW);
        glPopMatrix();
        glDisable(GL_CLIP_PLANE0);
        glDisable(GL_STENCIL_TEST);
        // 3) the glass itself: a faint blue sheen over the reflection
        glDisable(GL_LIGHTING);
        glColor4f(0.75f, 0.85f, 1.0f, 0.12f);
        mirrorQuad(m);
        glEnable(GL_LIGHTING);
        g3d::color(rgb(0.85f, 0.70f, 0.25f));                                 // gold frame
        const V3 e = m.c - m.n * 0.02f;
        g3d::beam(e - m.u * (m.w * 0.5f) - v * (m.h * 0.5f), e + m.u * (m.w * 0.5f) - v * (m.h * 0.5f), 0.06f);
        g3d::beam(e - m.u * (m.w * 0.5f) + v * (m.h * 0.5f), e + m.u * (m.w * 0.5f) + v * (m.h * 0.5f), 0.06f);
        g3d::beam(e - m.u * (m.w * 0.5f) - v * (m.h * 0.5f), e - m.u * (m.w * 0.5f) + v * (m.h * 0.5f), 0.06f);
        g3d::beam(e + m.u * (m.w * 0.5f) - v * (m.h * 0.5f), e + m.u * (m.w * 0.5f) + v * (m.h * 0.5f), 0.06f);
    }
}

bool built = false;
void ensureBuilt()
{
    if (built) return;
    built = true;
    fairw::build();
    buildSpots();
    initNpcs();
}

// draws ui text with a dark pill behind it
void label(float x, float y, float px, const Color& c, const char* s, float bgA = 0.75f)
{
    const float w = ui::textWidth(s, px) * 0.5f + 0.025f;
    gfx::setColor(rgb(0.06f, 0.07f, 0.16f, bgA));
    gfx::rect(x - w, y - 0.018f, x + w, y + px * 9.0f + 0.012f);
    ui::drawText(x, y, px, c, s, true);
}

bool button(float x0, float y0, float x1, float y1, const char* s, bool enabled, const ui::Mouse& m)
{
    const bool hov = enabled && m.valid && m.x >= x0 && m.x <= x1 && m.y >= y0 && m.y <= y1;
    gfx::setColor(!enabled ? rgb(0.35f, 0.35f, 0.40f, 0.9f) : hov ? rgb(0.98f, 0.75f, 0.25f) : rgb(0.90f, 0.55f, 0.20f));
    gfx::rect(x0, y0, x1, y1);
    ui::drawText(0.5f * (x0 + x1), 0.5f * (y0 + y1) - 0.022f, 0.0062f, rgb(1, 1, 1, enabled ? 1.0f : 0.6f), s, true);
    return hov && m.pressed;
}
}   // namespace

// ===========================================================================
void cycleView();
void setWindow(GLFWwindow* w) { win = w; }

void enter(double)
{
    ensureBuilt();
    mode = Mode::Enter; modeT = 0;
    pos = SPAWN; yaw = 0; pitch = -0.05f;
    if (fair::firstVisitBonus()) toast("Welcome to the fair! Here are %d free tickets.", fair::WELCOME_TICKETS);
    else toast("Welcome to the fair! You have %d ticket%s.  (? = how to play)", fair::tickets(), fair::tickets() == 1 ? "" : "s");
}

void leave()
{
    held = Attr::COUNT; bites = 0; hasBalloon = false;                         // they stay in the fair
    mode = Mode::Walk; ride = Attr::COUNT; gameA = Attr::COUNT; mirrorPass = 0;
    if (win) glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    cursorHidden = false; pressing = dragging = false;
    inventory::close();
}

void update(double dtd, const ui::Mouse& m)
{
    ensureBuilt();
    const float dt = (float)dtd;
    simT += dt; modeT += dt;
    const bool night = g3d::sunFromClock().night > 0.5f;
        crowd = mosque::jamaahNow().active ? 0.0f : fair::fairCrowd(theme::localHour());   // congregation time: everyone is at the mosque
    fairw::crowdNow = crowd;

    // the rides keep turning
    ferrisAngle += FERRIS_W * dt;
    carouselAngle += CAROUSEL_W * dt;
    {
        float wantW = 0.6f;
        if (mode == Mode::Ride && ride == Attr::ChairSwing)
            wantW = modeT < 5.0f ? 0.6f + 0.65f * modeT / 5.0f : (modeT > rideLen - 5.0f ? 1.25f - 0.65f * (modeT - (rideLen - 5.0f)) / 5.0f : 1.25f);
        chairW += (wantW - chairW) * std::min(1.0f, dt * 2.0f);
        chairPhi += chairW * dt;
        // conical pendulum: solve tan(theta) = w^2 r / g with r = arm + chain * sin(theta) (fixed-point iteration)
        float th = chairTheta;
        for (int i = 0; i < 6; i++) th = cg::conicalAngle(chairW, CHAIRS_ARM + CHAINS * std::sin(th));
        chairTheta = th;
    }
    fairw::updateFountain(dt);
    updateNpcs(dt);
    updateSparks(dt, night);
    if (mirrorPass > 0 && !insideHall(pos)) mirrorPass -= dt;
    if (toastT > simT) toastT = simT;

    // ---- input: keys, and the touchpad / mouse ----
    // tap (press + release without moving) = use what the cursor points at
    // press and drag on the picture             = look around (works on a laptop touchpad)
    double cx = 0, cy = 0;
    bool kb = false, shift = false;
    if (win)
    {
        glfwGetCursorPos(win, &cx, &cy);
        const int keys[8] = {GLFW_KEY_W, GLFW_KEY_A, GLFW_KEY_S, GLFW_KEY_D, GLFW_KEY_UP, GLFW_KEY_DOWN, GLFW_KEY_LEFT, GLFW_KEY_RIGHT};
        for (int k : keys) kb = kb || glfwGetKey(win, k) == GLFW_PRESS;
        shift = glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS || glfwGetKey(win, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
    }
    const bool moved = std::fabs(cx - lastCx) + std::fabs(cy - lastCy) > 1.5;
    // the cursor hides while you walk with the keys and comes back when you move the mouse / touchpad
    if (kb && !cursorHidden && mode == Mode::Walk && !dragging) { cursorHidden = true; if (win) glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_HIDDEN); }
    else if (cursorHidden && (moved || m.pressed)) { cursorHidden = false; if (win) glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_NORMAL); }
    lastCx = cx; lastCy = cy;

    const bool canLook = (mode == Mode::Walk || mode == Mode::Ride || mode == Mode::Circus) && !helpOpen && !inventory::isOpen();
    bool tapped = false;                                                     // a press + release that did not drag
    if (m.pressed && m.valid && m.y < 0.82f && !overButton(m)) { pressX = m.x; pressY = m.y; dragX = m.x; dragY = m.y; pressing = true; dragging = false; }
    if (pressing && m.down && canLook)
    {
        if (!dragging && std::fabs(m.x - pressX) + std::fabs(m.y - pressY) > 0.025f) dragging = true;
        if (dragging)
        {
            const float dx = m.x - dragX, dy = m.y - dragY;
            if (mode == Mode::Walk && view != View::Top) { yaw += dx * 1.7f; pitch = std::max(-1.2f, std::min(1.2f, pitch + dy * 1.2f)); }
            else if (mode == Mode::Walk) yaw += dx * 1.7f;
            else { lookYaw += dx * 1.7f; lookPitch = std::max(-1.0f, std::min(1.0f, lookPitch + dy * 1.2f)); }
        }
        dragX = m.x; dragY = m.y;
    }
    if (pressing && (m.released || !m.down)) { tapped = !dragging; pressing = false; dragging = false; }
    if (!canLook && mode != Mode::Game) tapped = false;

    // arrow keys: Left / Right turn (or look around on a ride), Up / Down walk
    if (win && !helpOpen)
    {
        const float turn = (glfwGetKey(win, GLFW_KEY_RIGHT) == GLFW_PRESS ? 1.0f : 0.0f) - (glfwGetKey(win, GLFW_KEY_LEFT) == GLFW_PRESS ? 1.0f : 0.0f);
        if (mode == Mode::Walk) yaw += turn * 1.9f * dt;
        if (mode == Mode::Ride || mode == Mode::Circus)
        {
            lookYaw += turn * 1.5f * dt;
            const float tilt = (glfwGetKey(win, GLFW_KEY_UP) == GLFW_PRESS ? 1.0f : 0.0f) - (glfwGetKey(win, GLFW_KEY_DOWN) == GLFW_PRESS ? 1.0f : 0.0f);
            lookPitch = std::max(-1.0f, std::min(1.0f, lookPitch + tilt * 1.0f * dt));
        }
    }

    switch (mode)
    {
    case Mode::Enter:
        if (modeT > 2.5f) { mode = Mode::Walk; modeT = 0; }
        break;
    case Mode::Walk:
    {
        // ---- walking: W / S or Up / Down forward and back, A / D step sideways ----
        if (win && !helpOpen)
        {
            float f = 0, sd = 0;
            if (glfwGetKey(win, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(win, GLFW_KEY_UP) == GLFW_PRESS) f += 1;
            if (glfwGetKey(win, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(win, GLFW_KEY_DOWN) == GLFW_PRESS) f -= 1;
            if (glfwGetKey(win, GLFW_KEY_D) == GLFW_PRESS) sd += 1;
            if (glfwGetKey(win, GLFW_KEY_A) == GLFW_PRESS) sd -= 1;
            if (f != 0 || sd != 0)
            {
                const V3 fw(std::sin(yaw), 0, -std::cos(yaw)), rt(std::cos(yaw), 0, std::sin(yaw));
                const V3 d = cg::normalize(fw * f + rt * sd);
                pos += d * ((shift ? 8.0f : 4.5f) * dt);
                resolve(pos, BODY_R);
                walkPhase += dt * (shift ? 12.0f : 8.0f);
            }
        }
        // ---- picking: a ray from the camera through the cursor ----
        hoverSpot = -1;
        if (m.valid && !cursorHidden && !dragging && !inventory::isOpen() && !helpOpen && m.y < 0.82f && !overButton(m))
        {
            const cg::Ray r = g3d::mouseRay(m.x, m.y);
            float best = 1e9f;
            for (int i = 0; i < (int)spots.size(); i++)
            {
                const float d = cg::raySphere(r, spots[i].c, spots[i].r);
                const float reach = cg::len(V3(spots[i].c.x - pos.x, 0, spots[i].c.z - pos.z)) - spots[i].r;
                if (d >= 0 && d < best && reach < 6.0f) { best = d; hoverSpot = i; }
            }
            if (tapped)
            {
                if (hoverSpot >= 0) use(spots[hoverSpot].a);
                else if (held != Attr::COUNT && --bites <= 0) { toast("All gone - delicious!"); held = Attr::COUNT; }
            }
        }
        break;
    }
    case Mode::Booth: break;                                                  // the panel handles clicks (drawOverlay)
    case Mode::Ride:
    case Mode::Circus:
        if (modeT >= rideLen) endRide();
        break;
    case Mode::Game:
        if (m.valid && tapped && !shot.live && throwsLeft > 0 && gameOverT < 0 && !inventory::isOpen())
            throwAt(g3d::mouseRay(m.x, m.y));
        updateGame(dt);
        break;
    }
}

// ===========================================================================
void draw(float)
{
    ensureBuilt();
    const g3d::Sun sun = g3d::sunFromClock();
    const bool night = sun.night > 0.5f;
    const g3d::Camera cam = camera();

    if (mode == Mode::Circus)                                             // inside the big top: a dark tent
    {
        gfx::setColor(rgb(0.04f, 0.03f, 0.06f));
        gfx::rect(-gfx::WORLD_W, -1, gfx::WORLD_W, 1);
        g3d::begin(cam);
        g3d::Sun dim = sun; dim.diffuse = rgb(0.12f, 0.10f, 0.14f); dim.ambient = rgb(0.16f, 0.13f, 0.18f); dim.dir = V3(0, 1, 0);
        g3d::applySun(dim);
        g3d::pointLightsOff();
        // spotlights follow the performers: cone cut-off + exponent fall-off
        const float ca = simT * 0.7f;
        const V3 clown = CIRCUS + V3(3.0f * std::cos(ca), 0.45f, 3.0f * std::sin(ca));
        const float th = 0.75f * std::sin(simT * 1.6f);
        const V3 acro = CIRCUS + V3(4.0f * std::sin(th), 10.0f - 4.0f * std::cos(th), -2.5f);
        const V3 rig = CIRCUS + V3(0, 11.5f, 4.0f);
        g3d::spotLight(1, rig, cg::normalize(clown - rig), rgb(1.0f, 0.95f, 0.8f), 14.0f, 20.0f);
        g3d::spotLight(2, rig, cg::normalize(acro - rig), rgb(0.9f, 0.8f, 1.0f), 12.0f, 20.0f);
        g3d::spotLight(3, rig + V3(-3, 0, 0), cg::normalize(CIRCUS + V3(-1.6f, 1.5f, 1.0f) - rig), rgb(1.0f, 0.85f, 0.6f), 13.0f, 20.0f);
        drawCircusInside(simT, true);
        drawSparks();
        g3d::end();
        return;
    }

    fairw::drawSky(simT);
    g3d::setShading(true);
    g3d::setCulling(true);
    g3d::begin(cam);
    g3d::applySun(sun);
    g3d::pointLightsOff();
    g3d::fogLinear(g3d::skyHorizon(), 70.0f, 260.0f);
    if (night)                                                                // the 6 lamps nearest to you light the ground
    {
        std::vector<std::pair<float, V3>> lamps;
        for (int k = 0; k < 8; k++) { const float a = gfx::TAU * k / 8.0f + 0.39f; const V3 l(13.5f * std::cos(a), 3.4f, 13.5f * std::sin(a)); lamps.push_back({cg::len(l - cam.eye), l}); }
        for (int k = 0; k < 4; k++) for (int s = -1; s <= 1; s += 2) { const V3 l(s * 4.4f, 3.4f, 15.0f + 6.5f * k); lamps.push_back({cg::len(l - cam.eye), l}); }
        std::sort(lamps.begin(), lamps.end(), [](const std::pair<float, V3>& a, const std::pair<float, V3>& b) { return a.first < b.first; });
        for (int i = 0; i < 6 && i < (int)lamps.size(); i++) g3d::pointLight(i + 1, lamps[i].second, rgb(1.0f, 0.82f, 0.55f), 0.03f);
    }
    if (insideHall(pos)) g3d::pointLight(7, MIRRORS + V3(0, 3.6f, 0), rgb(1.0f, 0.95f, 0.9f), 0.02f);

    drawSurroundings();
    drawGround();

    // planar shadows of the rides and people (daytime)
    const int fs = mode == Mode::Ride && ride == Attr::FerrisWheel ? seat : -1;
    const int ch = mode == Mode::Ride && ride == Attr::Carousel ? seat : -1;
    const int cs = mode == Mode::Ride && ride == Attr::ChairSwing ? seat : -1;
    if (!night)
    {
        g3d::shadowsBegin(sun, 0.0f, 0.30f);
        drawFerris(ferrisAngle, false, fs);
        drawCarousel(carouselAngle, simT, false, ch);
        drawHelter(false);
        drawChairSwing(chairPhi, chairTheta, cs);
        for (int i = 0; i < (int)npcs.size(); i++) if (npcOut(i)) drawVillager(npcs[i].p, npcs[i].yaw, npcs[i].wait > 0 ? 0.0f : npcs[i].phase, npcs[i].look);
        if (mode == Mode::Walk && view != View::First) drawVillager(pos, std::atan2(std::sin(yaw), -std::cos(yaw)), walkPhase, lookPlayer(game::playerWoman()));
        g3d::shadowsEnd();
    }

    drawFence(night);
    drawStatic(simT, night, crowd);
    drawFountain(simT);
    drawFerris(ferrisAngle, night, fs);
    drawCarousel(carouselAngle, simT, night, ch);
    drawHelter(night);
    drawChairSwing(chairPhi, chairTheta, cs);
    drawCircusOutside(night);
    drawMirrorHall(night);
    // the turnstile at the mirror hall door
    if (mirrorPass <= 0) { g3d::color(rgb(0.85f, 0.75f, 0.25f)); g3d::beam(MIRRORS + V3(-MIRRORS_HW, 1.0f, -1.1f), MIRRORS + V3(-MIRRORS_HW, 1.0f, 1.1f), 0.06f); }
    for (int i = 0; i < (int)npcs.size(); i++)
    {
        const Npc& n = npcs[i];
        if (npcOut(i) && g3d::frustum().sphereVisible(n.p + V3(0, 0.9f, 0), 1.2f) && cg::len(V3(n.p.x - cam.eye.x, 0, n.p.z - cam.eye.z)) > 1.9f)
            drawVillager(n.p, n.yaw, n.wait > 0 ? 0.0f : n.phase, n.look, n.balloon);
    }
    // you (when the camera is not inside your head)
    if (mode == Mode::Walk && view != View::First) drawVillager(pos, std::atan2(std::sin(yaw), -std::cos(yaw)), walkPhase, lookPlayer(game::playerWoman()), hasBalloon);
    // a big bouncing arrow over the ticket booth while you have few tickets
    if (fair::tickets() < 2)
    {
        const float bob = 0.35f * std::sin(simT * 4.0f);
        g3d::emissive(rgb(0.45f, 0.35f, 0.0f));
        g3d::color(rgb(1.0f, 0.85f, 0.15f));
        glPushMatrix(); glTranslatef(BOOTH.x - 1.2f, 5.6f + bob, BOOTH.z); glRotatef(180, 1, 0, 0); g3d::cone(V3(0, 0, 0), 0.6f, 1.1f); glPopMatrix();
        g3d::cylinder(V3(BOOTH.x - 1.2f, 5.6f + bob, BOOTH.z), 0.22f, 1.2f);
        g3d::emissive(rgb(0, 0, 0));
    }
    drawGame();
    if (lineup)
        for (int o = 0; o < (int)Outfit::COUNT; o++)
        {
            Look lk = lookFor(o * 13 + 5); lk.outfit = (Outfit)o;
            if (o == (int)Outfit::Thobe) { lk.main = rgb(0.97f, 0.97f, 0.95f); lk.scarf = rgb(0.85f, 0.25f, 0.25f); lk.beard = true; }
            if (o == (int)Outfit::Dishdasha) { lk.main = rgb(0.97f, 0.97f, 0.95f); lk.beard = true; }
            if (o == (int)Outfit::Abaya) { lk.main = rgb(0.10f, 0.10f, 0.12f); lk.scarf = lk.main; lk.veil = o % 2; }
            if (o == (int)Outfit::KidBoy || o == (int)Outfit::KidGirl) { lk.h = 1.2f; lk.beard = false; lk.cap = true; }
            if (!isMan(lk)) lk.beard = false; else if (o != (int)Outfit::KidBoy) lk.beard = o % 2 == 0;
            lk.h = (o >= (int)Outfit::KidBoy) ? 1.2f : 1.7f;
            drawVillager(V3(-6.0f + 1.2f * o, 0, 37.0f), 0.0f, 0.0f, lk);
        }
    if (insideHall(pos)) drawMirrors();
    drawSparks();

    // your own hands: a balloon on its string and whatever you are eating
    if ((mode == Mode::Walk && view == View::First) || mode == Mode::Ride)
    {
        const V3 fwd = cg::normalize(cam.target - cam.eye), rt = cg::normalize(cg::cross(fwd, V3(0, 1, 0)));
        if (hasBalloon) drawBalloon(cam.eye + rt * 0.45f + fwd * 0.6f - V3(0, 0.55f, 0), balloonColor, simT);
        if (held != Attr::COUNT)
        {
            glClear(GL_DEPTH_BUFFER_BIT);                                       // always in front (it is in your hand)
            glPushMatrix();
            glLoadIdentity();                                                   // camera coordinates
            glTranslatef(0.28f, -0.26f, -0.62f);
            glRotatef(-10, 0, 0, 1);
            drawHeldItem(held, bites);
            glPopMatrix();
        }
    }
    g3d::end();

    // the sun as a soft glow where it projects onto the screen
    if (sun.night < 0.6f)
    {
        float sx, sy;
        g3d::begin(cam); const bool vis = g3d::project(cam.eye + sun.dir * 300.0f, sx, sy); g3d::end();
        if (vis)
        {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            gfx::glow(sx, sy, 0.35f, rgb(1.0f, 0.95f, 0.75f, 0.45f * (1 - sun.night)), 32);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
    }
}

// ===========================================================================
void drawOverlay()
{
    ensureBuilt();
    const ui::Mouse& m = ui::mouse;
    char b[160];
    std::snprintf(b, sizeof(b), "Tickets %d   Prizes %d   Your Total buys %d more", fair::tickets(), (int)fair::prizes().size(), fair::affordable());
    game::drawHud(game::Where::Fair, "Village Fair", b);

    // sign labels above the attractions near you (3D point -> screen with our projection)
    if (mode == Mode::Walk)
    {
        g3d::begin(camera()); g3d::end();                                        // matrices of this frame
        for (int i = 0; i < (int)spots.size(); i++)
        {
            const fair::Info& in = fair::info(spots[i].a);
            const float d = cg::len(spots[i].c - pos);
            if (d > 28.0f) continue;
            float sx, sy;
            if (!g3d::project(spots[i].c + V3(0, spots[i].r + 0.4f, 0), sx, sy)) continue;
            if (i == hoverSpot) continue;
            if (in.kind == fair::Kind::Booth) std::snprintf(b, sizeof(b), "%s", in.name);
            else std::snprintf(b, sizeof(b), "%s  -  %d ticket%s", in.name, in.price, in.price > 1 ? "s" : "");
            const float px = std::max(0.0036f, std::min(0.0058f, 0.09f / std::max(1.0f, d)));
            label(sx, sy, px, rgb(1.0f, 0.95f, 0.80f), b, 0.55f);
        }
        if (hoverSpot >= 0)                                                     // the one under the cursor: details
        {
            const fair::Info& in = fair::info(spots[hoverSpot].a);
            const char* verb = in.kind == fair::Kind::Food ? "buy" : in.kind == fair::Kind::Game ? "play" : in.kind == fair::Kind::Booth ? "buy tickets" : "go";
            std::snprintf(b, sizeof(b), "%s  -  %s", in.name, in.blurb);
            label(m.x, m.y + 0.09f, 0.0058f, rgb(1.0f, 0.92f, 0.55f), b, 0.85f);
            if (in.kind == fair::Kind::Booth) std::snprintf(b, sizeof(b), "click to %s", verb);
            else std::snprintf(b, sizeof(b), "click to %s  (%d ticket%s)", verb, in.price, in.price > 1 ? "s" : "");
            label(m.x, m.y + 0.04f, 0.0048f, rgb(0.75f, 1.0f, 0.75f), b, 0.85f);
        }
    }

    // ride / show / game captions
    if (mode == Mode::Ride || mode == Mode::Circus)
    {
        const fair::Info& in = fair::info(ride);
        const int left = (int)std::ceil(std::max(0.0f, rideLen - modeT));
        std::snprintf(b, sizeof(b), "%s  -  %d s left   (drag or use the arrow keys to look around)", in.name, left);
        label(0.0f, -0.80f, 0.0058f, rgb(1, 1, 1), b);
        if (button(-0.18f, -0.93f, 0.18f, -0.85f, "Get off", true, m)) { modeT = rideLen; endRide(); }
        if (ride == Attr::HelterSkelter && modeT < 2.6f)                        // climbing the tower stairs
        {
            const float a = modeT < 0.4f ? modeT / 0.4f : (modeT > 2.2f ? (2.6f - modeT) / 0.4f : 1.0f);
            gfx::setColor(rgb(0.02f, 0.02f, 0.05f, 0.92f * a));
            gfx::rect(-gfx::WORLD_W, -1, gfx::WORLD_W, 1);
            ui::drawText(0, 0, 0.008f, rgb(1, 1, 1, a), "Climbing the stairs...", true);
        }
    }
    if (mode == Mode::Game)
    {
        const char* what = gameA == Attr::Darts ? "Darts" : gameA == Attr::Coconut ? "Balls" : gameA == Attr::RingToss ? "Rings" : "Pick";
        if (gameA == Attr::DuckPond) std::snprintf(b, sizeof(b), "Duck Pond  -  click a duck to see your prize");
        else std::snprintf(b, sizeof(b), "%s  -  %s left %d   Hits %d   (aim with the mouse, click to throw)", fair::info(gameA).name, what, throwsLeft, gameHits);
        label(0.0f, -0.80f, 0.0058f, rgb(1, 1, 1), b);
    }
    if (mode == Mode::Booth)
    {
        // the booth explains the whole ticket system, and sells tickets when your Total covers them
        gfx::setColor(rgb(0, 0, 0, 0.55f)); gfx::rect(-gfx::WORLD_W, -1, gfx::WORLD_W, 1);
        gfx::setColor(rgb(0.98f, 0.94f, 0.84f)); gfx::rect(-1.12f, -0.86f, 1.12f, 0.80f);
        gfx::setColor(rgb(0.80f, 0.20f, 0.28f)); gfx::rect(-1.12f, 0.64f, 1.12f, 0.80f);
        ui::drawText(0, 0.69f, 0.0085f, rgb(1, 1, 1), "TICKET BOOTH  -  HOW TICKETS WORK", true);
        const int can = fair::affordable();
        std::snprintf(b, sizeof(b), "You have %d ticket%s.   Your Total score: %d points  =  %d ticket%s.", fair::tickets(), fair::tickets() == 1 ? "" : "s",
                      game::score(), can, can == 1 ? "" : "s");
        ui::drawText(0, 0.53f, 0.0060f, rgb(0.55f, 0.12f, 0.20f), b, true);
        // price ranges, read from the attraction table so the card is always right
        int lo[5] = {99, 99, 99, 99, 99}, hi[5] = {0, 0, 0, 0, 0};
        for (int i = 0; i < (int)Attr::COUNT; i++)
        {
            const fair::Info& in = fair::info((Attr)i); const int k = (int)in.kind;
            lo[k] = std::min(lo[k], in.price); hi[k] = std::max(hi[k], in.price);
        }
        auto range = [&](fair::Kind k, char* out) { const int i = (int)k; if (lo[i] == hi[i]) std::snprintf(out, 16, "%d", lo[i]); else std::snprintf(out, 16, "%d-%d", lo[i], hi[i]); };
        char rr[16], rs[16], rg[16], rf[16];
        range(fair::Kind::Ride, rr); range(fair::Kind::Show, rs); range(fair::Kind::Game, rg); range(fair::Kind::Food, rf);
        char l4[160];
        std::snprintf(l4, sizeof(l4), "     Rides %s,  shows %s,  games %s,  food and balloons %s ticket(s).", rr, rs, rg, rf);
        char l6[160];
        std::snprintf(l6, sizeof(l6), "6.  A new game starts with %d points and %d tickets, so you can try everything.", game::START_POINTS, fair::START_TICKETS);
        const char* lines[8] = {
            "1.  Tickets are not lying around in the fair: you BUY them here with points.",
            "2.  Earn points in the Garden, the Playground, the Railway Station and the Hospital.",
            "     (MAP button or Esc = back to the village, then click one of those places.)",
            "3.  Come back to this booth: every 10 points of your Total = 1 ticket.",
            "4.  Spend tickets on rides, shows, games and food. Point at one to see its price:",
            l4,
            "5.  Games win prizes for your gift shelf (not points). Your score never goes below 0.",
            l6};
        for (int i = 0; i < 8; i++) ui::drawText(-1.04f, 0.41f - i * 0.075f, 0.0052f, rgb(0.20f, 0.18f, 0.28f), lines[i]);
        if (button(-0.66f, -0.48f, -0.26f, -0.34f, "Buy 1", can >= 1, m)) { fair::buy(1); toast("1 ticket bought."); }
        if (button(-0.20f, -0.48f, 0.20f, -0.34f, "Buy 5", can >= 5, m)) { fair::buy(5); toast("5 tickets bought."); }
        if (button(0.26f, -0.48f, 0.66f, -0.34f, "Buy 10", can >= 10, m)) { fair::buy(10); toast("10 tickets bought."); }
        if (can < 1)
        {
            std::snprintf(b, sizeof(b), "You need %d more point%s for a ticket. Go and earn some, then come back!",
                          fair::POINTS_PER_TICKET - std::max(0, game::score()) % fair::POINTS_PER_TICKET,
                          fair::POINTS_PER_TICKET - std::max(0, game::score()) % fair::POINTS_PER_TICKET == 1 ? "" : "s");
            ui::drawText(0, -0.58f, 0.0054f, rgb(0.70f, 0.15f, 0.15f), b, true);
        }
        if (button(-0.22f, -0.80f, 0.22f, -0.66f, "Got it", true, m)) { mode = Mode::Walk; modeT = 0; }
    }

    // ---- no tickets: point the way to the booth (also when it is off screen) ----
    if (mode == Mode::Walk && fair::tickets() == 0 && !helpOpen)
    {
        const float dx = pos.x - (BOOTH.x - 1.2f), dz = pos.z - BOOTH.z;
        const bool atBooth = dx * dx + dz * dz < 7.0f * 7.0f;                  // already standing at the booth
        float sx = 0, sy = 0;
        g3d::begin(camera());
        auto onScreen = [&](const V3& w) { return g3d::project(w, sx, sy) && std::fabs(sx) < gfx::WORLD_W - 0.1f && std::fabs(sy) < 0.9f; };
        const bool vis = onScreen(BOOTH + V3(-1.2f, 5.0f, 0)) || onScreen(BOOTH + V3(-1.2f, 1.5f, 0)) || onScreen(BOOTH + V3(-1.2f, 0.3f, 0));
        const V3 inCam = g3d::view().point(BOOTH); g3d::end();
        if (atBooth)
            label(0.0f, -0.80f, 0.0056f, rgb(1.0f, 0.90f, 0.40f), "You are at the TICKET BOOTH. Click its window to see how tickets work.", 0.85f);
        else
            label(0.0f, -0.80f, 0.0056f, rgb(1.0f, 0.90f, 0.40f), "No tickets? Follow the yellow arrow to the TICKET BOOTH by the gate.", 0.85f);
        if (!vis && !atBooth)
        {
            const bool right = inCam.x > 0;
            const float ex = right ? gfx::WORLD_W - 0.16f : -gfx::WORLD_W + 0.16f, ey = 0.0f;
            const float bounce = 0.02f * std::sin(simT * 6.0f) * (right ? 1.0f : -1.0f);
            gfx::setColor(rgb(1.0f, 0.85f, 0.15f));
            if (right) gfx::tri(ex + 0.10f + bounce, ey, ex - 0.02f + bounce, ey + 0.08f, ex - 0.02f + bounce, ey - 0.08f);
            else       gfx::tri(ex - 0.10f + bounce, ey, ex + 0.02f + bounce, ey + 0.08f, ex + 0.02f + bounce, ey - 0.08f);
            label(right ? ex - 0.28f : ex + 0.28f, ey - 0.02f, 0.0050f, rgb(1.0f, 0.90f, 0.40f), "TICKET BOOTH", 0.8f);
        }
    }

    // ---- bottom right: tickets, VIEW and ? buttons ----
    if (mode == Mode::Walk || mode == Mode::Enter)
    {
        std::snprintf(b, sizeof(b), "Tickets: %d", fair::tickets());
        gfx::setColor(rgb(0.62f, 0.36f, 0.86f, 0.92f)); gfx::rect(HB_X0, VB_Y1 + 0.02f, VB_X1, VB_Y1 + 0.11f);
        ui::drawText(0.5f * (HB_X0 + VB_X1), VB_Y1 + 0.045f, 0.0068f, rgb(1, 1, 1), b, true);
        std::snprintf(b, sizeof(b), "VIEW (V): %s", viewName(view));
        if (button(VB_X0, VB_Y0, VB_X1, VB_Y1, b, true, m)) cycleView();
        if (button(HB_X0, VB_Y0, HB_X1, VB_Y1, "?", true, m)) helpOpen = true;
        ui::drawText(-0.30f, -0.965f, 0.0044f, rgb(1, 1, 1, 0.8f), "W A S D / arrows: walk and turn  -  drag: look  -  tap: use  -  Esc: village", true);
    }

    // ---- how to play (first visit, or the ? button) ----
    if (helpOpen)
    {
        gfx::setColor(rgb(0, 0, 0, 0.5f)); gfx::rect(-gfx::WORLD_W, -1, gfx::WORLD_W, 1);
        gfx::setColor(rgb(0.98f, 0.94f, 0.84f)); gfx::rect(-1.05f, -0.40f, 1.05f, 0.72f);
        gfx::setColor(rgb(0.62f, 0.36f, 0.86f)); gfx::rect(-1.05f, 0.58f, 1.05f, 0.72f);
        ui::drawText(0, 0.62f, 0.0085f, rgb(1, 1, 1), "HOW TO ENJOY THE FAIR", true);
        char tl[120];
        std::snprintf(tl, sizeof(tl), "     10 points of your score = 1 ticket. A new game starts with %d tickets!", fair::START_TICKETS);
        const char* lines[7] = {
            "1.  Walk: W A S D or the arrow keys (Left / Right arrows turn). Shift = run.",
            "2.  Look around: drag on an empty spot with the touchpad or mouse.",
            "3.  Tickets: the TICKET BOOTH next to the gate explains them (yellow arrow).",
            tl,
            "4.  Rides, games, food: point at them and tap. Each one shows its price.",
            "5.  V or the VIEW button changes the camera. Esc goes back to the village.",
            "6.  Man or woman? Change it any time with the SETTINGS (gear) button, top right."};
        for (int i = 0; i < 7; i++) ui::drawText(-0.95f, 0.45f - i * 0.085f, 0.0056f, rgb(0.20f, 0.18f, 0.28f), lines[i]);
        if (button(-0.30f, -0.32f, 0.30f, -0.18f, "Got it!", true, m)) { helpOpen = false; helpSeen = true; }
    }

    // help line + messages
    const float age = simT - toastT;
    if (age >= 0 && age < 4.0f && !helpOpen && mode != Mode::Booth)
    {
        const float a = std::min(1.0f, age / 0.2f) * std::min(1.0f, (4.0f - age) / 0.6f);
        label(0.0f, 0.70f, 0.0062f, rgb(1.0f, 0.95f, 0.70f, a), toastText, 0.8f * a);
    }
    if (mode == Mode::Enter)
    {
        const float a = std::max(0.0f, 1.0f - modeT / 2.5f);
        ui::drawText(0, 0.1f, 0.012f, rgb(1, 0.92f, 0.6f, a), "THE VILLAGE FAIR", true);
    }
}

void cycleView() { view = (View)(((int)view + 1) % 4); toast("View: %s", viewName(view)); }

void key(int k)
{
    if (k == GLFW_KEY_V && mode == Mode::Walk) cycleView();
}

bool consumesEsc()
{
    if (helpOpen) { helpOpen = false; helpSeen = true; return true; }
    if (mode == Mode::Booth) { mode = Mode::Walk; return true; }
    return false;
}

// ===========================================================================
bool testSetup(const char* spec)
{
    ensureBuilt();
    std::string s(spec);
    size_t i = 0;
    while (i < s.size())
    {
        size_t j = s.find(' ', i);
        if (j == std::string::npos) j = s.size();
        const std::string tok = s.substr(i, j - i);
        i = j + 1;
        float a = 0, b = 0, c = 0;
        char name[32] = "";
        if (std::sscanf(tok.c_str(), "walk:%f,%f,%f", &a, &b, &c) == 3) { mode = Mode::Walk; pos = V3(a, 0, b); yaw = c * 0.0174533f; }
        else if (std::sscanf(tok.c_str(), "pitch:%f", &a) == 1) pitch = a * 0.0174533f;
        else if (std::sscanf(tok.c_str(), "tickets:%f", &a) == 1) { while (fair::tickets() < (int)a) { fair::firstVisitBonus(); if (!fair::buy(1)) break; } }
        else if (std::sscanf(tok.c_str(), "ride:%31[a-z]:%f", name, &a) == 2)
        {
            const std::string n(name);
            startRide(n == "ferris" ? Attr::FerrisWheel : n == "carousel" ? Attr::Carousel : n == "helter" ? Attr::HelterSkelter : n == "chairs" ? Attr::ChairSwing : Attr::Circus);
            for (float t = 0; t < a; t += 1.0f / 30.0f) update(1.0 / 30.0, ui::Mouse());
        }
        else if (std::sscanf(tok.c_str(), "game:%31[a-z]", name) == 1)
        {
            const std::string n(name);
            startGame(n == "darts" ? Attr::Darts : n == "coconut" ? Attr::Coconut : n == "ring" ? Attr::RingToss : Attr::DuckPond);
            update(1.0 / 30.0, ui::Mouse());
        }
        else if (tok == "booth") mode = Mode::Booth;
        else if (tok == "help") helpOpen = true;
        else if (tok == "notickets") { while (fair::tickets() > 0) fair::pay(Attr::DuckPond); }
        else if (tok == "nohelp") { helpOpen = false; helpSeen = true; }
        else if (tok == "woman") game::setPlayerWoman(true);
        else if (tok == "man") game::setPlayerWoman(false);
        else if (std::sscanf(tok.c_str(), "view:%f", &a) == 1) view = (View)((int)a % 4);
        else if (tok == "lineup") { lineup = true; mode = Mode::Walk; pos = V3(0, 0, 41.0f); yaw = 0.0f; pitch = -0.10f; }
        else if (tok == "mirrors") { mirrorPass = 60; mode = Mode::Walk; pos = MIRRORS + V3(-2.0f, 0, 2.5f); yaw = 0.5f; }
        else if (tok == "prizes") for (int k = 0; k < (int)fair::Prize::COUNT; k++) fair::addPrize((fair::Prize)k);
        else if (tok == "inv") { if (!inventory::isOpen()) inventory::toggle(); }
        else if (tok == "eat") { held = Attr::CottonCandy; bites = 3; hasBalloon = true; }
        else if (std::sscanf(tok.c_str(), "sim:%f", &a) == 1) for (float t = 0; t < a; t += 1.0f / 30.0f) update(1.0 / 30.0, ui::Mouse());
    }
    return true;
}

}   // namespace fair3d

// ===========================================================================
// inventory: the prize shelf, drawn in 3D inside its own viewport
// ===========================================================================
namespace inventory
{
namespace { bool open_ = false; }
bool isOpen() { return open_; }
void toggle() { open_ = !open_; }
void close()  { open_ = false; }

void drawOverlay(float t)
{
    if (!open_) return;
    const ui::Mouse& m = ui::mouse;
    const float X0 = -1.30f, X1 = 1.30f, Y0 = -0.80f, Y1 = 0.74f;
    gfx::setColor(rgb(0, 0, 0, 0.55f)); gfx::rect(-gfx::WORLD_W, -1, gfx::WORLD_W, 1);
    gfx::setColor(rgb(0.45f, 0.28f, 0.16f)); gfx::rect(X0 - 0.03f, Y0 - 0.03f, X1 + 0.03f, Y1 + 0.03f);
    gfx::setColor(rgb(0.93f, 0.88f, 0.80f)); gfx::rect(X0, Y0, X1, Y1);
    gfx::setColor(rgb(0.62f, 0.36f, 0.86f)); gfx::rect(X0, Y1 - 0.14f, X1, Y1);
    ui::drawText(0, Y1 - 0.105f, 0.0085f, rgb(1, 1, 1), "MY PRIZES", true);
    const std::vector<fair::Prize>& ps = fair::prizes();

    // ---- the shelf in 3D: its own viewport + scissor box inside the panel ----
    GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
    GLint sc[4]; glGetIntegerv(GL_SCISSOR_BOX, sc);
    const float sx0 = X0 + 0.05f, sx1 = X1 - 0.05f, sy0 = Y0 + 0.12f, sy1 = Y1 - 0.18f;
    auto px = [&](float x) { return (int)(vp[0] + (x + gfx::WORLD_W) / (2.0f * gfx::WORLD_W) * vp[2]); };
    auto py = [&](float y) { return (int)(vp[1] + (y + 1.0f) * 0.5f * vp[3]); };
    const int qx = px(sx0), qy = py(sy0), qw = px(sx1) - qx, qh = py(sy1) - qy;
    glViewport(qx, qy, qw, qh);                                              // viewport transformation
    glScissor(qx, qy, qw, qh);
    g3d::Camera cam;
    cam.eye = V3(0, 1.05f, 3.3f); cam.target = V3(0, 0.95f, 0); cam.fovy = 0.62f; cam.zNear = 0.1f; cam.zFar = 20.0f;
    g3d::begin(cam);
    g3d::Sun s; s.dir = cg::normalize(V3(0.4f, 0.8f, 0.7f)); s.diffuse = rgb(0.85f, 0.82f, 0.78f); s.ambient = rgb(0.45f, 0.43f, 0.42f);
    g3d::applySun(s);
    g3d::pointLightsOff();
    fairw::drawShelf(3, 4, 3.0f, 1.95f);
    const int cols = 4;
    std::vector<V3> slots;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < cols; c++) slots.push_back(V3(-1.12f + 0.75f * c, 1.95f - (r + 1) * 0.65f + 0.04f, 0.0f));
    for (size_t k = 0; k < ps.size() && k < slots.size(); k++)
    {
        glPushMatrix();
        glTranslatef(slots[k].x, slots[k].y, slots[k].z);
        glScalef(1.1f, 1.1f, 1.1f);
        fairw::drawPrize(ps[k], 0.6f * std::sin(t * 0.8f + k));
        glPopMatrix();
    }
    const cg::Mat4 PV = g3d::proj() * g3d::view();
    g3d::end();
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    glScissor(sc[0], sc[1], sc[2], sc[3]);

    // names under the prizes: project with the shelf camera, then map into the panel rectangle
    for (size_t k = 0; k < ps.size() && k < slots.size(); k++)
    {
        const V3 n = PV.point(slots[k] + V3(0, -0.03f, 0.3f));
        const float x = sx0 + (n.x + 1.0f) * 0.5f * (sx1 - sx0), y = sy0 + (n.y + 1.0f) * 0.5f * (sy1 - sy0);
        ui::drawText(x, y - 0.02f, 0.0042f, rgb(0.25f, 0.15f, 0.08f), fair::prizeName(ps[k]), true);
    }
    char b[96];
    if (ps.empty()) ui::drawText(0, 0.05f, 0.0065f, rgb(0.35f, 0.25f, 0.15f), "No prizes yet - win them at the fair games!", true);
    else if (ps.size() > slots.size()) { std::snprintf(b, sizeof(b), "+%d more prizes", (int)(ps.size() - slots.size())); ui::drawText(0, Y0 + 0.04f, 0.005f, rgb(0.3f, 0.2f, 0.1f), b, true); }
    // close button
    const float cx = X1 - 0.08f, cy = Y1 - 0.07f;
    const bool hov = m.valid && std::hypot(m.x - cx, m.y - cy) < 0.05f;
    gfx::setColor(hov ? rgb(1, 0.4f, 0.4f) : rgb(0.85f, 0.25f, 0.25f)); gfx::circle(cx, cy, 0.045f, 20);
    ui::drawText(cx, cy - 0.025f, 0.0065f, rgb(1, 1, 1), "X", true);
    if (hov && m.pressed) close();
}
}   // namespace inventory
