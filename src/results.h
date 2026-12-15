// Saving training results (CSV + PNG graph) and comparing several of them.
#ifndef RESULTS_H
#define RESULTS_H

#include "config.h"
#include "map.h"
#include "swarm.h"

#define RESULTS_DIR "results"
#define MAX_SERIES 8

// One training session's per-epoch numbers.
typedef struct
{
    char name[128]; // label in the legend, e.g. "Swarm - Zigzag"
    int count;
    float arrived[HISTORY_LEN]; // how many reached B (count)
    float first[HISTORY_LEN];   // first arrival (s), -1 if none
    float avgTime[HISTORY_LEN]; // average arrival time (s), -1 if none
    float polar[HISTORY_LEN];   // flying the same direction (%)
    float follow[HISTORY_LEN];  // following someone (%)
    float score[HISTORY_LEN];   // average score
    float best[HISTORY_LEN];    // record: fastest single arrival so far (s), -1 if none yet
    float top[HISTORY_LEN];     // fastest 10% average time (s), -1 if unknown (old CSV)
    float bestTop[HISTORY_LEN]; // best fastest-10% time so far (s)
    float fastest;              // theoretical fastest possible (s), -1 if unknown
} Series;

void series_from_swarm(Series *out, const Swarm *s, const Map *m);
void series_compute_best(Series *s); // fills best[] and bestTop[] from first[] and top[]

// Writes results/<date>_<mode>_<map>_<N>ep.csv and .png.
// Returns 1 on success and puts the path (without extension) in outBase.
int results_save(const Swarm *s, const Map *m, char *outBase, int outSize);

int results_load_csv(const char *path, Series *out);

// Draws the graphs of 1..MAX_SERIES series into a PNG. Needs raylib's default
// font, so a window (it may be hidden) must be open.
int results_plot_png(const Series *series, int n, const char *title, const char *path);

#endif
