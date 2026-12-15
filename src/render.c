#include "render.h"

#include <math.h>

// ------------------------------------------------------------------ palette
#define ARENA_BG ((Color){ 20, 20, 28, 255 })
#define SIDEBAR_BG ((Color){ 13, 13, 19, 255 })
#define WALL_COLOR ((Color){ 70, 74, 92, 255 })
#define DIVIDER ((Color){ 255, 255, 255, 22 })
#define TRACK ((Color){ 255, 255, 255, 18 })
#define TEXT_MAIN ((Color){ 235, 235, 240, 255 })
#define TEXT_DIM ((Color){ 140, 142, 155, 255 })
#define TEXT_FAINT ((Color){ 95, 97, 110, 255 })
#define C_ARRIVED ((Color){ 102, 191, 255, 255 })
#define C_ALIGN ((Color){ 90, 220, 120, 255 })
#define C_FOLLOW ((Color){ 255, 110, 110, 255 })
#define C_ACCENT ((Color){ 255, 190, 70, 255 })
#define C_SWARM ((Color){ 102, 191, 255, 255 })
#define C_NEURAL ((Color){ 200, 122, 255, 255 })

#define PAD 16
#define SB_X (SCREEN_W + PAD)
#define SB_W (SIDEBAR_W - 2 * PAD)

// ------------------------------------------------------------------ arena

// Colour = direction, so a swarm flying the same way is all one colour.
static Color heading_color(float angle)
{
    float deg = fmodf(angle * RAD2DEG + 360.0f, 360.0f);
    return ColorFromHSV(deg, 0.55f, 0.95f);
}

static void draw_agent(const Agent *a, Color c)
{
    Vector2 p = a->pos;
    Vector2 d = { cosf(a->angle), sinf(a->angle) };
    Vector2 perp = { d.y, -d.x };
    float s = AGENT_SIZE;
    Vector2 tip = { p.x + d.x * s, p.y + d.y * s };
    Vector2 left = { p.x - d.x * s * 0.5f + perp.x * s * 0.5f, p.y - d.y * s * 0.5f + perp.y * s * 0.5f };
    Vector2 right = { p.x - d.x * s * 0.5f - perp.x * s * 0.5f, p.y - d.y * s * 0.5f - perp.y * s * 0.5f };
    DrawTriangle(tip, left, right, c);
    if (a->following) DrawTriangleLines(tip, left, right, C_FOLLOW);
}

static void draw_arena(const Map *m, const Swarm *s, const ViewOptions *v)
{
    for (int i = 0; i < m->wallCount; i++) DrawRectangleRec(m->walls[i], WALL_COLOR);

    DrawCircleLinesV(m->start, START_ZONE_RADIUS, Fade(LIME, 0.5f));
    DrawText("A", (int)m->start.x - 5, (int)(m->start.y - START_ZONE_RADIUS) - 24, 20, LIME);
    DrawCircleV(m->goal, GOAL_RADIUS, Fade(ORANGE, 0.25f));
    DrawCircleLinesV(m->goal, GOAL_RADIUS, ORANGE);
    DrawText("B", (int)m->goal.x - 6, (int)m->goal.y - 9, 20, ORANGE);

    if (v->showCones)
        for (int i = 0; i < SWARM_SIZE; i++)
            if (s->agents[i].active)
            {
                float deg = s->agents[i].angle * RAD2DEG;
                DrawCircleSector(s->agents[i].pos, WALL_RANGE, deg - FOV_DEG / 2, deg + FOV_DEG / 2, 12,
                                 Fade(heading_color(s->agents[i].angle), 0.06f));
            }

    for (int i = 0; i < SWARM_SIZE; i++)
        if (s->agents[i].active) // faded while still in the start circle (can overlap there)
            draw_agent(&s->agents[i], Fade(heading_color(s->agents[i].angle), s->agents[i].launched ? 1.0f : 0.35f));
}

// ------------------------------------------------------------------ sidebar helpers

static void section(const char *title, int *y)
{
    *y += 10;
    DrawLine(SCREEN_W + PAD, *y, WINDOW_W - PAD, *y, DIVIDER);
    *y += 8;
    DrawText(title, SB_X, *y, 10, TEXT_FAINT);
    *y += 16;
}

static int chip(const char *text, int x, int y, Color c)
{
    int w = MeasureText(text, 10) + 14;
    DrawRectangleRounded((Rectangle){ (float)x, (float)y, (float)w, 18 }, 0.5f, 6, Fade(c, 0.18f));
    DrawText(text, x + 7, y + 4, 10, c);
    return w + 6;
}

static void bar(float x, float y, float w, float frac, Color c)
{
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    DrawRectangleRounded((Rectangle){ x, y, w, 5 }, 1, 4, TRACK);
    if (frac > 0) DrawRectangleRounded((Rectangle){ x, y, w * frac, 5 }, 1, 4, c);
}

// label on the left, value on the right, bar underneath
static void stat(const char *label, const char *value, float frac, Color c, int *y)
{
    DrawText(label, SB_X, *y, 12, TEXT_DIM);
    DrawText(value, WINDOW_W - PAD - MeasureText(value, 12), *y, 12, TEXT_MAIN);
    bar(SB_X, *y + 16, SB_W, frac, c);
    *y += 28;
}

// ------------------------------------------------------------------ sidebar sections

static void draw_header(const Map *m, const Swarm *s, const ViewOptions *v, int *y)
{
    DrawText("LAMPYRIS", SB_X, *y, 20, TEXT_MAIN);
    const char *speed = v->paused ? "PAUSED" : TextFormat("speed %s", v->speedLabel);
    DrawText(speed, WINDOW_W - PAD - MeasureText(speed, 12), *y + 5, 12, v->paused ? C_ACCENT : TEXT_DIM);
    *y += 30;

    int x = SB_X;
    x += chip(s->mode == MODE_SWARM ? "Swarm learning" : "Standard AI", x, *y, s->mode == MODE_SWARM ? C_SWARM : C_NEURAL);
    x += chip(m->name, x, *y, TEXT_DIM);
    chip(s->allowOverlap ? "Overlap ON" : "No overlap", x, *y, s->allowOverlap ? C_ACCENT : TEXT_DIM);
    *y += 22;
}

static void draw_epoch(const Swarm *s, const ViewOptions *v, int *y)
{
    section("EPOCH", y);
    int done = s->historyCount;
    const char *num = TextFormat("%d", done + 1);
    DrawText(num, SB_X, *y - 2, 28, TEXT_MAIN);
    int nx = SB_X + MeasureText(num, 28) + 8;
    DrawText(v->epochTarget ? TextFormat("of %d", v->epochTarget) : "no limit  (E to set)", nx, *y + 10, 12, TEXT_DIM);
    *y += 32;
    if (v->epochTarget)
    {
        bar(SB_X, *y, SB_W, (float)done / v->epochTarget, C_ACCENT);
        *y += 12;
    }
    stat("Time", TextFormat("%.1f / %.0f s", s->time, s->timeLimit), s->time / s->timeLimit,
         s->time > s->timeLimit - 5 ? C_FOLLOW : TEXT_DIM, y);
}

static void draw_live(const Swarm *s, int *y)
{
    section("THIS EPOCH", y);
    int arrived = swarm_arrived(s);
    stat("Reached B", TextFormat("%d / %d", arrived, SWARM_SIZE), (float)arrived / SWARM_SIZE, C_ARRIVED, y);
    stat("Same direction", TextFormat("%.0f%%", s->polarization * 100), s->polarization, C_ALIGN, y);
    stat("Following someone", TextFormat("%.0f%%", s->followingNow * 100), s->followingNow, C_FOLLOW, y);
}

static void draw_last(const Swarm *s, int *y)
{
    section("LAST EPOCH", y);
    if (s->historyCount == 0)
        DrawText("-", SB_X, *y, 12, TEXT_FAINT);
    else if (s->lastFirstTime >= 0)
        DrawText(TextFormat("%d arrived    first %.1f s    avg %.1f s", s->lastArrived, s->lastFirstTime, s->lastAvgTime),
                 SB_X, *y, 12, TEXT_MAIN);
    else
        DrawText("nobody reached B", SB_X, *y, 12, TEXT_MAIN);
    *y += 16;
    if (s->bestTopTime >= 0)
        DrawText(TextFormat("best time  %.2f s   (fastest 10%% avg)", s->bestTopTime), SB_X, *y, 12, C_ACCENT);
    *y += 15;
    DrawText(TextFormat("record  %s      fastest possible  ~%.2f s",
                        s->bestTimeEver >= 0 ? TextFormat("%.2f s", s->bestTimeEver) : "-", s->fastestPossible),
             SB_X, *y, 10, TEXT_DIM);
    *y += 12;
}

static void draw_graph(const Swarm *s, int *y)
{
    section("PROGRESS PER EPOCH", y);
    const int h = 64;
    Rectangle r = { SB_X, (float)*y, SB_W, h };
    DrawRectangleRec(r, Fade(BLACK, 0.35f));
    for (int k = 1; k < 4; k++)
        DrawLine((int)r.x, (int)(r.y + h * k / 4), (int)(r.x + r.width), (int)(r.y + h * k / 4), TRACK);

    const Color colors[3] = { C_ARRIVED, C_ALIGN, C_FOLLOW };
    int n = s->historyCount;
    if (n >= 2)
    {
        int from = n > (int)r.width ? n - (int)r.width : 0;
        const float *series[3] = { s->historyArrived, s->historyPolar, s->historyFollow };
        for (int k = 0; k < 3; k++)
            for (int i = from + 1; i < n; i++)
            {
                float x0 = r.x + (float)(i - 1 - from) / (n - 1 - from) * r.width;
                float x1 = r.x + (float)(i - from) / (n - 1 - from) * r.width;
                DrawLineEx((Vector2){ x0, r.y + h - series[k][i - 1] * h }, (Vector2){ x1, r.y + h - series[k][i] * h },
                           1.5f, colors[k]);
            }

        // best time (fastest 10% average) so far, as a fraction of the epoch time (lower = faster)
        float best = -1, prev = -1;
        for (int i = 0; i < n; i++)
        {
            float f = s->historyTop[i];
            if (f >= 0 && (best < 0 || f < best)) best = f;
            if (i > from && prev >= 0 && best >= 0)
            {
                float x0 = r.x + (float)(i - 1 - from) / (n - 1 - from) * r.width;
                float x1 = r.x + (float)(i - from) / (n - 1 - from) * r.width;
                DrawLineEx((Vector2){ x0, r.y + h - prev / s->timeLimit * h }, (Vector2){ x1, r.y + h - best / s->timeLimit * h },
                           1.5f, C_ACCENT);
            }
            prev = best;
        }
    }
    if (s->fastestPossible > 0) // fastest possible: dashed
    {
        float fy = r.y + h - s->fastestPossible / s->timeLimit * h;
        for (float x = r.x; x < r.x + r.width; x += 8) DrawLineEx((Vector2){ x, fy }, (Vector2){ x + 4, fy }, 1, Fade(C_ACCENT, 0.5f));
    }
    if (n < 2)
        DrawText("appears after 2 epochs", (int)r.x + 8, (int)r.y + h / 2 - 5, 10, TEXT_FAINT);
    *y += h + 6;

    int x = SB_X;
    const char *names[4] = { "reached B", "same dir", "following", "best time" };
    const Color legend[4] = { C_ARRIVED, C_ALIGN, C_FOLLOW, C_ACCENT };
    for (int k = 0; k < 4; k++)
    {
        DrawRectangle(x, *y + 3, 8, 4, legend[k]);
        DrawText(names[k], x + 12, *y, 10, TEXT_DIM);
        x += MeasureText(names[k], 10) + 20;
    }
    *y += 14;
}

static void draw_learned(const Swarm *s, int *y)
{
    if (s->mode != MODE_SWARM)
    {
        section("STANDARD AI", y);
        const char *lines[] = {
            TextFormat("each triangle: neural network (%d weights)", NN_WEIGHTS),
            "senses: cone, compass, clock (never B)",
            TextFormat("after each epoch: best %d%% kept,", GA_ELITE_PCT),
            "the rest bred from top scorers + mutation",
        };
        for (int i = 0; i < 4; i++) DrawText(lines[i], SB_X, *y + i * 15, 10, TEXT_DIM);
        *y += 60;
        return;
    }

    section("LEARNED SETTINGS  (swarm average + spread)", y);
    const int rowH = 12, labelW = 96;
    const float bx = SB_X + labelW, bw = SB_W - labelW;
    int row = 0;
    for (int g = 0; g < GENE_COUNT; g++)
    {
        if (brain_gene_is_heading(g)) continue;
        int ry = *y + row++ * rowH;
        DrawText(brain_gene_name(g), SB_X, ry, 10, TEXT_DIM);

        float mean = 0, lo = 1, hi = 0;
        for (int i = 0; i < SWARM_SIZE; i++)
        {
            float v = s->brains[i].g[g];
            mean += v;
            if (v < lo) lo = v;
            if (v > hi) hi = v;
        }
        mean /= SWARM_SIZE;
        DrawRectangle((int)bx, ry + 3, (int)bw, 5, TRACK);
        DrawRectangle((int)(bx + lo * bw), ry + 3, (int)((hi - lo) * bw) + 1, 5, Fade(C_SWARM, 0.3f));
        DrawRectangle((int)(bx + mean * bw) - 1, ry + 1, 3, 9, C_SWARM);
    }
    *y += row * rowH + 4;

    // route plan: one dial per 5 s segment. Arrow = average heading,
    // brightness = how much the swarm agrees on it.
    DrawText("route plan", SB_X, *y + 4, 10, TEXT_DIM);
    const float step = bw / ROUTE_STEPS;
    for (int k = 0; k < ROUTE_STEPS; k++)
    {
        int g = G_ROUTE_FIRST + k;
        float cx = 0, cy = 0;
        for (int i = 0; i < SWARM_SIZE; i++)
        {
            float h = brain_value(&s->brains[i], g);
            cx += cosf(h);
            cy += sinf(h);
        }
        float agree = sqrtf(cx * cx + cy * cy) / SWARM_SIZE, ang = atan2f(cy, cx);
        Vector2 c = { bx + step * (k + 0.5f), *y + 8 };
        DrawCircleLinesV(c, 7, TEXT_FAINT);
        DrawLineEx(c, (Vector2){ c.x + cosf(ang) * 7, c.y + sinf(ang) * 7 }, 2, Fade(C_SWARM, 0.3f + 0.7f * agree));
        const char *t = TextFormat("%.0fs", k * ROUTE_SEGMENT);
        DrawText(t, (int)c.x - MeasureText(t, 10) / 2, *y + 18, 10, TEXT_FAINT);
    }
    *y += 30;
}

static void draw_sidebar(const Map *m, const Swarm *s, const ViewOptions *v)
{
    DrawRectangle(SCREEN_W, 0, SIDEBAR_W, SCREEN_H, SIDEBAR_BG);
    int y = 14;
    draw_header(m, s, v, &y);
    draw_epoch(s, v, &y);
    draw_live(s, &y);
    draw_last(s, &y);
    draw_graph(s, &y);
    draw_learned(s, &y);
    DrawText("H  help & controls", SB_X, SCREEN_H - 20, 10, TEXT_FAINT);
}

// ------------------------------------------------------------------ overlays

static void draw_help(void)
{
    static const char *keys[][2] = {
        { "1 - 7", "speed: x1, x2, x4, x8, x16, x32, MAX" },
        { "P", "pause / resume" },
        { "SPACE", "end this epoch now" },
        { "E", "epochs to run (stops and saves when done)" },
        { "S", "save results now (CSV + PNG graph)" },
        { "UP / DOWN", "time per epoch +/- 5 s" },
        { "M", "next map (keeps brains, restarts graph)" },
        { "N", "learning: swarm / standard AI (restarts)" },
        { "O", "overlap on / off (restarts)" },
        { "R", "reset learning" },
        { "C", "show vision cones" },
        { "H", "close this help" },
    };
    const int n = sizeof(keys) / sizeof(keys[0]);
    const int w = 520, h = 96 + n * 24;
    const int x = (SCREEN_W - w) / 2, y = (SCREEN_H - h) / 2;

    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.5f));
    DrawRectangle(x, y, w, h, SIDEBAR_BG);
    DrawRectangleLines(x, y, w, h, DIVIDER);
    DrawText("Controls", x + 24, y + 20, 20, TEXT_MAIN);
    for (int i = 0; i < n; i++)
    {
        int ry = y + 60 + i * 24;
        DrawRectangle(x + 24, ry - 3, 84, 20, TRACK);
        DrawText(keys[i][0], x + 66 - MeasureText(keys[i][0], 12) / 2, ry + 1, 12, C_ACCENT);
        DrawText(keys[i][1], x + 124, ry + 1, 12, TEXT_MAIN);
    }
    DrawText("colour = direction    red outline = following someone", x + 24, y + h - 26, 12, TEXT_DIM);
}

static void draw_toast(const ViewOptions *v)
{
    if (v->toastTimer <= 0 || !v->toast[0]) return;
    float a = v->toastTimer < 1 ? v->toastTimer : 1;
    int w = MeasureText(v->toast, 14) + 32;
    Rectangle r = { (SCREEN_W - w) / 2.0f, SCREEN_H - 60, (float)w, 32 };
    DrawRectangleRounded(r, 0.5f, 8, Fade(SIDEBAR_BG, 0.92f * a));
    DrawText(v->toast, (int)r.x + 16, (int)r.y + 9, 14, Fade(TEXT_MAIN, a));
}

void render_scene(const Map *m, const Swarm *s, const ViewOptions *v)
{
    ClearBackground(ARENA_BG);
    draw_arena(m, s, v);
    draw_sidebar(m, s, v);
    if (v->showHelp) draw_help();
    draw_toast(v);
}

void render_frame(const Map *m, const Swarm *s, const ViewOptions *v)
{
    BeginDrawing();
    render_scene(m, s, v);
    EndDrawing();
}
