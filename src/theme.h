// theme.h - real-time (device clock) times of day:
//   early morning -> midday -> noon (sun at the top) -> evening (sunset) -> night -> deep night -> ...
//
// The mode is chosen from the computer's LOCAL time and changes by itself
// while the program runs. Change the six start hours below to retune it.
// Every scene reads the same Params, so all scenes always agree.

#ifndef THEME_H
#define THEME_H

#include "gfx.h"

namespace theme
{

enum Mode { MODE_EARLY_MORNING = 0, MODE_MIDDAY, MODE_NOON, MODE_EVENING, MODE_NIGHT, MODE_DEEP_NIGHT, MODE_COUNT };

// ---- configurable boundaries (local hour, 0..24) -------------------------
constexpr float EARLY_MORNING_START = 5.0f;    // 05:00 - 10:00  early morning (dawn, low sun in the east)
constexpr float MIDDAY_START        = 10.0f;   // 10:00 - 12:00  midday (bright and clear)
constexpr float NOON_START          = 12.0f;   // 12:00 - 16:30  noon / afternoon (sun at the top, warm light)
constexpr float EVENING_START       = 16.5f;   // 16:30 - 19:00  evening (sunset in the west)
constexpr float NIGHT_START         = 19.0f;   // 19:00 - 24:00  night (moon, some stars, lit windows)
constexpr float DEEP_NIGHT_START    = 0.0f;    // 00:00 - 05:00  deep night (very dark, a sky full of stars)

// ---- DEMO: show one time of day no matter what the computer clock says ----------
// -1 = follow the real clock. For a demonstration put one of these hours here and rebuild:
//    7 = early morning   11 = midday   14 = noon   17.5 = evening   21.5 = night   2 = deep night
constexpr float DEMO_HOUR = -1.0f;

struct Params
{
    gfx::Color tint;         // multiplied into every scene colour
    gfx::Color skyTop;       // sky gradient (used when skyBlend > 0)
    gfx::Color skyHorizon;
    float skyBlend;          // 0 = original day sky, 1 = themed sky
    float starAlpha;
    float moonAlpha;
    float sunAlpha;
    float sunWarm;           // 0 white sun .. 1 orange sun
    float windowsLit;        // 0..1, house windows glow when > 0.5
    float starDensity;       // 0..1: how many stars (deep night = a sky full of them)
};

void        init();
void        update(double dt);       // call every frame (re-reads the clock once a second)
void        snap();                  // jump straight to the target look (screenshots)
Mode        mode();
const Params& cur();
const char* modeName(Mode m);
float       localHour();             // 0..24 (real clock unless overridden)
void        setOverrideHour(float h);   // h < 0 = use the real clock
void        cycleOverride();            // test aid: T key (the six times of day and the five congregations)
bool        isOverridden();

gfx::Color  skyColor(const gfx::Color& original, float y);   // themed sky colour at height y
gfx::Color  sun(const gfx::Color& c);                        // fade / warm a sun colour
void        drawStarsAndMoon(float moonX, float moonY, float moonR, float u);   // u = 0..1 loop phase

}   // namespace theme

#endif
