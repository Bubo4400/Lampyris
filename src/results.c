#include "results.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "raylib.h"

// ------------------------------------------------------------------ data

void series_compute_best(Series *s)
{
    float best = -1, bestTop = -1;
    for (int i = 0; i < s->count; i++)
    {
        if (s->first[i] >= 0 && (best < 0 || s->first[i] < best)) best = s->first[i];
        if (s->top[i] >= 0 && (bestTop < 0 || s->top[i] < bestTop)) bestTop = s->top[i];
        s->best[i] = best;
        s->bestTop[i] = bestTop;
    }
}

void series_from_swarm(Series *out, const Swarm *s, const Map *m)
{
    snprintf(out->name, sizeof(out->name), "%s - %s%s", s->mode == MODE_SWARM ? "Swarm" : "Standard AI", m->name,
             s->allowOverlap ? " (overlap)" : "");
    out->count = s->historyCount;
    for (int i = 0; i < s->historyCount; i++)
    {
        out->arrived[i] = s->historyArrived[i] * SWARM_SIZE;
        out->first[i] = s->historyFirst[i];
        out->avgTime[i] = s->historyAvgTime[i];
        out->polar[i] = s->historyPolar[i] * 100;
        out->follow[i] = s->historyFollow[i] * 100;
        out->score[i] = s->historyScore[i];
        out->top[i] = s->historyTop[i];
    }
    out->fastest = s->fastestPossible > 0 ? s->fastestPossible : -1;
    series_compute_best(out);
}

static void slug(const char *in, char *out, int size)
{
    int k = 0;
    for (; *in && k < size - 1; in++)
    {
        if (isalnum((unsigned char)*in))
            out[k++] = (char)tolower((unsigned char)*in);
        else if (k > 0 && out[k - 1] != '-')
            out[k++] = '-';
    }
    while (k > 0 && out[k - 1] == '-') k--;
    out[k] = 0;
}

static int write_csv(const Series *se, const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return 0;
    fprintf(f, "# name: %s\n", se->name);
    fprintf(f, "# fastest_possible: %.3f\n", se->fastest);
    fprintf(f, "epoch,arrived,first_time,avg_time,same_direction_pct,following_pct,avg_score,record_time,fastest10_time,best_fastest10_time\n");
    for (int i = 0; i < se->count; i++)
        fprintf(f, "%d,%.0f,%.3f,%.3f,%.2f,%.2f,%.4f,%.3f,%.3f,%.3f\n", i + 1, se->arrived[i], se->first[i],
                se->avgTime[i], se->polar[i], se->follow[i], se->score[i], se->best[i], se->top[i], se->bestTop[i]);
    fclose(f);
    return 1;
}

int results_load_csv(const char *path, Series *out)
{
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    memset(out, 0, sizeof(*out));
    out->fastest = -1;

    // default name: file name without folder and extension
    const char *base = strrchr(path, '/');
    snprintf(out->name, sizeof(out->name), "%s", base ? base + 1 : path);
    char *dot = strrchr(out->name, '.');
    if (dot) *dot = 0;

    char line[512];
    while (fgets(line, sizeof(line), f) && out->count < HISTORY_LEN)
    {
        if (strncmp(line, "# name: ", 8) == 0)
        {
            snprintf(out->name, sizeof(out->name), "%.127s", line + 8);
            out->name[strcspn(out->name, "\r\n")] = 0;
            continue;
        }
        if (strncmp(line, "# fastest_possible: ", 20) == 0)
        {
            out->fastest = (float)atof(line + 20);
            continue;
        }
        int epoch;
        float a, fi, av, po, fo, sc, rec, top = -1, btop;
        int got = sscanf(line, "%d,%f,%f,%f,%f,%f,%f,%f,%f,%f", &epoch, &a, &fi, &av, &po, &fo, &sc, &rec, &top, &btop);
        if (got >= 7)
        {
            int i = out->count++;
            out->top[i] = got >= 9 ? top : -1; // older CSVs don't have it
            out->arrived[i] = a;
            out->first[i] = fi;
            out->avgTime[i] = av;
            out->polar[i] = po;
            out->follow[i] = fo;
            out->score[i] = sc;
        }
    }
    fclose(f);
    series_compute_best(out); // works for older CSVs without the best_time column too
    return out->count > 0;
}

int results_save(const Swarm *s, const Map *m, char *outBase, int outSize)
{
    static Series se;
    series_from_swarm(&se, s, m);
    if (se.count == 0) return 0;

    mkdir(RESULTS_DIR, 0755);
    char when[32], mapSlug[64];
    time_t now = time(NULL);
    strftime(when, sizeof(when), "%Y-%m-%d_%H-%M-%S", localtime(&now));
    slug(m->name, mapSlug, sizeof(mapSlug));
    snprintf(outBase, outSize, RESULTS_DIR "/%s_%s_%s%s_%dep", when, s->mode == MODE_SWARM ? "swarm" : "standard-ai",
             mapSlug, s->allowOverlap ? "_overlap" : "", se.count);

    char path[512];
    snprintf(path, sizeof(path), "%s.csv", outBase);
    if (!write_csv(&se, path)) return 0;
    snprintf(path, sizeof(path), "%s.png", outBase);
    return results_plot_png(&se, 1, se.name, path);
}

// ------------------------------------------------------------------ plotting

#define IMG_W 1800
#define IMG_H 920
#define BG ((Color){ 20, 20, 28, 255 })
#define PANEL_BG ((Color){ 27, 27, 37, 255 })
#define GRID ((Color){ 48, 48, 60, 255 }) // image drawing doesn't blend, so colours are solid
#define AXIS_TEXT ((Color){ 170, 170, 180, 255 })

static const Color PALETTE[MAX_SERIES] = {
    { 102, 191, 255, 255 }, // sky blue
    { 200, 122, 255, 255 }, // violet
    { 255, 161, 0, 255 },   // orange
    { 0, 228, 48, 255 },    // lime
    { 255, 109, 194, 255 }, // pink
    { 253, 249, 0, 255 },   // yellow
    { 230, 41, 55, 255 },   // red
    { 220, 220, 220, 255 }, // light grey
};

typedef enum
{
    M_ARRIVED,
    M_FIRST,
    M_AVGTIME,
    M_POLAR,
    M_FOLLOW,
    M_SCORE,
    M_BEST,
    METRIC_COUNT
} Metric;

static const char *METRIC_TITLE[METRIC_COUNT] = {
    "Reached B (out of %d)", "First to reach B (s, lower = better)", "Average arrival time (s, lower = better)",
    "Flying the same direction (%)", "Following someone (%, lower = better)", "Average score", "Best time: fastest 10%% average (s)",
};

static const float *metric_data(const Series *s, Metric m)
{
    switch (m)
    {
    case M_ARRIVED: return s->arrived;
    case M_FIRST: return s->first;
    case M_AVGTIME: return s->avgTime;
    case M_POLAR: return s->polar;
    case M_BEST: return s->top;
    case M_FOLLOW: return s->follow;
    default: return s->score;
    }
}

static int is_time(Metric m) { return m == M_FIRST || m == M_AVGTIME || m == M_BEST; }
static int valid(Metric m, float v) { return !is_time(m) || v >= 0; }

// Moving average over valid values; -1 where there is nothing to average.
static void smooth(const float *in, int n, Metric m, int window, float *out)
{
    for (int i = 0; i < n; i++)
    {
        float sum = 0;
        int c = 0;
        for (int k = i - window + 1; k <= i; k++)
            if (k >= 0 && valid(m, in[k])) { sum += in[k]; c++; }
        out[i] = c ? sum / c : -1;
    }
}

static float nice_step(float range)
{
    float raw = range / 5, mag = powf(10, floorf(log10f(raw)));
    float n = raw / mag;
    return (n < 1.5f ? 1 : n < 3.5f ? 2 : n < 7.5f ? 5 : 10) * mag;
}

static void draw_panel(Image *img, Rectangle r, Metric m, const Series *series, int n, int maxCount)
{
    static float sm[HISTORY_LEN];

    // y range
    float lo = 0, hi = 1;
    if (m == M_ARRIVED) hi = SWARM_SIZE;
    else if (m == M_POLAR || m == M_FOLLOW) hi = 100;
    else
    {
        int any = 0;
        for (int s = 0; s < n; s++)
        {
            const float *d = metric_data(&series[s], m);
            for (int i = 0; i < series[s].count; i++)
                if (valid(m, d[i]))
                {
                    if (!any) { lo = hi = d[i]; any = 1; }
                    if (d[i] < lo) lo = d[i];
                    if (d[i] > hi) hi = d[i];
                }
        }
        if (m == M_BEST)
            for (int s = 0; s < n; s++)
                if (series[s].fastest > 0 && series[s].fastest < lo) lo = series[s].fastest;
        if (is_time(m) || lo > 0) lo = 0;
        if (hi - lo < 1e-3f) hi = lo + 1;
        hi += (hi - lo) * 0.05f;
    }

    ImageDrawRectangleRec(img, r, PANEL_BG);
    ImageDrawText(img, TextFormat(METRIC_TITLE[m], SWARM_SIZE), (int)r.x, (int)r.y - 24, 18, RAYWHITE);

    // grid + y labels
    float step = nice_step(hi - lo);
    for (float v = ceilf(lo / step) * step; v <= hi + 1e-4f; v += step)
    {
        int y = (int)(r.y + r.height - (v - lo) / (hi - lo) * r.height);
        ImageDrawLine(img, (int)r.x, y, (int)(r.x + r.width), y, GRID);
        const char *label = step < 1 ? TextFormat("%.2f", v) : TextFormat("%.0f", v);
        ImageDrawText(img, label, (int)r.x - MeasureText(label, 10) - 6, y - 5, 10, AXIS_TEXT);
    }
    // x labels (epochs)
    if (maxCount > 1)
    {
        float xs = nice_step((float)maxCount);
        if (xs < 1) xs = 1;
        for (float e = xs; e <= maxCount; e += xs)
        {
            int x = (int)(r.x + (e - 1) / (maxCount - 1) * r.width);
            ImageDrawLine(img, x, (int)r.y, x, (int)(r.y + r.height), GRID);
            const char *label = TextFormat("%.0f", e);
            ImageDrawText(img, label, x - MeasureText(label, 10) / 2, (int)(r.y + r.height) + 5, 10, AXIS_TEXT);
        }
    }

    // fastest possible: dashed line per series
    if (m == M_BEST)
        for (int s = 0; s < n; s++)
        {
            if (series[s].fastest <= 0) continue;
            int y = (int)(r.y + r.height - (series[s].fastest - lo) / (hi - lo) * r.height);
            for (int x = (int)r.x; x < r.x + r.width; x += 12)
                ImageDrawLine(img, x, y, x + 6 < r.x + r.width ? x + 6 : (int)(r.x + r.width), y, PALETTE[s % MAX_SERIES]);
            if (s == 0) ImageDrawText(img, "~ fastest possible", (int)(r.x + r.width) - 124, y - 14, 12, AXIS_TEXT);
        }

    // lines: faint raw values + thick moving average
    for (int s = 0; s < n; s++)
    {
        const Series *se = &series[s];
        const float *d = metric_data(se, m);
        int window = maxCount / 20 > 1 ? maxCount / 20 : 1;
        if (m == M_BEST)
            for (int i = 0; i < se->count; i++) sm[i] = se->bestTop[i]; // thick line = best so far
        else
            smooth(d, se->count, m, window, sm);
        Color c = PALETTE[s % MAX_SERIES];
        Color faint = { (unsigned char)(c.r * 0.35f + PANEL_BG.r * 0.65f), (unsigned char)(c.g * 0.35f + PANEL_BG.g * 0.65f),
                        (unsigned char)(c.b * 0.35f + PANEL_BG.b * 0.65f), 255 };

        for (int pass = 0; pass < 2; pass++)
        {
            const float *v = pass == 0 ? d : sm;
            for (int i = 1; i < se->count; i++)
            {
                if (!valid(m, v[i - 1]) || !valid(m, v[i])) continue;
                float x0 = maxCount > 1 ? r.x + (float)(i - 1) / (maxCount - 1) * r.width : r.x;
                float x1 = maxCount > 1 ? r.x + (float)i / (maxCount - 1) * r.width : r.x;
                float y0 = r.y + r.height - (v[i - 1] - lo) / (hi - lo) * r.height;
                float y1 = r.y + r.height - (v[i] - lo) / (hi - lo) * r.height;
                if (pass == 0)
                    ImageDrawLineV(img, (Vector2){ x0, y0 }, (Vector2){ x1, y1 }, faint);
                else
                    ImageDrawLineEx(img, (Vector2){ x0, y0 }, (Vector2){ x1, y1 }, 3, c);
            }
        }
    }
}

// Per series: best time (and the epoch it was set), and the average of the last 10 epochs.
static void draw_summary(Image *img, Rectangle r, const Series *series, int n)
{
    ImageDrawRectangleRec(img, r, PANEL_BG);
    ImageDrawText(img, "Summary", (int)r.x, (int)r.y - 24, 18, RAYWHITE);
    int rowH = (int)((r.height - 16) / n);
    if (rowH > 60) rowH = 60;
    for (int s = 0; s < n; s++)
    {
        const Series *se = &series[s];
        int y = (int)r.y + 10 + s * rowH;
        ImageDrawRectangle(img, (int)r.x + 10, y + 3, 12, 10, PALETTE[s % MAX_SERIES]);
        char name[40];
        snprintf(name, sizeof(name), "%s", se->name);
        ImageDrawText(img, name, (int)r.x + 28, y, 14, RAYWHITE);

        float best = se->count ? se->best[se->count - 1] : -1;
        float bestTop = se->count ? se->bestTop[se->count - 1] : -1;
        int bestEpoch = 0;
        for (int i = 0; i < se->count; i++)
            if (se->top[i] >= 0 && se->top[i] == bestTop) { bestEpoch = i + 1; break; }
        int from = se->count > 10 ? se->count - 10 : 0;
        float arr = 0;
        for (int i = from; i < se->count; i++) arr += se->arrived[i];
        arr /= (se->count - from) > 0 ? (se->count - from) : 1;

        const char *line1 = bestTop >= 0 ? TextFormat("best time %.2f s (epoch %d)   last 10: %.0f arrived", bestTop,
                                                      bestEpoch, arr)
                                         : TextFormat("last 10: %.0f arrived", arr);
        const char *line2 = TextFormat("record %s   fastest possible ~%s", best >= 0 ? TextFormat("%.2f s", best) : "-",
                                       se->fastest > 0 ? TextFormat("%.2f s", se->fastest) : "-");
        ImageDrawText(img, line1, (int)r.x + 28, y + 19, 12, AXIS_TEXT);
        ImageDrawText(img, line2, (int)r.x + 28, y + 34, 12, AXIS_TEXT);
    }
}

int results_plot_png(const Series *series, int n, const char *title, const char *path)
{
    if (n < 1) return 0;
    if (n > MAX_SERIES) n = MAX_SERIES;
    if (!IsWindowReady()) return 0; // default font needs a (possibly hidden) window

    Image img = GenImageColor(IMG_W, IMG_H, BG);
    ImageDrawText(&img, title, 30, 20, 26, RAYWHITE);
    ImageDrawText(&img,
                  "x axis: epoch (run).  Thin line = each epoch, thick line = moving average "
                  "(best time: thick = best so far, dashed = fastest possible).",
                  30, 54, 14, AXIS_TEXT);

    // legend
    int lx = 30, ly = 80, maxCount = 0;
    for (int s = 0; s < n; s++)
    {
        if (series[s].count > maxCount) maxCount = series[s].count;
        const char *label = TextFormat("%s  (%d epochs)", series[s].name, series[s].count);
        int w = MeasureText(label, 16);
        if (lx + w + 40 > IMG_W - 30) { lx = 30; ly += 22; }
        ImageDrawRectangle(&img, lx, ly + 3, 14, 10, PALETTE[s % MAX_SERIES]);
        ImageDrawText(&img, label, lx + 20, ly, 16, RAYWHITE);
        lx += w + 50;
    }

    // 4 x 2 panels: 7 graphs + a summary
    const int top = ly + 60, left = 70, gapX = 70, gapY = 70;
    const float pw = (IMG_W - left - 30 - 3 * gapX) / 4.0f;
    const float ph = (IMG_H - top - 40 - gapY) / 2.0f;
    for (int m = 0; m < METRIC_COUNT; m++)
    {
        Rectangle r = { left + (m % 4) * (pw + gapX), top + (m / 4) * (ph + gapY), pw, ph };
        draw_panel(&img, r, (Metric)m, series, n, maxCount);
    }
    draw_summary(&img, (Rectangle){ left + 3 * (pw + gapX), top + ph + gapY, pw, ph }, series, n);

    int ok = ExportImage(img, path);
    UnloadImage(img);
    return ok;
}
