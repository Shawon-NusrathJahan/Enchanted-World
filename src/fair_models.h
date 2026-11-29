// fair_models.h - everything you SEE at the village fair (3D models, textures, particles)
//
// Pure drawing: positions and animation values come in as parameters, the play logic is in
// fair3d.cpp. Units are metres; the fair ground is the square x, z in [-45, 45] at y = 0, the
// entrance gate is at z = +45 (south), the circus at the far north.

#ifndef FAIR_MODELS_H
#define FAIR_MODELS_H

#include "fairlogic.h"
#include "gfx3d.h"

#include <vector>

namespace fairw
{
using cg::V3;
using gfx::Color;

// ---------------------------------------------------------------------------
// layout
// ---------------------------------------------------------------------------
constexpr float EDGE = 45.0f;                                // fence half size
const V3 GATE(0, 0, 45), SPAWN(0, 0, 42.5f);
const V3 BOOTH(7.5f, 0, 37);                                  // ticket booth (window faces -x)
const V3 FOUNTAIN(0, 0, 0);
const V3 CANDY(-10, 0, 30), ICECREAM(-10, 0, 22), POPCORN(-10, 0, 14), BALLOONS(-6.5f, 0, 35);
const V3 TEA(-10, 0, 6), JUICE(-10, 0, -2), FOODCOURT(-19, 0, 30);
const V3 DARTS(13, 0, 28), COCONUT(13, 0, 18), RINGTOSS(13, 0, 8);   // stalls: counter faces -x
const V3 DUCKPOND(22, 0, -4);
const V3 FERRIS(-24, 0, -16);    constexpr float FERRIS_R = 9.0f, FERRIS_H = 11.0f;
const V3 CAROUSEL(0, 0, -21);    constexpr float CAROUSEL_R = 6.0f;
const V3 HELTER(23, 0, -22);     constexpr float HELTER_H = 12.0f;
const V3 CHAIRS(-26, 0, 12);     constexpr float CHAIRS_ARM = 4.2f, CHAINS = 4.0f, CHAIRS_TOP = 9.0f;
const V3 CIRCUS(0, 0, -35);      constexpr float CIRCUS_R = 9.0f;
const V3 MIRRORS(32, 0, 12);     constexpr float MIRRORS_HW = 6.0f, MIRRORS_HD = 4.5f;   // door on the -x side

extern float crowdNow;                                       // 0..1 share of people out at this hour (riders, audience)

struct Circle { float x, z, r; };
struct Box    { float x0, z0, x1, z1; };
const std::vector<Circle>& circles();       // round obstacles (fountain, rides, trees ...)
const std::vector<Box>&    boxes();         // stalls, booth, building walls

// ---------------------------------------------------------------------------
// drawing
// ---------------------------------------------------------------------------
void build();                                                // textures + meshes, once (needs GL)
void drawSky(float ambient);                                 // 2D gradient, stars, moon (before 3D)
void drawSurroundings();                                     // hills, trees, grass outside the fence
void drawGround();                                           // paving (textured) + grass strips
void drawFence(bool night);
void drawStatic(float t, bool night, float crowd);           // stalls (+ vendors), booth, lamps, lights, benches, food court
void drawFerris(float angle, bool night, int playerGondola); // playerGondola = -1: nobody / slot you sit in
V3   ferrisGondola(float angle, int k);                      // where gondola k hangs
void drawCarousel(float angle, float t, bool night, int playerHorse);
V3   carouselHorse(float angle, float t, int k);
void drawHelter(bool night);
cg::V3 helterSlide(float u, cg::V3* tangent = nullptr);      // u = 0 top .. 1 bottom of the spiral
void drawChairSwing(float phi, float theta, int playerChair);
V3   chairPos(float phi, float theta, int k);
void drawCircusOutside(bool night);
void drawCircusInside(float t, bool showOn);                 // the ring, stands, performers
void drawMirrorHall(bool night);
void drawFountain(float t);
void updateFountain(float dt);                               // particle system

// characters
// a Muslim community from many backgrounds
enum class Outfit { PanjabiLungi, Sari, Thobe, Dishdasha, Abaya, SalwarMan, SalwarWoman, WesternMan, WesternWoman, PalestinianMan, PalestinianWoman, KidBoy, KidGirl, COUNT,
                    Gown };   // Gown: only you (the woman player) - a long pink gown with a matching hijab
struct Look
{
    Outfit outfit = Outfit::WesternMan;
    Color  main, second, skin, hair, scarf;      // garment, second garment / trim, skin, hair, scarf or cap
    float  h = 1.7f;                              // height in metres
    bool   beard = false, veil = false, cap = false;
    bool   flag = false;                          // waving a little Bangladesh flag
    bool   gamchha = false;                       // Bangladeshi red-and-white checked cloth over the shoulder
    int    hat = 0;                               // Pakistani men: 0 Sindhi cap, 1 karakul (Jinnah) cap; Palestinian men: 0 keffiyeh on the head, 1 round the neck                             // Pakistani men: 0 Sindhi cap, 1 karakul (Jinnah) cap
    Color  trim;                                  // lungi checks, sari border, embroidery, waistcoat
};
// Who you meet at the fair (lookFor): mostly Bangladeshi (panjabi + checked lungi + gamchha,
// saris with wide borders and the anchal over the head), Pakistani (shalwar kameez with a
// waistcoat and a Sindhi or karakul cap; embroidered kameez with a dupatta), Arab (white thobe,
// black abaya), Omani (dishdasha), Western Muslims and children (some waving Bangladesh flags).
Look lookFor(int seed);                          // varied, deterministic per seed
Look lookForOutfit(Outfit o, int seed);          // the same, for a given outfit (test line-up)
Look lookPlayer(bool woman);                     // you
bool isMan(const Look& lk);
void drawVillager(const V3& p, float yaw, float walk, const Look& lk, bool balloon = false);

// small things
void drawPrize(fair::Prize p, float spin);                    // centred at the origin, ~0.5 m tall
void drawHeldItem(fair::Attr food, int bitesLeft);           // at the origin, in front of the camera
void drawBalloon(const V3& handPos, const Color& c, float t);
void drawShelf(int rows, int cols, float w, float h);        // the inventory cabinet

}   // namespace fairw

#endif
