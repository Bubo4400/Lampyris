#include "swarm.h"

#include <math.h>
#include <string.h>

#include "rng.h"

#define FOV (FOV_DEG * DEG2RAD)

static float wrap_angle(float a)
{
    while (a > PI) a -= 2 * PI;
    while (a < -PI) a += 2 * PI;
    return a;
}

const char *swarm_mode_name(LearnMode mode)
{
    return mode == MODE_SWARM ? "Swarm (social learning)" : "Standard AI (neural net + genetic algorithm)";
}

void swarm_clear_history(Swarm *s)
{
    s->historyCount = 0;
    s->bestTopTime = -1;
}

void swarm_init(Swarm *s, LearnMode mode, int allowOverlap)
{
    float timeLimit = s->timeLimit > 0 ? s->timeLimit : DEFAULT_TIME_LIMIT;
    memset(s, 0, sizeof(*s));
    s->mode = mode;
    s->allowOverlap = allowOverlap;
    for (int i = 0; i < SWARM_SIZE; i++)
    {
        brain_randomize(&s->brains[i]);
        learner_init(&s->learners[i], &s->brains[i]);
        net_randomize(&s->nets[i]);
    }
    rng_init(&s->simRng, rng_u32());
    s->generation = 1;
    s->timeLimit = timeLimit;
    s->lastFirstTime = -1;
    s->lastAvgTime = -1;
    s->lastTopTime = -1;
    s->bestTopTime = -1;
    s->bestTimeEver = -1;
}

void swarm_start_run(Swarm *s, const Map *m)
{
    const int cols = 13;
    const int rows = (SWARM_SIZE + cols - 1) / cols;
    const float spacing = AGENT_RADIUS * 2 + 1.5f;

    s->time = 0;
    s->steps = 0;
    s->polarizationSum = 0;
    memset(s->met, 0, sizeof(s->met));

    // Same conditions every run: a score then only changes when the brain does.
    // Otherwise: shuffle start spots so nobody always gets the lucky front spot.
    int slot[SWARM_SIZE];
    for (int i = 0; i < SWARM_SIZE; i++) slot[i] = i;
    if (FIXED_CONDITIONS)
        rng_init(&s->simRng, CONDITIONS_SEED);
    else
        for (int i = SWARM_SIZE - 1; i > 0; i--)
        {
            int j = rng_u32_r(&s->simRng) % (i + 1), t = slot[i];
            slot[i] = slot[j];
            slot[j] = t;
        }

    for (int i = 0; i < SWARM_SIZE; i++)
    {
        Agent *a = &s->agents[i];
        memset(a, 0, sizeof(*a));
        if (SAME_START_SPOT)
            a->pos = m->start; // everyone at exactly the same spot
        else
        {
            a->pos.x = m->start.x + (slot[i] % cols - (cols - 1) * 0.5f) * spacing;
            a->pos.y = m->start.y + (slot[i] / cols - (rows - 1) * 0.5f) * spacing;
        }
        a->launched = !SAME_START_SPOT;
        a->startDistance = map_path_distance(m, a->pos);
        a->angle = (rng_float_r(&s->simRng) - 0.5f) * START_SPREAD_DEG * DEG2RAD;
        a->active = 1;
    }

    // theoretical fastest time from the best start spot (once per map)
    if (s->fastestFor != m->name)
    {
        float best = 1e9f;
        for (int i = 0; i < SWARM_SIZE; i++)
        {
            float d = map_shortest_route(m, s->agents[i].pos);
            if (d < best) best = d;
        }
        s->fastestPossible = (best - GOAL_RADIUS) / MAX_SPEED;
        s->fastestFor = m->name;
    }
}

// Everything triangle idx can perceive inside its 60 degree cone.
static void perceive(Swarm *s, const Map *m, int idx, Perception *p)
{
    Agent *a = &s->agents[idx];

    for (int r = 0; r < NUM_RAYS; r++)
    {
        float ang = a->angle - FOV / 2 + FOV * r / (NUM_RAYS - 1);
        p->wallRay[r] = map_raycast(m, a->pos, (Vector2){ cosf(ang), sinf(ang) }, WALL_RANGE);
        a->wallRay[r] = p->wallRay[r];
    }

    // visible triangles; keep the closest MAX_NEIGHBOURS
    p->nbCount = 0;
    a->following = 0;
    float alignSum = 0;
    int seen = 0;
    for (int j = 0; j < SWARM_SIZE; j++)
    {
        const Agent *o = &s->agents[j];
        if (j == idx || !o->active) continue;
        float dx = o->pos.x - a->pos.x, dy = o->pos.y - a->pos.y;
        float d2 = dx * dx + dy * dy;
        if (d2 > AGENT_RANGE * AGENT_RANGE) continue;
        float rel = wrap_angle(atan2f(dy, dx) - a->angle);
        if (fabsf(rel) > FOV / 2) continue;

        Neighbour n = { rel, sqrtf(d2), wrap_angle(o->angle - a->angle) };
        s->met[idx][j] = 1;
        alignSum += cosf(n.headingDiff);
        seen++;
        if (a->launched && o->launched && n.dist < FOLLOW_DIST && fabsf(rel) < FOLLOW_ANGLE_DEG * DEG2RAD &&
            fabsf(n.headingDiff) < FOLLOW_HEADING_DEG * DEG2RAD)
            a->following = 1;

        if (p->nbCount < MAX_NEIGHBOURS)
            p->nb[p->nbCount++] = n;
        else
        {
            int far = 0;
            for (int k = 1; k < MAX_NEIGHBOURS; k++)
                if (p->nb[k].dist > p->nb[far].dist) far = k;
            if (n.dist < p->nb[far].dist) p->nb[far] = n;
        }
    }
    if (seen > 0)
    {
        a->alignSum += alignSum / seen;
        a->alignSteps++;
    }

    // B is never sensed. All it knows is its own compass and the clock.
    p->heading = a->angle;
    p->time = s->time;

    // smooth random wandering
    a->wander += (rng_gauss_r(&s->simRng) - a->wander) * SIM_DT * 2.0f;
    p->wander = a->wander;
}

static void resolve_collisions(Swarm *s, const Map *m)
{
    const float minD = AGENT_RADIUS * 2; // they may touch, never overlap (unless allowOverlap)
    for (int iter = 0; iter < 3; iter++)
    {
        for (int i = 0; i < SWARM_SIZE && !s->allowOverlap; i++)
        {
            Agent *a = &s->agents[i];
            if (!a->active || !a->launched) continue; // still in the start circle: may overlap
            for (int j = i + 1; j < SWARM_SIZE; j++)
            {
                Agent *b = &s->agents[j];
                if (!b->active || !b->launched) continue;
                float dx = b->pos.x - a->pos.x, dy = b->pos.y - a->pos.y;
                float d2 = dx * dx + dy * dy;
                if (d2 >= minD * minD) continue;
                float d = sqrtf(d2);
                if (d < 1e-4f) { dx = 1; dy = 0; d = 1; }
                float push = (minD - d) * 0.5f;
                a->pos.x -= dx / d * push;
                a->pos.y -= dy / d * push;
                b->pos.x += dx / d * push;
                b->pos.y += dy / d * push;
            }
        }
        for (int i = 0; i < SWARM_SIZE; i++)
            if (s->agents[i].active) map_push_out(m, &s->agents[i].pos, AGENT_RADIUS);
    }
}

void swarm_step(Swarm *s, const Map *m)
{
    Perception p;
    float turn, speed;

    for (int i = 0; i < SWARM_SIZE; i++)
    {
        Agent *a = &s->agents[i];
        if (!a->active) continue;
        perceive(s, m, i, &p);
        if (s->mode == MODE_SWARM)
            brain_decide(&s->brains[i], &p, &turn, &speed);
        else
            net_decide(&s->nets[i], &p, a->speed, a->mem, &turn, &speed);
        a->angle = wrap_angle(a->angle + turn * SIM_DT);
        a->speed = speed;
        a->pos.x += cosf(a->angle) * a->speed * SIM_DT;
        a->pos.y += sinf(a->angle) * a->speed * SIM_DT;
        if (a->following) a->followTime += SIM_DT;
    }

    // leaving the start circle makes a triangle solid
    for (int i = 0; i < SWARM_SIZE; i++)
    {
        Agent *a = &s->agents[i];
        if (a->launched || !a->active) continue;
        float dx = a->pos.x - m->start.x, dy = a->pos.y - m->start.y;
        if (dx * dx + dy * dy > START_ZONE_RADIUS * START_ZONE_RADIUS) a->launched = 1;
    }

    resolve_collisions(s, m);
    s->time += SIM_DT;
    s->steps++;

    // reached B? + swarm stats
    float hx = 0, hy = 0;
    int active = 0, following = 0;
    for (int i = 0; i < SWARM_SIZE; i++)
    {
        Agent *a = &s->agents[i];
        if (!a->active) continue;
        float dx = a->pos.x - m->goal.x, dy = a->pos.y - m->goal.y;
        if (dx * dx + dy * dy < GOAL_RADIUS * GOAL_RADIUS)
        {
            a->active = 0;
            a->finished = 1;
            a->finishTime = s->time;
            continue;
        }
        hx += cosf(a->angle);
        hy += sinf(a->angle);
        following += a->following;
        active++;
    }
    s->polarization = active ? sqrtf(hx * hx + hy * hy) / active : s->polarization;
    s->followingNow = active ? (float)following / active : 0;
    s->polarizationSum += s->polarization;
}

int swarm_run_over(const Swarm *s)
{
    if (s->time >= s->timeLimit) return 1;
    for (int i = 0; i < SWARM_SIZE; i++)
        if (s->agents[i].active) return 0;
    return 1;
}

int swarm_arrived(const Swarm *s)
{
    int c = 0;
    for (int i = 0; i < SWARM_SIZE; i++) c += s->agents[i].finished;
    return c;
}

// The goals they are judged on:
//   - get as close as possible: share of the real path (around walls) covered
//   - be quick: bonus for reaching B early
//   - (the slowest are penalised afterwards, in swarm_learn)
// Minus time spent tailing someone, plus a little for flying the same way as
// its neighbours.
static float closeness(const Map *m, const Agent *a)
{
    if (a->finished) return 1.0f;
    float c = 1.0f - map_path_distance(m, a->pos) / a->startDistance;
    return c < 0 ? 0 : c;
}

static float score(const Swarm *s, const Map *m, const Agent *a)
{
    float alive = a->finished ? a->finishTime : s->time;
    float f = SCORE_CLOSE * closeness(m, a);
    if (a->finished)
    {
        // 0 at the time limit, 1 at the fastest possible time: every second saved counts the same,
        // right down to the limit
        float range = s->timeLimit - s->fastestPossible;
        float quick = range > 0.1f ? (s->timeLimit - a->finishTime) / range : (s->timeLimit - a->finishTime) / s->timeLimit;
        if (quick > 1) quick = 1;
        f += SCORE_QUICK * quick;
    }
    if (alive > 0) f -= FOLLOW_PENALTY * a->followTime / alive;
    if (a->alignSteps > 0) f += ALIGN_BONUS * a->alignSum / a->alignSteps;
    return f;
}

static float progress_blend(int generation, int runs, float start, float end)
{
    float t = (float)(generation - 1) / runs;
    if (t > 1) t = 1;
    return start + (end - start) * t;
}

// Swarm mode: everyone adapts towards its own best and towards the triangle
// that did best this run among those it met, using the settings that one has
// now (what works in the swarm as it is today, not a record from long ago).
static void learn_social(Swarm *s)
{
    static Brain current[SWARM_SIZE];
    memcpy(current, s->brains, sizeof(current)); // everyone learns from this run's brains
    float inertia = progress_blend(s->generation, LEARN_INERTIA_RUNS, LEARN_INERTIA_START, LEARN_INERTIA_END);
    for (int i = 0; i < SWARM_SIZE; i++)
    {
        int bestJ = i;
        for (int j = 0; j < SWARM_SIZE; j++)
            if (s->met[i][j] && s->agents[j].score > s->agents[bestJ].score) bestJ = j;
        learner_adapt(&s->learners[i], &s->brains[i], &current[bestJ], inertia);
    }
}

static int tournament(const Swarm *s)
{
    int best = rng_u32() % SWARM_SIZE;
    for (int k = 1; k < GA_TOURNAMENT; k++)
    {
        int c = rng_u32() % SWARM_SIZE;
        if (s->agents[c].score > s->agents[best].score) best = c;
    }
    return best;
}

// Standard AI mode: genetic algorithm. Keep the best, breed the rest.
static void learn_genetic(Swarm *s)
{
    static Net next[SWARM_SIZE];
    int order[SWARM_SIZE];
    for (int i = 0; i < SWARM_SIZE; i++) order[i] = i;
    for (int i = 1; i < SWARM_SIZE; i++) // sort best first
    {
        int v = order[i], j = i - 1;
        while (j >= 0 && s->agents[order[j]].score < s->agents[v].score) { order[j + 1] = order[j]; j--; }
        order[j + 1] = v;
    }

    float strength = progress_blend(s->generation, GA_MUTATION_RUNS, GA_MUTATION_START, GA_MUTATION_END);
    int elite = SWARM_SIZE * GA_ELITE_PCT / 100;
    for (int i = 0; i < SWARM_SIZE; i++)
    {
        if (i < elite)
            next[i] = s->nets[order[i]];
        else
        {
            net_crossover(&s->nets[tournament(s)], &s->nets[tournament(s)], &next[i]);
            net_mutate(&next[i], GA_MUTATION_RATE, strength);
        }
    }
    memcpy(s->nets, next, sizeof(next));
}

void swarm_learn(Swarm *s, const Map *m)
{
    // ---- rank by speed: arrivals first (earliest first), then by how close they got
    int order[SWARM_SIZE];
    float pace[SWARM_SIZE];
    for (int i = 0; i < SWARM_SIZE; i++)
    {
        const Agent *a = &s->agents[i];
        pace[i] = a->finished ? 2.0f + (s->timeLimit - a->finishTime) / s->timeLimit : closeness(m, a);
        order[i] = i;
    }
    for (int i = 1; i < SWARM_SIZE; i++) // insertion sort, slowest first
    {
        int v = order[i], j = i - 1;
        while (j >= 0 && pace[order[j]] > pace[v]) { order[j + 1] = order[j]; j--; }
        order[j + 1] = v;
    }
    int slowCount = (int)(SWARM_SIZE * SLOW_FRACTION);
    for (int k = 0; k < SWARM_SIZE; k++) s->agents[order[k]].slow = k < slowCount;

    // ---- score everyone and collect stats
    int arrived = 0;
    float first = -1, timeSum = 0, scoreSum = 0, followSum = 0;
    for (int i = 0; i < SWARM_SIZE; i++)
    {
        Agent *a = &s->agents[i];
        a->score = score(s, m, a) - (a->slow ? SLOW_PENALTY : 0);
        scoreSum += a->score;
        float alive = a->finished ? a->finishTime : s->time;
        if (alive > 0) followSum += a->followTime / alive;
        if (a->finished)
        {
            arrived++;
            timeSum += a->finishTime;
            if (first < 0 || a->finishTime < first) first = a->finishTime;
        }
        learner_record(&s->learners[i], &s->brains[i], a->score);
    }
    s->lastArrived = arrived;
    s->lastFirstTime = first;
    s->lastAvgTime = arrived ? timeSum / arrived : -1;
    s->lastPolarization = s->steps ? s->polarizationSum / s->steps : 0;
    s->lastFollowing = followSum / SWARM_SIZE;
    s->lastAvgScore = scoreSum / SWARM_SIZE;

    // fastest 10%: average of the K quickest (non-arrivals count as the time limit)
    {
        float times[SWARM_SIZE];
        for (int i = 0; i < SWARM_SIZE; i++)
            times[i] = s->agents[i].finished ? s->agents[i].finishTime : s->timeLimit;
        int k = (int)(SWARM_SIZE * TOP_FRACTION);
        if (k < 1) k = 1;
        float sum = 0;
        for (int a = 0; a < k; a++) // partial selection sort: k smallest
        {
            int mi = a;
            for (int b = a + 1; b < SWARM_SIZE; b++)
                if (times[b] < times[mi]) mi = b;
            float t = times[a];
            times[a] = times[mi];
            times[mi] = t;
            sum += times[a];
        }
        s->lastTopTime = sum / k;
        if (s->bestTopTime < 0 || s->lastTopTime < s->bestTopTime) s->bestTopTime = s->lastTopTime;
    }
    if (first >= 0 && (s->bestTimeEver < 0 || first < s->bestTimeEver)) s->bestTimeEver = first;
    if (s->historyCount < HISTORY_LEN)
    {
        s->historyArrived[s->historyCount] = (float)arrived / SWARM_SIZE;
        s->historyPolar[s->historyCount] = s->lastPolarization;
        s->historyFollow[s->historyCount] = s->lastFollowing;
        s->historyFirst[s->historyCount] = s->lastFirstTime;
        s->historyAvgTime[s->historyCount] = s->lastAvgTime;
        s->historyScore[s->historyCount] = s->lastAvgScore;
        s->historyTop[s->historyCount] = s->lastTopTime;
        s->historyCount++;
    }

    if (s->mode == MODE_SWARM)
        learn_social(s);
    else
        learn_genetic(s);
    s->generation++;
}

void swarm_average_brain(const Swarm *s, float out[GENE_COUNT])
{
    for (int g = 0; g < GENE_COUNT; g++)
    {
        float sum = 0;
        for (int i = 0; i < SWARM_SIZE; i++) sum += brain_value(&s->brains[i], g);
        out[g] = sum / SWARM_SIZE;
    }
}
