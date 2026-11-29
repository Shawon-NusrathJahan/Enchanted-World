// fair3d.h - the VILLAGE FAIR in 3D: you walk through it as one of the villagers
//
// Controls:  W A S D / Up Down walk, Left Right turn, Shift run. Drag on the picture (touchpad or
//            mouse) to look around; a tap uses whatever the cursor points at. V changes the view:
//            first person, behind me, angled, top. The cursor hides while you walk with the keys
//            and comes back as soon as you move the mouse. Esc goes back to the village.
// Tickets:   bought at the booth by the gate with points from your Total score (fairlogic.h).
// Rides:     Ferris wheel, carousel, helter-skelter, chair swing - you sit on them (the camera is
//            attached to the moving seat through the same transforms that draw it).
// Shows:     circus under the big top (spotlights), hall of mirrors (stencil reflections).
// Games:     balloon darts, coconut shy, ring toss (projectiles + collision), duck pond (picking).
// Prizes go to the inventory shelf (button next to MAP).

#ifndef FAIR3D_H
#define FAIR3D_H

#include "ui.h"

struct GLFWwindow;

namespace fair3d
{

void setWindow(GLFWwindow* w);            // keys, right button and cursor mode are read directly
void enter(double now);                   // from the village hub
void leave();                             // back to the village (held food and balloons stay here)
void update(double dt, const ui::Mouse& m);
void draw(float t);
void drawOverlay();                       // HUD, signs, booth panel, ride / game captions
void key(int glfwKey);                    // V: change the view
bool consumesEsc();                       // Esc closes the how-to card / booth panel first
bool testSetup(const char* spec);         // headless tests: "walk:x,z,yaw ride:ferris:12 game:darts ..."

}   // namespace fair3d

namespace inventory
{
bool isOpen();
void toggle();
void close();
void drawOverlay(float t);                // the prize shelf (3D in its own viewport)
}

#endif
