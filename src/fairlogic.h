// fairlogic.h - the rules of the village fair (no drawing, no OpenGL: unit-tested headless)
//
//   Tickets:   10 points of the TOTAL score buy 1 ticket. You can only buy what your Total
//              covers, so the fair never pushes the score below zero. The first visit of a
//              session gives 3 free welcome tickets.
//   Prices:    food 1, duck pond 1, other games 2, rides 2-4 tickets (see ATTRACTIONS).
//   Prizes:    won at the games, kept for the session, shown on the inventory shelf.
//              Food and balloons you only pick up stay inside the fair.

#ifndef FAIRLOGIC_H
#define FAIRLOGIC_H

#include "cgmath3d.h"

#include <vector>

namespace fair
{

enum class Attr { FerrisWheel, Carousel, HelterSkelter, ChairSwing, Circus, Mirrors,
                  Darts, Coconut, RingToss, DuckPond,
                  CottonCandy, IceCream, Popcorn, Balloon, Tea, Juice,
                  Booth, COUNT };
enum class Kind { Ride, Show, Game, Food, Booth };

struct Info
{
    const char* name;
    int         price;          // tickets
    Kind        kind;
    const char* blurb;          // one line shown when you point at it
};
const Info& info(Attr a);

constexpr int POINTS_PER_TICKET = 10;
constexpr int WELCOME_TICKETS   = 3;
constexpr int START_TICKETS     = 50;      // every new game starts with this many tickets (main.cpp)

// ---- tickets ----
void reset();                               // new session (tests)
bool firstVisitBonus();                     // gives the welcome tickets once; true if given now
void startWith(int n);                      // new game: n tickets in hand (no extra welcome gift)
int  tickets();
int  affordable();                          // how many tickets your Total score can buy right now
bool buy(int n);                            // spends n * 10 points of the Total; false if not enough
bool pay(Attr a);                           // spends the attraction's tickets; false if not enough

// ---- prizes (inventory) ----
enum class Prize { Teddy, Bunny, StarWand, RubberDuck, Goldfish, Pinwheel, COUNT };
const char* prizeName(Prize p);
void addPrize(Prize p);
const std::vector<Prize>& prizes();

// ---- how many people are out at this hour (0..1) ----
// the fair is busy in the evening, open late, and empty between 02:00 and 05:00
float fairCrowd(float hour);
// the village streets: busy in the day, empty from 22:00 to 05:00 (everyone is home asleep)
float villageCrowd(float hour);

// ---- game rules ----
constexpr int THROWS = 3;                   // darts / balls / rings per game
bool  dartsWin(int popped);                 // pop 2 of the balloons with 3 darts
bool  coconutWin(int knocked);              // knock down 1 coconut with 3 balls
bool  ringOnBottle(float dx, float dz);     // ring landed (dx, dz) from a bottle centre: does it ring it?
Prize duckPrize(int duckNumber);            // the duck pond: every duck wins something

// ---- physics used by the games and rides ----
// projectile: p(t) = p0 + v0 t + 1/2 g t^2  (g = (0, -9.81, 0))
cg::V3 projectile(const cg::V3& p0, const cg::V3& v0, float t);
// the launch velocity that reaches `target` from `p0` in exactly `flightTime` seconds
cg::V3 launchVelocity(const cg::V3& p0, const cg::V3& target, float flightTime);
// does the segment a -> b pass within r of centre c? (moving dart / ball against a target)
bool   segmentHitsSphere(const cg::V3& a, const cg::V3& b, const cg::V3& c, float r);

}   // namespace fair

#endif
