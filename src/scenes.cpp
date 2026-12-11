#include "scenes.h"

#include "gfx.h"
#include "game.h"
#include "gardensim.h"
#include "hospital.h"
#include "fair3d.h"
#include "fairlogic.h"
#include "lab3d.h"
#include "mosque.h"
#include "playground.h"
#include "station.h"
#include "theme.h"
#include "ui.h"
#include "village.h"
#include "world.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>

using namespace gfx;

SceneId scenes::current = SceneId::Intro;

namespace scenes
{
namespace
{

// ---- "under construction" pop-up (village hub): fades out by itself after a few seconds ----
char   toastText[96] = "";
double toastStart = -100.0;
const double TOAST_TIME = 3.0;

void showToast(const char* placeName, double now)
{
    std::snprintf(toastText, sizeof(toastText), "%s is under construction - coming soon!", placeName);
    toastStart = now;
}


void showMessage(const char* text, double now)
{
    std::snprintf(toastText, sizeof(toastText), "%s", text);
    toastStart = now;
}

// while the congregation is on: a banner at the top, with the time left
void drawJamaahBanner()
{
    const mosque::Jamaah j = mosque::jamaahNow();
    if (!j.active) return;
    char b[160];
    const int left = std::max(0, (int)j.secondsLeft);
    std::snprintf(b, sizeof(b), "%s congregation (%d rak'ahs): the whole village is at the mosque  -  places reopen in %d:%02d", j.name, j.rakahs, left / 60, left % 60);
    const float px = 0.0056f, w = ui::textWidth(b, px) * 0.5f + 0.05f, y = 0.70f;
    setColor(rgb(0.05f, 0.30f, 0.22f, 0.90f)); rect(-w, y - 0.04f, w, y + 0.05f);
    setColor(rgb(0.95f, 0.78f, 0.25f)); rect(-w, y - 0.04f, w, y - 0.032f);
    ui::drawText(0, y - 0.012f, px, rgb(1.0f, 0.96f, 0.82f), b, true);
}

// ---- Settings (gear button) and the mosque's "which side?" pop-up ----
bool settingsOpen = false;
bool mosqueAsk = false;

void panel(float x0, float y0, float x1, float y1, const Color& head, const char* title)
{
    setColor(rgb(0, 0, 0, 0.50f)); rect(-WORLD_W, -1, WORLD_W, 1);
    setColor(rgb(0.98f, 0.95f, 0.87f)); rect(x0, y0, x1, y1);
    setColor(head); rect(x0, y1 - 0.14f, x1, y1);
    ui::drawText(0.5f * (x0 + x1), y1 - 0.095f, 0.0080f, rgb(1, 1, 1), title, true);
}
bool button(float x0, float y0, float x1, float y1, const char* s, bool selected)
{
    const bool hov = ui::mouse.valid && ui::mouse.x > x0 && ui::mouse.x < x1 && ui::mouse.y > y0 && ui::mouse.y < y1;
    setColor(selected ? rgb(0.20f, 0.60f, 0.42f) : hov ? rgb(0.98f, 0.75f, 0.25f) : rgb(0.90f, 0.55f, 0.20f));
    rect(x0, y0, x1, y1);
    if (selected) { setColor(rgb(1, 1, 1)); rect(x0, y0, x1, y0 + 0.008f); rect(x0, y1 - 0.008f, x1, y1); }
    ui::drawText(0.5f * (x0 + x1), 0.5f * (y0 + y1) - 0.022f, 0.0062f, rgb(1, 1, 1), s, true);
    return hov && ui::mouse.pressed;
}

void drawSettings()
{
    panel(-0.75f, -0.40f, 0.75f, 0.45f, rgb(0.30f, 0.32f, 0.45f), "SETTINGS");
    ui::drawText(0, 0.17f, 0.0062f, rgb(0.20f, 0.18f, 0.28f), "Your character (the fair and the mosque):", true);
    const bool w = game::playerWoman();
    if (button(-0.60f, -0.06f, -0.06f, 0.08f, w ? "> Woman <" : "Woman", w)) game::setPlayerWoman(true);
    if (button(0.06f, -0.06f, 0.60f, 0.08f, !w ? "> Man <" : "Man", !w)) game::setPlayerWoman(false);
    if (button(-0.20f, -0.32f, 0.20f, -0.18f, "Close", false)) settingsOpen = false;
}

void drawMosqueAsk()
{
    panel(-0.85f, -0.45f, 0.85f, 0.45f, rgb(0.08f, 0.40f, 0.30f), "VISIT THE MOSQUE");
    ui::drawText(0, 0.17f, 0.0062f, rgb(0.20f, 0.18f, 0.28f), "Which prayer hall would you like to visit?", true);
    ui::drawText(0, 0.09f, 0.0048f, rgb(0.40f, 0.36f, 0.45f), "You will play as a man or a woman to match.", true);
    const bool w = game::playerWoman();
    bool go = false, women = w;
    if (button(-0.70f, -0.14f, -0.06f, 0.00f, "Men's side", !w)) { go = true; women = false; }
    if (button(0.06f, -0.14f, 0.70f, 0.00f, "Women's side", w)) { go = true; women = true; }
    if (button(-0.20f, -0.37f, 0.20f, -0.23f, "Cancel", false)) mosqueAsk = false;
    if (go)
    {
        game::setPlayerWoman(women);
        mosque::enter(women ? mosque::Side::Women : mosque::Side::Men);
        current = SceneId::Mosque;
        mosqueAsk = false;
    }
}

// compass for the village view: north is up the screen (the mosque's mihrab faces west = left)
void drawCompass()
{
    const float cx = WORLD_W - 0.16f, cy = -0.62f, r = 0.085f;
    setColor(rgb(0.08f, 0.10f, 0.20f, 0.55f)); circle(cx, cy, r + 0.03f, 32);
    setColor(rgb(1, 1, 1, 0.85f)); ring(cx, cy, r + 0.012f, r + 0.012f, 32);
    setColor(rgb(0.90f, 0.25f, 0.25f)); tri(cx - 0.022f, cy, cx + 0.022f, cy, cx, cy + r);          // north needle
    setColor(rgb(0.92f, 0.92f, 0.95f)); tri(cx - 0.022f, cy, cx + 0.022f, cy, cx, cy - r);
    setColor(rgb(0.75f, 0.78f, 0.85f)); tri(cx, cy - 0.016f, cx, cy + 0.016f, cx + r * 0.75f, cy); tri(cx, cy - 0.016f, cx, cy + 0.016f, cx - r * 0.75f, cy);
    ui::drawText(cx, cy + r + 0.02f, 0.0055f, rgb(1.0f, 0.85f, 0.85f), "N", true);
    ui::drawText(cx, cy - r - 0.055f, 0.0048f, rgb(1, 1, 1, 0.9f), "S", true);
    ui::drawText(cx + r + 0.035f, cy - 0.018f, 0.0048f, rgb(1, 1, 1, 0.9f), "E", true);
    ui::drawText(cx - r - 0.035f, cy - 0.018f, 0.0048f, rgb(1, 1, 1, 0.9f), "W", true);
}

void drawToast(double now)
{
    const float age = (float)(now - toastStart);
    if (age < 0.0f || age > TOAST_TIME) return;
    // pop in (0.2 s), stay, fade out (last 0.6 s)
    const float a  = std::min(1.0f, age / 0.2f) * std::min(1.0f, ((float)TOAST_TIME - age) / 0.6f);
    const float sc = 0.9f + 0.1f * std::min(1.0f, age / 0.2f);
    const float px = 0.0068f * sc, y = -0.78f;
    const float w  = ui::textWidth(toastText, px) * 0.5f + 0.09f;
    setColor(rgb(0, 0, 0, 0.30f * a));            rect(-w + 0.01f, y - 0.065f, w + 0.01f, y + 0.055f);
    setColor(rgb(0.16f, 0.12f, 0.10f, 0.92f * a)); rect(-w, y - 0.055f, w, y + 0.065f);
    // yellow-black "construction" stripe on the left
    for (int i = 0; i < 4; i++)
    {
        setColor(i & 1 ? rgb(0.10f, 0.10f, 0.10f, a) : rgb(1.0f, 0.78f, 0.10f, a));
        quad(-w + i * 0.012f, y - 0.055f, -w + (i + 1) * 0.012f, y - 0.055f, -w + (i + 1) * 0.012f + 0.0f, y + 0.065f, -w + i * 0.012f, y + 0.065f);
    }
    ui::drawText(0.02f, y - 0.012f, px, rgb(1.0f, 0.92f, 0.70f, a), toastText, true);
}

}   // namespace

bool modalOpen() { return settingsOpen || mosqueAsk; }
bool closeModal()
{
    if (!settingsOpen && !mosqueAsk) return false;
    settingsOpen = mosqueAsk = false;
    return true;
}

bool isIntroOrGarden() { return current == SceneId::Intro || current == SceneId::Garden; }

const char* name(SceneId id)
{
    switch (id)
    {
    case SceneId::Intro:           return "Intro";
    case SceneId::Garden:          return "Garden";
    case SceneId::Playground:      return "Playground";
    case SceneId::Station:         return "Train Station";
    case SceneId::HospitalOutside: return "Hospital (outside)";
    case SceneId::Lab3D:           return "3D Lab";
    case SceneId::Fair:            return "Village Fair";
    case SceneId::Mosque:          return "Mosque";
    default:                       return "Hospital (inside)";
    }
}

// Restart = replay the opening film from the title screen. The GAME SESSION is kept:
// score, events and every location's state (patients, children, trains, flowers) stay
// exactly as they are. Only closing the application starts a new session.
void restartFromBeginning(double now)
{
    resetAnimation(now);          // the ONE shared clock goes back to the title screen
    if (current == SceneId::Fair) fair3d::leave();
    current = SceneId::Intro;
    game::countRestart();
}

void goToVillage(double now)
{
    goToVillageFilm(now);
    if (current == SceneId::Fair) fair3d::leave();     // food and balloons stay in the fair
    current = SceneId::Intro;
}

bool atVillageHub(const AnimState& s) { return current == SceneId::Intro && s.villageWait; }

bool hubClick(const char* placeName, double now)
{
    if (!placeName) return false;
    for (const world::Place& p : world::PLACES)
    {
        if (std::strcmp(p.name, placeName) != 0) continue;

        const mosque::Jamaah jm = mosque::jamaahNow();
        if (jm.active && p.kind != world::PlaceKind::Mosque)                  // congregation time: only the mosque is open
        {
            char b[96];
            const int left = std::max(0, (int)jm.secondsLeft);
            std::snprintf(b, sizeof(b), "It is %s congregation time - only the mosque is open (%d:%02d left)", jm.name, left / 60, left % 60);
            showMessage(b, now);
            return true;
        }
        
        if (!p.visitable) { showToast(p.name, now); return true; }
        switch (p.kind)
        {
        // case world::PlaceKind::Garden:     continueFilm(); break;            // the film zooms into the garden
        case world::PlaceKind::Garden:     jumpToPhase(PHASE_LIVING_GARDEN, now); break;   // straight into the garden, like the other places
        case world::PlaceKind::Playground: current = SceneId::Playground; break;
        case world::PlaceKind::Station:    current = SceneId::Station; break;
        case world::PlaceKind::Hospital:   current = SceneId::HospitalOutside; break;
        case world::PlaceKind::Fair:       current = SceneId::Fair; fair3d::enter(now); break;   // 3D, first person
        case world::PlaceKind::Mosque:     mosqueAsk = true; break;          // first: which prayer hall?
        default: showToast(p.name, now); break;
        }
        return true;
    }
    return false;
}

void updateLocation(double dt)
{
    mosque::tickClock(dt);                             // the prayer clock runs in every scene

    const bool  blocked = false;
    const float mx = ui::mouse.x, my = ui::mouse.y;
    const bool  valid = ui::mouse.valid && !blocked, down = ui::mouse.down && !blocked;
    const bool  pressed = ui::mouse.pressed && !blocked, released = ui::mouse.released && !blocked;

    if (current == SceneId::Playground)            // each location only runs while it is on screen
    {
        playground::Input in;
        in.x = mx; in.y = my; in.valid = valid; in.down = down; in.pressed = pressed; in.released = released;
        playground::update(dt, in);
        return;
    }
    if (current == SceneId::Fair) { fair3d::update(dt, ui::mouse); return; }
    if (current == SceneId::Mosque)
    {
        mosque::Input in; in.x = mx; in.y = my; in.valid = valid; in.pressed = pressed;
        mosque::update(dt, in);
        return;
    }
    if (current == SceneId::Lab3D)
    {
        lab3d::Input in;
        in.x = mx; in.y = my; in.valid = valid; in.down = down; in.pressed = pressed; in.released = released;
        lab3d::update(dt, in);
        return;
    }
    if (current == SceneId::Station)
    {
        station::Input in;
        in.x = mx; in.y = my; in.valid = valid; in.down = down; in.pressed = pressed; in.released = released;
        station::update(dt, in);
        return;
    }
    if (current != SceneId::HospitalOutside && current != SceneId::HospitalInside) return;
    hospital::Input in;
    in.x = ui::mouse.x; in.y = ui::mouse.y; in.valid = ui::mouse.valid;
    in.down = ui::mouse.down; in.pressed = ui::mouse.pressed; in.released = ui::mouse.released;
    const hospital::View v = current == SceneId::HospitalInside ? hospital::View::Inside : hospital::View::Outside;
    const hospital::Action a = hospital::update(dt, v, in);
    if (a == hospital::Action::GoInside)  current = SceneId::HospitalInside;
    if (a == hospital::Action::GoOutside) current = SceneId::HospitalOutside;
}

void drawLocation(const AnimState& s)
{
    const float t = (float)s.time;
    switch (current)
    {
    case SceneId::Playground:      playground::draw(t); break;
    case SceneId::Station:         station::draw(t);    break;
    case SceneId::Lab3D:           lab3d::draw(t);      break;
    case SceneId::Fair:            fair3d::draw(t);     break;
    case SceneId::Mosque:          mosque::draw(t);     break;
    case SceneId::HospitalOutside: hospital::draw(hospital::View::Outside, t); break;
    case SceneId::HospitalInside:  hospital::draw(hospital::View::Inside, t);  break;
    default: break;                                    // Intro / Garden are drawn by main.cpp
    }
}

void drawUI(const AnimState& s, double now)
{
    gfx::useTint = false;

    if ((current == SceneId::Garden || (current == SceneId::Intro && s.phase == PHASE_LIVING_GARDEN)))
    {
        char stat[96];
        const gardensim::Gardener& g = gardensim::gardener();
        const char* doing = g.state == gardensim::GState::InHouse ? "resting" : g.state == gardensim::GState::Watering ? "watering" :
                            g.state == gardensim::GState::Filling ? "filling the can" : "on the way";
        std::snprintf(stat, sizeof(stat), "Blooming %d   Thirsty %d   Gardener: %s", gardensim::bloomCount(), gardensim::thirstyCount(), doing);
        game::drawHud(game::Where::Garden, "The Garden", stat);
        game::drawFeed(-WORLD_W + 0.05f, 0.74f, true);            // garden: top-left, keeps the pond path clear
    }

    if ((current == SceneId::HospitalOutside || current == SceneId::HospitalInside))
        hospital::drawOverlay(current == SceneId::HospitalInside ? hospital::View::Inside : hospital::View::Outside);
    if (current == SceneId::Playground) playground::drawOverlay();
    if (current == SceneId::Station)    station::drawOverlay();
    if (current == SceneId::Lab3D)      lab3d::drawOverlay();
    if (current == SceneId::Fair)       fair3d::drawOverlay();
    if (current == SceneId::Mosque)     mosque::drawOverlay();

    if (s.waiting) { gfx::useTint = true; return; }       // title screen: no buttons, any click starts the film
    if (ui::backButton()) restartFromBeginning(now);
    if (ui::mapButton() && !atVillageHub(s)) goToVillage(now);         // MAP = back to the village hub (always shown)
    if (ui::inventoryButton((int)fair::prizes().size(), false)) inventory::toggle();   // the prize shelf
    if (ui::settingsButton(false)) { settingsOpen = !settingsOpen; mosqueAsk = false; }   // man / woman
    drawToast(now);
    if (atVillageHub(s)) drawCompass();
    if (current != SceneId::Mosque) drawJamaahBanner();
    inventory::drawOverlay((float)now);
    if (mosqueAsk && !atVillageHub(s)) mosqueAsk = false;
    if (mosqueAsk) drawMosqueAsk();
    if (settingsOpen) drawSettings();

    // clock + mode label (shows the real-time sync)
    const float ph = mosque::prayerClock();                                   // the clock keeps moving, also on a fixed demo time
    const int   hh = (int)ph, mm = (int)((ph - hh) * 60.0f);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%s  %02d:%02d%s", theme::modeName(theme::mode()), hh, mm, theme::isOverridden() ? " (TEST)" : "");
    ui::drawText(-WORLD_W + 0.04f, -0.96f, 0.0075f, rgb(1.0f, 1.0f, 1.0f, 0.85f), buf);
    gfx::useTint = true;
}

}   // namespace scenes
