// Headless trainer: runs epochs as fast as possible without showing the swarm,
// prints progress, then saves results/<...>.csv and .png like the game does.
//
//   ./build/train [map 0-3] [epochs] [mode: 0 swarm, 1 standard AI] [overlap: 0/1]

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "../src/map.h"
#include "../src/results.h"
#include "../src/rng.h"
#include "../src/swarm.h"
#include "raylib.h"

static Map map;
static Swarm swarm;

int main(int argc, char **argv)
{
    int mapIndex = argc > 1 ? atoi(argv[1]) : 0;
    int epochs = argc > 2 ? atoi(argv[2]) : 100;
    LearnMode mode = argc > 3 ? (LearnMode)atoi(argv[3]) : MODE_SWARM;
    int overlap = argc > 4 ? atoi(argv[4]) : 0;
    if (epochs > HISTORY_LEN) epochs = HISTORY_LEN;

    rng_seed((unsigned int)time(NULL));
    map_load(&map, mapIndex);
    swarm_init(&swarm, mode, overlap);
    printf("map: %s, %d epochs, %.0f s each, %s%s\n", map.name, epochs, swarm.timeLimit, swarm_mode_name(mode),
           overlap ? ", overlap ON" : "");
    printf("epoch  arrived  first   avg   top10%%  same-dir  following  avg score\n");

    for (int e = 0; e < epochs; e++)
    {
        swarm_start_run(&swarm, &map);
        do swarm_step(&swarm, &map);
        while (!swarm_run_over(&swarm));
        swarm_learn(&swarm, &map);

        if (e == 0) printf("(fastest possible on this map: %.2f s)\n", swarm.fastestPossible);
        printf("%5d  %3d/%d  %5.1fs %5.1fs  %5.2fs   %4.0f%%     %4.1f%%     %5.2f\n", e + 1, swarm.lastArrived,
               SWARM_SIZE, swarm.lastFirstTime, swarm.lastAvgTime, swarm.lastTopTime, swarm.lastPolarization * 100,
               swarm.lastFollowing * 100, swarm.lastAvgScore);
        fflush(stdout);
    }
    if (swarm.bestTimeEver >= 0) printf("best time: %.2f s\n", swarm.bestTimeEver);

    // the graph needs raylib's font, which needs a window: open a hidden one
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(64, 64, "lampyris-train");
    char base[256] = "";
    if (results_save(&swarm, &map, base, sizeof(base)))
        printf("saved %s.csv and %s.png\n", base, base);
    else if (base[0])
        printf("saved %s.csv (no PNG: no display available)\n", base);
    else
        printf("could not save results\n");
    if (IsWindowReady()) CloseWindow();
    return 0;
}
