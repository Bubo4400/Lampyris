// Everything that draws to the screen: the arena on the left, the sidebar on
// the right, and overlays (help, messages).
#ifndef RENDER_H
#define RENDER_H

#include "map.h"
#include "swarm.h"

typedef struct
{
    const char *speedLabel; // "x1" ... "MAX"
    int paused;
    int epochTarget;  // 0 = no limit
    int showCones;    // draw every triangle's vision cone
    int showHelp;     // controls overlay
    char toast[256];  // short message at the bottom of the arena
    float toastTimer; // seconds left to show it
} ViewOptions;

void render_frame(const Map *m, const Swarm *s, const ViewOptions *v);

// Draws everything without BeginDrawing/EndDrawing, e.g. into a RenderTexture (used by tools/record).
void render_scene(const Map *m, const Swarm *s, const ViewOptions *v);

#endif
