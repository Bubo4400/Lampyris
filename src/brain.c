#include "brain.h"

#include <math.h>

#include "raylib.h"
#include "rng.h"

#define FOV (FOV_DEG * DEG2RAD)

// Real range of every setting. Minimums on separation and alignment keep the
// swarm rules alive whatever is learned.
typedef struct
{
    const char *name;
    float lo, hi;
} GeneInfo;

static const GeneInfo GENES[G_ROUTE_FIRST] = {
    [G_SEPARATION] = { "separation", 0.8f, 6.0f },
    [G_SEP_DIST] = { "separation dist", AGENT_RADIUS * 2.0f, AGENT_RADIUS * 6.0f },
    [G_ALIGNMENT] = { "alignment", 0.3f, 4.0f },
    [G_COHESION] = { "cohesion", 0.0f, 2.0f },
    [G_ROUTE] = { "follow route", 0.0f, 4.0f },
    [G_WALL] = { "wall avoid", 0.0f, 8.0f },
    [G_SIDE] = { "turn side", -1.0f, 1.0f },
    [G_WANDER] = { "wander", 0.0f, 1.5f },
    [G_SPEED] = { "speed", 0.3f * MAX_SPEED, MAX_SPEED },
    [G_BRAKE] = { "brake", 0.0f, 0.9f },
    [G_WALL_LOOK] = { "wall look", 0.2f * WALL_RANGE, WALL_RANGE },
};

static const char *ROUTE_NAMES[] = { "route  0-5s", "route  5-10s", "route 10-15s", "route 15-20s",
                                     "route 20-25s", "route 25-30s", "route 30-35s", "route 35-40s" };

static GeneInfo gene_info(int gene)
{
    if (gene < G_ROUTE_FIRST) return GENES[gene];
    int k = gene - G_ROUTE_FIRST;
    return (GeneInfo){ k < 8 ? ROUTE_NAMES[k] : "route", -PI, PI }; // a compass heading
}

const char *brain_gene_name(int gene) { return gene_info(gene).name; }
int brain_gene_is_heading(int gene) { return gene >= G_ROUTE_FIRST; }

float brain_value(const Brain *b, int gene)
{
    GeneInfo g = gene_info(gene);
    return g.lo + b->g[gene] * (g.hi - g.lo);
}

static float wrap(float a)
{
    while (a > PI) a -= 2 * PI;
    while (a < -PI) a += 2 * PI;
    return a;
}

// Where the route plan says to head right now (smoothly blended between segments).
static float route_heading(const Brain *b, float time)
{
    float f = time / ROUTE_SEGMENT - 0.5f;
    if (f < 0) f = 0;
    int k = (int)f;
    if (k >= ROUTE_STEPS - 1) return brain_value(b, G_ROUTE_FIRST + ROUTE_STEPS - 1);
    float t = f - k;
    float h0 = brain_value(b, G_ROUTE_FIRST + k), h1 = brain_value(b, G_ROUTE_FIRST + k + 1);
    return wrap(h0 + wrap(h1 - h0) * t);
}

void brain_randomize(Brain *b)
{
    for (int i = 0; i < GENE_COUNT; i++) b->g[i] = rng_float();
}

static float sgn(float x) { return x < 0 ? -1.0f : 1.0f; }

void brain_decide(const Brain *b, const Perception *p, float *turn, float *speed)
{
    const float side = sgn(brain_value(b, G_SIDE));
    const float sepDist = brain_value(b, G_SEP_DIST);
    const float wallLook = brain_value(b, G_WALL_LOOK);
    float t = 0, ahead = 0;

    // walls: a close wall on one side turns us the other way
    float wallTurn = 0;
    for (int r = 0; r < NUM_RAYS; r++)
    {
        float rel = -FOV / 2 + FOV * r / (NUM_RAYS - 1);
        float c = 1.0f - p->wallRay[r] / wallLook;
        if (c <= 0) continue;
        wallTurn += (fabsf(rel) < 0.01f ? side * 2.0f : -sgn(rel)) * c;
        if (fabsf(rel) < FOV / 4 && c > ahead) ahead = c;
    }
    t += brain_value(b, G_WALL) * wallTurn;

    // other triangles: separation, alignment, cohesion
    float sep = 0, align = 0, coh = 0;
    int far = 0;
    for (int i = 0; i < p->nbCount; i++)
    {
        const Neighbour *n = &p->nb[i];
        align += n->headingDiff;
        if (n->dist < sepDist)
        {
            float c = 1.0f - (n->dist - AGENT_RADIUS * 2) / (sepDist - AGENT_RADIUS * 2 + 1e-3f);
            if (c > 1) c = 1;
            // dead ahead -> sidestep instead of tailing it
            sep += (fabsf(n->rel) < 0.1f ? side : -sgn(n->rel)) * c;
            if (fabsf(n->rel) < FOV / 4 && c > ahead) ahead = c;
        }
        else
        {
            coh += n->rel;
            far++;
        }
    }
    if (sep > 2) sep = 2; // in a crowd, don't let separation drown out everything else
    if (sep < -2) sep = -2;
    if (p->nbCount > 0) align /= p->nbCount;
    if (far > 0) coh /= far;
    t += brain_value(b, G_SEPARATION) * sep + brain_value(b, G_ALIGNMENT) * align + brain_value(b, G_COHESION) * coh;

    t += brain_value(b, G_ROUTE) * wrap(route_heading(b, p->time) - p->heading);
    t += brain_value(b, G_WANDER) * p->wander;

    if (t > MAX_TURN) t = MAX_TURN;
    if (t < -MAX_TURN) t = -MAX_TURN;
    *turn = t;
    *speed = brain_value(b, G_SPEED) * (1.0f - brain_value(b, G_BRAKE) * ahead);
}
