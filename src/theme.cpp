#include "theme.h"
#include "mosque.h"

#include <cmath>
#include <ctime>

using namespace gfx;

namespace theme
{
namespace
{

Params current{};
Params target{};
Mode   curMode      = MODE_MIDDAY;
float  overrideHour = -1.0f;
float  cachedHour   = 12.0f;
double sinceRead    = 100.0;
bool   started      = false;

Mode modeForHour(float h)
{
    if (h >= EARLY_MORNING_START && h < MIDDAY_START) return MODE_EARLY_MORNING;
    if (h >= MIDDAY_START && h < NOON_START)          return MODE_MIDDAY;
    if (h >= NOON_START && h < EVENING_START)         return MODE_NOON;
    if (h >= EVENING_START && h < NIGHT_START)        return MODE_EVENING;
    if (h >= NIGHT_START)                             return MODE_NIGHT;
    return MODE_DEEP_NIGHT;                                                // 00:00 - 05:00
}

Params paramsFor(Mode m)
{
    //            tint                       sky top                    sky horizon               blend star moon sun  warm lit  stars
    switch (m)
    {
    case MODE_EARLY_MORNING:      // dawn: pink-gold horizon, soft cool light, the last stars fading
        return Params{rgb(0.98f, 0.92f, 0.90f), rgb(0.42f, 0.58f, 0.88f), rgb(1.00f, 0.78f, 0.70f), 0.85f, 0.10f, 0.0f, 1.0f, 0.55f, 0.0f, 0.2f};
    case MODE_MIDDAY:             // bright and clear (the original day look)
        return Params{rgb(1.00f, 1.00f, 1.00f), rgb(0.30f, 0.55f, 0.90f), rgb(0.80f, 0.90f, 0.97f), 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f};
    case MODE_NOON:               // sun at the top: strong, slightly warm light, hazy horizon
        return Params{rgb(1.00f, 0.97f, 0.90f), rgb(0.24f, 0.50f, 0.92f), rgb(0.92f, 0.92f, 0.85f), 0.55f, 0.0f, 0.0f, 1.0f, 0.15f, 0.0f, 0.0f};
    case MODE_EVENING:            // sunset: orange horizon, purple sky, lights coming on
        return Params{rgb(0.96f, 0.68f, 0.62f), rgb(0.22f, 0.20f, 0.48f), rgb(1.00f, 0.46f, 0.28f), 1.0f, 0.25f, 0.0f, 0.85f, 1.0f, 1.0f, 0.3f};
    case MODE_NIGHT:              // night: deep blue, the moon, some stars, lit windows
        return Params{rgb(0.36f, 0.43f, 0.72f), rgb(0.03f, 0.06f, 0.18f), rgb(0.12f, 0.18f, 0.36f), 1.0f, 0.85f, 1.0f, 0.0f, 1.0f, 1.0f, 0.45f};
    default:                      // deep night: almost black sky, a sky full of bright stars, the moon
        return Params{rgb(0.24f, 0.29f, 0.55f), rgb(0.004f, 0.008f, 0.04f), rgb(0.04f, 0.07f, 0.17f), 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.8f, 1.0f};
    }
}

void blend(Params& a, const Params& b, float k)
{
    a.tint       = mix(a.tint, b.tint, k);
    a.skyTop     = mix(a.skyTop, b.skyTop, k);
    a.skyHorizon = mix(a.skyHorizon, b.skyHorizon, k);
    a.skyBlend   = lerpf(a.skyBlend, b.skyBlend, k);
    a.starAlpha  = lerpf(a.starAlpha, b.starAlpha, k);
    a.moonAlpha  = lerpf(a.moonAlpha, b.moonAlpha, k);
    a.sunAlpha   = lerpf(a.sunAlpha, b.sunAlpha, k);
    a.sunWarm    = lerpf(a.sunWarm, b.sunWarm, k);
    a.windowsLit = lerpf(a.windowsLit, b.windowsLit, k);
    a.starDensity = lerpf(a.starDensity, b.starDensity, k);
}

void readClock()
{
    if (overrideHour >= 0.0f) { cachedHour = overrideHour; return; }
    if (DEMO_HOUR >= 0.0f)    { cachedHour = DEMO_HOUR; return; }      // demo: fixed time of day (theme.h)
    const std::time_t t  = std::time(nullptr);
    const std::tm*    lt = std::localtime(&t);
    if (lt) cachedHour = lt->tm_hour + lt->tm_min / 60.0f + lt->tm_sec / 3600.0f;
}

void retarget()
{
    readClock();
    curMode = modeForHour(cachedHour);
    target  = paramsFor(curMode);
}

}   // namespace

void init()
{
    retarget();
    current = target;
    started = true;
}

void update(double dt)
{
    if (!started) init();
    sinceRead += dt;
    if (sinceRead >= 1.0) { sinceRead = 0.0; retarget(); }       // follows the real clock while running
    const float k = 1.0f - std::exp(-(float)dt / 1.2f);          // ~1.2 s smooth cross-fade between modes
    blend(current, target, k);
}

void snap() { retarget(); current = target; }

Mode          mode()    { return curMode; }
const Params& cur()     { return current; }
float         localHour() { return cachedHour; }
bool          isOverridden() { return overrideHour >= 0.0f; }

void setOverrideHour(float h) { overrideHour = h; sinceRead = 100.0; retarget(); }

// T key (test): steps through the six times of day AND the five congregations, in clock order.
// A prayer stop lands 12 s before its congregation, so the iqamah and the prayer start at once.
void cycleOverride()      // none -> deep night -> Fajr -> early morning -> midday -> Dhuhr -> noon -> Asr
{                         //      -> evening -> Maghrib -> Isha -> night -> none (the real clock)
    const float before = 12.0f / 3600.0f;
    static const float STOPS[] = {2.0f, mosque::JAMAAH_FAJR - before, 7.0f, 11.0f, mosque::JAMAAH_DHUHR - before, 14.0f,
                                  mosque::JAMAAH_ASR - before, 17.5f, mosque::JAMAAH_MAGHRIB - before, mosque::JAMAAH_ISHA - before, 21.5f};
    static int next = 0;
    const int n = (int)(sizeof(STOPS) / sizeof(STOPS[0]));
    if (overrideHour < 0.0f) next = 0;
    overrideHour = next < n ? STOPS[next] : -1.0f;
    next = next < n ? next + 1 : 0;
    sinceRead = 100.0;
    retarget();
}

const char* modeName(Mode m)
{
    switch (m)
    {
    case MODE_EARLY_MORNING: return "EARLY MORNING";
    case MODE_MIDDAY:        return "MIDDAY";
    case MODE_NOON:          return "NOON";
    case MODE_EVENING:       return "EVENING";
    case MODE_NIGHT:         return "NIGHT";
    default:                 return "DEEP NIGHT";
    }
}

Color skyColor(const Color& original, float y)
{
    const float t    = clampf(y / 1.3f, 0.0f, 1.0f);
    const Color grad = mix(current.skyHorizon, current.skyTop, std::pow(t, 0.8f));
    return mix(original, Color{grad.r, grad.g, grad.b, original.a}, current.skyBlend);
}

Color sun(const Color& c)
{
    const Color warm = rgb(1.0f, 0.62f, 0.30f, c.a);
    Color r = mix(c, warm, current.sunWarm * 0.8f);
    r.a = c.a * current.sunAlpha;
    return r;
}

void drawStarsAndMoon(float mx, float my, float mr, float u)
{
    const bool oldTint = useTint;
    useTint = false;

    if (current.starAlpha > 0.01f)
    {
        // deep night: a faint band of the Milky Way behind the stars
        if (current.starDensity > 0.6f)
        {
            const float mw = 0.10f * (current.starDensity - 0.6f) / 0.4f * current.starAlpha;
            glBegin(GL_TRIANGLE_STRIP);
            for (int i = 0; i <= 24; i++)
            {
                const float x = lerpf(-2.2f, 2.2f, i / 24.0f), y = 0.95f - 0.25f * x + 0.05f * std::sin(x * 3.0f);
                glColor4f(0.80f, 0.82f, 1.0f, 0.0f);       glVertex2f(x, y - 0.16f);
                glColor4f(0.85f, 0.85f, 1.0f, mw);         glVertex2f(x, y);
            }
            glEnd();
            glBegin(GL_TRIANGLE_STRIP);
            for (int i = 0; i <= 24; i++)
            {
                const float x = lerpf(-2.2f, 2.2f, i / 24.0f), y = 0.95f - 0.25f * x + 0.05f * std::sin(x * 3.0f);
                glColor4f(0.85f, 0.85f, 1.0f, mw);         glVertex2f(x, y);
                glColor4f(0.80f, 0.82f, 1.0f, 0.0f);       glVertex2f(x, y + 0.16f);
            }
            glEnd();
        }
        const int count = 80 + (int)(220.0f * current.starDensity);            // more stars the darker it gets
        glBegin(GL_QUADS);
        for (int i = 0; i < count; i++)
        {
            const float x  = lerpf(-2.2f, 2.2f, hash1(i * 3.1f + 0.5f));
            const float y  = lerpf(i < 80 ? 0.12f : 0.05f, 1.25f, hash1(i * 7.7f + 1.5f));
            const float sz = 0.0035f + 0.0055f * hash1(i * 5.3f);
            const float tw = 0.65f + 0.35f * wave(u, 20.0f + (float)(i % 9) * 3.0f, hash1(i * 2.9f));   // whole cycles per loop
            glColor4f(1.0f, 0.98f, 0.90f, current.starAlpha * tw);
            glVertex2f(x - sz, y); glVertex2f(x, y - sz); glVertex2f(x + sz, y); glVertex2f(x, y + sz);
        }
        glEnd();
    }

    if (current.moonAlpha > 0.01f)
    {
        const float a = current.moonAlpha;
        glow(mx, my, mr * 5.0f, rgb(0.70f, 0.78f, 1.0f, 0.30f * a), 40);
        glColor4f(0.96f, 0.96f, 0.88f, a);
        circle(mx, my, mr, 36);
        glColor4f(0.80f, 0.80f, 0.74f, 0.55f * a);                      // craters
        circle(mx - 0.30f * mr, my + 0.25f * mr, 0.20f * mr, 14);
        circle(mx + 0.28f * mr, my - 0.20f * mr, 0.28f * mr, 14);
        circle(mx + 0.10f * mr, my + 0.50f * mr, 0.12f * mr, 12);
    }
    useTint = oldTint;
}

}   // namespace theme
