// Compare saved training results: overlays several CSV files in one PNG graph.
//
//   ./build/compare results/a.csv results/b.csv [...] [-o out.png] [-t "title"]
//
// Up to 8 files. Without -o it writes results/compare_<date>.png

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "../src/results.h"
#include "raylib.h"

static Series series[MAX_SERIES];

int main(int argc, char **argv)
{
    const char *out = NULL, *title = "Comparison";
    int n = 0;

    for (int i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "-o") == 0 && i + 1 < argc)
            out = argv[++i];
        else if (strcmp(argv[i], "-t") == 0 && i + 1 < argc)
            title = argv[++i];
        else if (n >= MAX_SERIES)
            fprintf(stderr, "skipping %s (at most %d files)\n", argv[i], MAX_SERIES);
        else if (results_load_csv(argv[i], &series[n]))
            printf("loaded %-60s %4d epochs  (%s)\n", argv[i], series[n].count, series[n].name), n++;
        else
            fprintf(stderr, "could not read %s\n", argv[i]);
    }
    if (n == 0)
    {
        fprintf(stderr, "usage: %s results/a.csv results/b.csv [...] [-o out.png] [-t title]\n", argv[0]);
        return 1;
    }

    char defaultOut[256];
    if (!out)
    {
        char when[32];
        time_t now = time(NULL);
        strftime(when, sizeof(when), "%Y-%m-%d_%H-%M-%S", localtime(&now));
        mkdir(RESULTS_DIR, 0755);
        snprintf(defaultOut, sizeof(defaultOut), RESULTS_DIR "/compare_%s.png", when);
        out = defaultOut;
    }

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(64, 64, "lampyris-compare");
    int ok = results_plot_png(series, n, title, out);
    if (IsWindowReady()) CloseWindow();

    if (!ok)
    {
        fprintf(stderr, "could not write %s (is a display available?)\n", out);
        return 1;
    }
    printf("saved %s\n", out);
    return 0;
}
