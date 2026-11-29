// fair_test.cpp - headless checks of the village fair rules (fairlogic.h): tickets, prices,
// prizes and the physics the games and rides use. No window, no OpenGL.
#include "fairlogic.h"
#include "game.h"

#include <cmath>
#include <cstdio>

static int failures = 0;
#define CHECK(cond, msg) do { if (cond) std::printf("  ok:   %s\n", msg); else { std::printf("  FAIL: %s\n", msg); failures++; } } while (0)

int main()
{
    game::init();
    fair::reset();

    std::printf("== 1. tickets ==\n");
    CHECK(fair::firstVisitBonus() && fair::tickets() == fair::WELCOME_TICKETS, "first visit: 3 free welcome tickets");
    CHECK(!fair::firstVisitBonus() && fair::tickets() == 3, "the welcome gift is given only once");
    CHECK(fair::affordable() == 0 && !fair::buy(1), "with 0 points you cannot buy a ticket");
    game::add(game::Where::Garden, 57, "test points");
    CHECK(fair::affordable() == 5, "57 points buy 5 tickets (10 points each)");
    CHECK(!fair::buy(6), "buying more than the Total covers is refused");
    CHECK(fair::buy(5) && game::score() == 7 && fair::tickets() == 8, "buying 5 tickets takes 50 points from the Total");
    CHECK(game::score() >= 0, "the Total never goes below zero");

    std::printf("== 2. prices ==\n");
    CHECK(fair::info(fair::Attr::FerrisWheel).price == 4, "Ferris wheel = 4 tickets");
    CHECK(fair::info(fair::Attr::CottonCandy).price == 1 && fair::info(fair::Attr::DuckPond).price == 1, "food and the duck pond = 1 ticket");
    CHECK(fair::pay(fair::Attr::FerrisWheel) && fair::tickets() == 4, "paying for a ride takes its tickets");
    CHECK(fair::pay(fair::Attr::FerrisWheel) && !fair::pay(fair::Attr::Carousel), "with no tickets left a ride is refused");

    std::printf("== 3. games and prizes ==\n");
    CHECK(!fair::dartsWin(1) && fair::dartsWin(2), "darts: 2 popped balloons win");
    CHECK(fair::coconutWin(1) && !fair::coconutWin(0), "coconut shy: 1 coconut wins");
    CHECK(fair::ringOnBottle(0.05f, 0.05f) && !fair::ringOnBottle(0.2f, 0.0f), "ring toss: close rings, far ones miss");
    CHECK(fair::duckPrize(0) != fair::duckPrize(1), "duck pond: different ducks, different prizes");
    fair::addPrize(fair::Prize::Teddy);
    CHECK(fair::prizes().size() == 1 && fair::prizes()[0] == fair::Prize::Teddy, "a won prize goes to the inventory");

    std::printf("== 4. physics ==\n");
    const cg::V3 p0(0, 1.5f, 0), target(3.0f, 1.7f, 0.4f);
    const cg::V3 v = fair::launchVelocity(p0, target, 0.5f);
    CHECK(cg::len(fair::projectile(p0, v, 0.5f) - target) < 1e-4f, "the launch velocity lands exactly on the aim point");
    CHECK(fair::projectile(p0, cg::V3(0, 0, 0), 1.0f).y < p0.y - 4.0f, "a dropped ball falls (g = 9.81)");
    CHECK(fair::segmentHitsSphere(cg::V3(0, 0, 0), cg::V3(2, 0, 0), cg::V3(1, 0.1f, 0), 0.2f), "a fast dart hits a balloon it passes through");
    CHECK(!fair::segmentHitsSphere(cg::V3(0, 0, 0), cg::V3(2, 0, 0), cg::V3(1, 0.5f, 0), 0.2f), "... and misses one it passes by");
    const float th1 = cg::conicalAngle(0.6f, 6.0f), th2 = cg::conicalAngle(1.6f, 6.0f);
    CHECK(th2 > th1 && std::fabs(std::tan(th2) - 1.6f * 1.6f * 6.0f / 9.81f) < 1e-4f, "chair swing: faster spin -> chairs fly out wider (tan = w^2 r / g)");
    cg::Path3 path; path.pts = {cg::V3(0, 0, 0), cg::V3(10, 0, 0), cg::V3(10, 0, 30)}; path.build();
    const float d1 = cg::len(path.at(0.10f) - path.at(0.0f)), d2 = cg::len(path.at(0.60f) - path.at(0.50f));
    CHECK(std::fabs(d1 - d2) < 0.05f * path.length() * 0.1f + 0.2f, "camera path: equal steps cover equal distance (arc length)");
    const cg::Mat4 R = cg::reflectPlane(cg::V3(0, 0, 1), -2.0f);
    CHECK(std::fabs(R.point(cg::V3(1, 1, 5)).z - (-1.0f)) < 1e-4f, "mirror: a point 3 m in front appears 3 m behind the glass");

    std::printf(failures ? "\n%d FAILURE(S)\n" : "\nALL TESTS PASSED (0 failures)\n", failures);
    return failures ? 1 : 0;
}
