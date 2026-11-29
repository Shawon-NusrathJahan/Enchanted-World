// mosque.h - the village mosque (2D scene): a men's prayer hall and a separate women's prayer hall
//
// The hall is seen from the side: the qibla wall with the mihrab is on the LEFT (west, like the
// mosque in the village), so the worshippers face left. A congregation follows the imam through
// the positions of salah (standing, bowing, prostrating, sitting) and people read the Quran.
// The time of day decides which prayer it is (Fajr, Dhuhr, Asr, Maghrib, Isha; Tahajjud at night).

#ifndef MOSQUE_H
#define MOSQUE_H

namespace mosque
{

enum class Side { Men, Women };

struct Input { float x = 0, y = 0; bool valid = false, pressed = false; };

void        enter(Side s);              // opens the hall of this side
Side        side();
void        update(double dt, const Input& in);
void        draw(float t);              // the hall (tinted by the time of day)
void        drawOverlay();              // title, prayer name, hover label (not tinted)
const char* prayerNow(float hour);      // the prayer of this hour ("Asr" ...)

// ---- the congregation (jama'ah) of each waqt: a fixed time, and the whole village goes ----
// local time (hours) when each congregation starts; it lasts 2 min (2 rak'ahs: Fajr),
// 3 min (3: Maghrib) or 5 min (4: Dhuhr, Asr, Isha). While it is on, only the mosque is open.
constexpr float JAMAAH_FAJR = 5.5f, JAMAAH_DHUHR = 13.5f, JAMAAH_ASR = 16.5f, JAMAAH_MAGHRIB = 17.75f, JAMAAH_ISHA = 20.0f;

struct Jamaah
{
    bool        active = false;         // the iqamah or the congregation is going on right now
    const char* name = "";              // "Dhuhr" ...
    int         rakahs = 0;
    float       elapsed = 0, length = 0, secondsLeft = 0;
};
void   tickClock(double dt);            // every frame: moves the prayer clock on
float  prayerClock();                   // hours: the real time, or a fixed demo time that keeps moving
Jamaah jamaahNow();
int    jamaahPose();                    // for the village view: -1 none, 0 standing, 1 bowing, 2 prostrating, 3 sitting
void   startJamaahNow();                // test / demo: J key starts this waqt's congregation now

}   // namespace mosque

#endif
