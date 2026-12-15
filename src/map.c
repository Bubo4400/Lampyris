#include "map.h"

#include <math.h>
#include <string.h>

static void add_wall(Map *m, float x, float y, float w, float h)
{
    if (m->wallCount < MAX_WALLS) m->walls[m->wallCount++] = (Rectangle){ x, y, w, h };
}

static int cell_blocked(const Map *m, int cx, int cy)
{
    float px = cx * FLOW_CELL + FLOW_CELL * 0.5f, py = cy * FLOW_CELL + FLOW_CELL * 0.5f;
    for (int i = 0; i < m->wallCount; i++)
    {
        Rectangle r = m->walls[i];
        if (px > r.x - AGENT_RADIUS && px < r.x + r.width + AGENT_RADIUS && py > r.y - AGENT_RADIUS &&
            py < r.y + r.height + AGENT_RADIUS)
            return 1;
    }
    return 0;
}

// Flood fill outward from B so a triangle stuck behind a wall right next to B
// doesn't count as "close".
static void build_flow(Map *m)
{
    static int queue[FLOW_W * FLOW_H];
    static unsigned char blocked[FLOW_W * FLOW_H];
    static unsigned char inQueue[FLOW_W * FLOW_H];
    const int total = FLOW_W * FLOW_H;

    for (int y = 0; y < FLOW_H; y++)
        for (int x = 0; x < FLOW_W; x++)
        {
            blocked[y * FLOW_W + x] = cell_blocked(m, x, y);
            m->flow[y * FLOW_W + x] = 1e9f;
        }
    memset(inQueue, 0, sizeof(inQueue));

    static const int dx[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
    static const int dy[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
    static const float cost[8] = { 1, 1, 1, 1, 1.414f, 1.414f, 1.414f, 1.414f };

    int head = 0, tail = 0;
    int g = (int)(m->goal.y / FLOW_CELL) * FLOW_W + (int)(m->goal.x / FLOW_CELL);
    m->flow[g] = 0;
    queue[tail++] = g;
    inQueue[g] = 1;

    while (head != tail)
    {
        int c = queue[head];
        head = (head + 1) % total;
        inQueue[c] = 0;
        int cx = c % FLOW_W, cy = c / FLOW_W;
        for (int k = 0; k < 8; k++)
        {
            int nx = cx + dx[k], ny = cy + dy[k];
            if (nx < 0 || ny < 0 || nx >= FLOW_W || ny >= FLOW_H) continue;
            int n = ny * FLOW_W + nx;
            if (blocked[n]) continue;
            float d = m->flow[c] + cost[k] * FLOW_CELL;
            if (d < m->flow[n])
            {
                m->flow[n] = d;
                if (!inQueue[n])
                {
                    inQueue[n] = 1;
                    queue[tail] = n;
                    tail = (tail + 1) % total;
                }
            }
        }
    }
}

void map_load(Map *m, int index)
{
    m->wallCount = 0;
    m->start = (Vector2){ 140, 360 };
    m->goal = (Vector2){ 1180, 360 };

    // borders
    add_wall(m, 0, 0, SCREEN_W, 10);
    add_wall(m, 0, SCREEN_H - 10, SCREEN_W, 10);
    add_wall(m, 0, 0, 10, SCREEN_H);
    add_wall(m, SCREEN_W - 10, 0, 10, SCREEN_H);

    switch (index)
    {
    case 0:
        m->name = "One wall";
        add_wall(m, 620, 170, 30, 380);
        break;
    case 1:
        m->name = "Zigzag";
        add_wall(m, 420, 10, 30, 470);
        add_wall(m, 830, 240, 30, 470);
        break;
    case 2:
        m->name = "Pillars";
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++) add_wall(m, 400 + i * 170 + (j % 2) * 85, 90 + j * 160, 50, 50);
        break;
    default:
        m->name = "Gates";
        add_wall(m, 380, 10, 30, 300);
        add_wall(m, 380, 410, 30, 300);
        add_wall(m, 700, 150, 30, 420);
        add_wall(m, 1000, 10, 30, 250);
        add_wall(m, 1000, 470, 30, 240);
        break;
    }

    build_flow(m);
    m->startDistance = map_path_distance(m, m->start);
}

float map_path_distance(const Map *m, Vector2 p)
{
    int cx = (int)(p.x / FLOW_CELL), cy = (int)(p.y / FLOW_CELL);
    if (cx < 0) cx = 0;
    if (cy < 0) cy = 0;
    if (cx >= FLOW_W) cx = FLOW_W - 1;
    if (cy >= FLOW_H) cy = FLOW_H - 1;
    float best = m->flow[cy * FLOW_W + cx];
    if (best > 1e8f) // hugging a wall: use the best nearby cell
        for (int oy = -2; oy <= 2; oy++)
            for (int ox = -2; ox <= 2; ox++)
            {
                int x = cx + ox, y = cy + oy;
                if (x < 0 || y < 0 || x >= FLOW_W || y >= FLOW_H) continue;
                if (m->flow[y * FLOW_W + x] < best) best = m->flow[y * FLOW_W + x];
            }
    return best;
}

// Ray vs rectangle (slab method). Returns -1 if no hit.
static float ray_rect(Vector2 o, Vector2 d, Rectangle r)
{
    float tmin = 0, tmax = 1e9f;
    float ro[2] = { o.x, o.y }, rd[2] = { d.x, d.y };
    float lo[2] = { r.x, r.y }, hi[2] = { r.x + r.width, r.y + r.height };
    for (int a = 0; a < 2; a++)
    {
        if (fabsf(rd[a]) < 1e-8f)
        {
            if (ro[a] < lo[a] || ro[a] > hi[a]) return -1;
            continue;
        }
        float t1 = (lo[a] - ro[a]) / rd[a], t2 = (hi[a] - ro[a]) / rd[a];
        if (t1 > t2) { float t = t1; t1 = t2; t2 = t; }
        if (t1 > tmin) tmin = t1;
        if (t2 < tmax) tmax = t2;
        if (tmin > tmax) return -1;
    }
    return tmin;
}

float map_raycast(const Map *m, Vector2 origin, Vector2 dir, float maxDist)
{
    float best = maxDist;
    for (int i = 0; i < m->wallCount; i++)
    {
        float t = ray_rect(origin, dir, m->walls[i]);
        if (t >= 0 && t < best) best = t;
    }
    return best;
}

void map_push_out(const Map *m, Vector2 *pos, float radius)
{
    for (int i = 0; i < m->wallCount; i++)
    {
        Rectangle r = m->walls[i];
        float cx = fmaxf(r.x, fminf(pos->x, r.x + r.width));
        float cy = fmaxf(r.y, fminf(pos->y, r.y + r.height));
        float dx = pos->x - cx, dy = pos->y - cy;
        float d2 = dx * dx + dy * dy;
        if (d2 >= radius * radius) continue;
        if (d2 > 1e-6f)
        {
            float d = sqrtf(d2);
            pos->x += dx / d * (radius - d);
            pos->y += dy / d * (radius - d);
        }
        else
        {
            // centre is inside the wall: push out along the shortest axis
            float left = pos->x - r.x, right = r.x + r.width - pos->x;
            float top = pos->y - r.y, bottom = r.y + r.height - pos->y;
            float mn = fminf(fminf(left, right), fminf(top, bottom));
            if (mn == left) pos->x = r.x - radius;
            else if (mn == right) pos->x = r.x + r.width + radius;
            else if (mn == top) pos->y = r.y - radius;
            else pos->y = r.y + r.height + radius;
        }
    }
}

// ------------------------------------------------------------------ shortest route
// Visibility graph: the route only bends at (inflated) wall corners, so the
// shortest route is the shortest chain start -> corners -> B where each leg
// doesn't cross a wall.

static int segment_clear(const Map *m, Vector2 a, Vector2 b)
{
    const float grow = AGENT_RADIUS - 0.5f; // a bit less than the corners, so touching is allowed
    float dx = b.x - a.x, dy = b.y - a.y, len = sqrtf(dx * dx + dy * dy);
    if (len < 1e-3f) return 1;
    Vector2 d = { dx / len, dy / len };
    for (int i = 0; i < m->wallCount; i++)
    {
        Rectangle r = m->walls[i];
        Rectangle g = { r.x - grow, r.y - grow, r.width + 2 * grow, r.height + 2 * grow };
        float t = ray_rect(a, d, g);
        if (t >= 0 && t < len) return 0;
        // ray_rect reports 0 when starting inside: also blocked
    }
    return 1;
}

float map_shortest_route(const Map *m, Vector2 p)
{
    enum { MAXN = MAX_WALLS * 4 + 2 };
    Vector2 node[MAXN];
    int n = 0;
    node[n++] = p;
    node[n++] = m->goal;
    for (int i = 0; i < m->wallCount; i++)
    {
        Rectangle r = m->walls[i];
        float x0 = r.x - AGENT_RADIUS, y0 = r.y - AGENT_RADIUS;
        float x1 = r.x + r.width + AGENT_RADIUS, y1 = r.y + r.height + AGENT_RADIUS;
        Vector2 c[4] = { { x0, y0 }, { x1, y0 }, { x0, y1 }, { x1, y1 } };
        for (int k = 0; k < 4; k++)
            if (c[k].x > 0 && c[k].y > 0 && c[k].x < SCREEN_W && c[k].y < SCREEN_H) node[n++] = c[k];
    }

    // Dijkstra
    float dist[MAXN];
    int done[MAXN] = { 0 };
    for (int i = 0; i < n; i++) dist[i] = 1e9f;
    dist[0] = 0;
    for (;;)
    {
        int u = -1;
        for (int i = 0; i < n; i++)
            if (!done[i] && dist[i] < 1e8f && (u < 0 || dist[i] < dist[u])) u = i;
        if (u < 0 || u == 1) break;
        done[u] = 1;
        for (int v = 0; v < n; v++)
        {
            if (done[v]) continue;
            float dx = node[v].x - node[u].x, dy = node[v].y - node[u].y;
            float w = sqrtf(dx * dx + dy * dy);
            if (dist[u] + w < dist[v] && segment_clear(m, node[u], node[v])) dist[v] = dist[u] + w;
        }
    }
    return dist[1];
}
