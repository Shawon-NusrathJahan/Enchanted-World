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

}   // namespace mosque

#endif
