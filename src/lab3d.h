// lab3d.h - "3D Lab": a test stage for the 3D foundation (key 9, not part of the story)
//
// It shows every piece of the 3D pipeline the mountain fly-over and the village fair will use:
// own perspective / orthographic + lookAt matrices, z-buffer, back-face culling, Phong
// lighting with the real-time sun / moon and street lamps, Gouraud vs flat shading, fog,
// diamond-square terrain, surfaces of revolution, hierarchical transforms (a Ferris wheel
// whose gondolas stay upright), planar shadows, view-frustum culling and ray picking.

#ifndef LAB3D_H
#define LAB3D_H

namespace lab3d
{

struct Input { float x = 0, y = 0; bool valid = false, down = false, pressed = false, released = false; };

void update(double dt, const Input& in);
void draw(float t);
void drawOverlay();
void key(int glfwKey);      // F shading, G fog, P projection, C back-face culling

}   // namespace lab3d

#endif
