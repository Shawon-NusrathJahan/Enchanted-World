// fairlogic.cpp - see fairlogic.h
#include "fairlogic.h"

#include "game.h"

#include <algorithm>
#include <cmath>

namespace fair
{
namespace
{
const Info INFO[(int)Attr::COUNT] = {
    {"Ferris Wheel",    4, Kind::Ride, "One full turn, see the whole village from the top"},
    {"Carousel",        2, Kind::Ride, "Ride a painted horse round and round"},
    {"Helter-Skelter",  2, Kind::Ride, "Climb the tower, slide down the spiral"},
    {"Chair Swing",     3, Kind::Ride, "Fly out wide as it spins faster"},
    {"Circus Show",     3, Kind::Show, "Juggler, trapeze and clown under the big top"},
    {"Hall of Mirrors", 2, Kind::Show, "Walk in and meet your funny reflections"},
    {"Balloon Darts",   2, Kind::Game, "3 darts - pop 2 balloons to win a teddy"},
    {"Coconut Shy",     2, Kind::Game, "3 balls - knock a coconut down to win a bunny"},
    {"Ring Toss",       2, Kind::Game, "3 rings - ring a bottle to win a star wand"},
    {"Duck Pond",       1, Kind::Game, "Pick a duck - every duck wins a prize"},
    {"Cotton Candy",    1, Kind::Food, "Pink, fluffy and sweet"},
    {"Ice Cream",       1, Kind::Food, "A cone with two scoops"},
    {"Popcorn",         1, Kind::Food, "Fresh and warm"},
    {"Balloons",        1, Kind::Food, "A balloon on a string to carry around"},
    {"Tea Stall",       1, Kind::Food, "A hot cup of milk tea (cha)"},
    {"Juice Bar",       1, Kind::Food, "Fresh mango juice"},
    {"Ticket Booth",    0, Kind::Booth, "10 points = 1 ticket"},
};
const char* PRIZE_NAMES[(int)Prize::COUNT] = {"Teddy Bear", "Plush Bunny", "Star Wand", "Rubber Duck", "Goldfish", "Pinwheel"};

int  tickets_ = 0;
bool welcomed_ = false;
std::vector<Prize> prizes_;
}   // namespace

const Info& info(Attr a) { return INFO[(int)a]; }

void reset() { tickets_ = 0; welcomed_ = false; prizes_.clear(); }

bool firstVisitBonus()
{
    if (welcomed_) return false;
    welcomed_ = true;
    tickets_ += WELCOME_TICKETS;
    return true;
}

void startWith(int n) { tickets_ = n; welcomed_ = true; }
int tickets()    { return tickets_; }
int affordable() { return std::max(0, game::score() / POINTS_PER_TICKET); }

bool buy(int n)
{
    if (n <= 0 || n > affordable()) return false;          // never below zero
    game::add(game::Where::Fair, -n * POINTS_PER_TICKET, "Bought %d fair ticket%s", n, n > 1 ? "s" : "");
    tickets_ += n;
    return true;
}

bool pay(Attr a)
{
    const int p = info(a).price;
    if (tickets_ < p) return false;
    tickets_ -= p;
    return true;
}

const char* prizeName(Prize p) { return PRIZE_NAMES[(int)p]; }
void addPrize(Prize p) { prizes_.push_back(p); }
const std::vector<Prize>& prizes() { return prizes_; }

namespace
{
float ramp(float h, float a, float b) { const float t = (h - a) / (b - a); return t < 0 ? 0 : (t > 1 ? 1 : t); }
}
float fairCrowd(float h)
{
    h = std::fmod(std::fmod(h, 24.0f) + 24.0f, 24.0f);
    if (h >= 2.0f && h < 5.0f) return 0.0f;                         // 02:00 - 05:00: nobody
    if (h < 2.0f) return 1.0f - ramp(h, 0.5f, 2.0f);                // after midnight people slowly go home
    if (h < 9.0f) return 0.35f * ramp(h, 5.0f, 9.0f);               // early morning: a few
    if (h < 15.0f) return 0.35f + 0.35f * ramp(h, 9.0f, 15.0f);     // day: getting busier
    return 0.70f + 0.30f * ramp(h, 15.0f, 18.0f);                   // afternoon to midnight: full
}
float villageCrowd(float h)
{
    h = std::fmod(std::fmod(h, 24.0f) + 24.0f, 24.0f);
    if (h >= 22.0f || h < 5.0f) return 0.0f;                         // night: everyone is at home
    if (h < 8.0f) return ramp(h, 5.0f, 8.0f);                        // morning: people come out
    if (h < 18.0f) return 1.0f;                                      // daytime: busy everywhere
    return 1.0f - 0.65f * ramp(h, 18.0f, 21.0f) - 0.35f * ramp(h, 21.0f, 22.0f);   // evening: going home
}

bool  dartsWin(int popped)    { return popped >= 2; }
bool  coconutWin(int knocked) { return knocked >= 1; }
bool  ringOnBottle(float dx, float dz) { return dx * dx + dz * dz <= 0.11f * 0.11f; }   // generous: easy to play
Prize duckPrize(int n)
{
    static const Prize p[3] = {Prize::RubberDuck, Prize::Goldfish, Prize::Pinwheel};
    return p[((n % 3) + 3) % 3];
}

cg::V3 projectile(const cg::V3& p0, const cg::V3& v0, float t)
{
    return p0 + v0 * t + cg::V3(0, -9.81f, 0) * (0.5f * t * t);
}

cg::V3 launchVelocity(const cg::V3& p0, const cg::V3& target, float T)
{
    // target = p0 + v T + 1/2 g T^2   ->   v = (target - p0) / T - 1/2 g T
    return (target - p0) / T - cg::V3(0, -9.81f, 0) * (0.5f * T);
}

bool segmentHitsSphere(const cg::V3& a, const cg::V3& b, const cg::V3& c, float r)
{
    const cg::V3 ab = b - a;
    const float L2 = cg::dot(ab, ab);
    const float t = L2 > 1e-12f ? std::max(0.0f, std::min(1.0f, cg::dot(c - a, ab) / L2)) : 0.0f;
    return cg::len(a + ab * t - c) <= r;                    // closest point of the segment to the centre
}

}   // namespace fair
