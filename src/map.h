// The arena: walls, start point A, goal point B, and a hidden distance field
// used only for scoring (the triangles never see it).
#ifndef MAP_H
#define MAP_H

#include "config.h"
#include "raylib.h"

#define NUM_MAPS 4

typedef struct
{
    const char *name;
    Rectangle walls[MAX_WALLS];
    int wallCount;
    Vector2 start; // A
    Vector2 goal;  // B
    float flow[FLOW_W * FLOW_H]; // path distance to B, around walls
    float startDistance;         // path distance from A to B
} Map;

void map_load(Map *m, int index);

// Path distance from p to B (going around walls).
float map_path_distance(const Map *m, Vector2 p);

// Distance along a ray to the first wall, capped at maxDist.
float map_raycast(const Map *m, Vector2 origin, Vector2 dir, float maxDist);

// Length of the shortest route from p to B for a triangle (a circle of
// AGENT_RADIUS), going around walls. Used for the "fastest possible" time.
float map_shortest_route(const Map *m, Vector2 p);

// Moves a circle out of any wall it is overlapping.
void map_push_out(const Map *m, Vector2 *pos, float radius);

#endif
