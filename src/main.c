// Lampyris - a swarm of triangles that learns to get from A to B.
//
// Each triangle can only sense what is inside a 60 degree cone in front of it,
// plus its own compass and the clock. Nobody tells it where B is.
// Two ways of learning (press N): swarm rules + social learning, or a
// "standard AI" (neural network + genetic algorithm).

#include <stdio.h>
#include <string.h>

#include "config.h"
#include "map.h"
#include "raylib.h"
#include "render.h"
#include "results.h"
#include "rng.h"
#include "swarm.h"

static Map map;
static Swarm swarm;
static ViewOptions view;

static void toast(const char *msg)
{
    snprintf(view.toast, sizeof(view.toast), "%s", msg);
    view.toastTimer = 4.0f;
}

static void save_results(const char *prefix)
{
    char base[256];
    if (swarm.historyCount == 0)
        toast("Nothing to save yet: finish at least one epoch");
    else if (results_save(&swarm, &map, base, sizeof(base)))
        toast(TextFormat("%sSaved %s.png and .csv", prefix, base));
    else
        toast("Could not save results");
}

static void restart(LearnMode mode, int overlap, const char *msg)
{
    swarm_init(&swarm, mode, overlap);
    swarm_start_run(&swarm, &map);
    view.paused = 0;
    toast(msg);
}

int main(void)
{
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(WINDOW_W, SCREEN_H, "Lampyris - learning swarm");
    SetTargetFPS(60);
    rng_seed((unsigned int)GetRandomValue(1, 1 << 30));

    static const int speeds[7] = { 1, 2, 4, 8, 16, 32, 0 }; // 0 = as fast as possible
    static const char *speedLabels[7] = { "x1", "x2", "x4", "x8", "x16", "x32", "MAX" };
    static const int epochOptions[] = { 0, 10, 25, 50, 100, 150, 200, 300, 500, 1000 };
    const int epochOptionCount = sizeof(epochOptions) / sizeof(epochOptions[0]);
    int speedIdx = 0, epochIdx = 0, targetDone = 0;

    int mapIndex = 0;
    map_load(&map, mapIndex);
    swarm_init(&swarm, MODE_SWARM, 0);
    swarm_start_run(&swarm, &map);
    view.speedLabel = speedLabels[0];
    toast("Press H for controls");

    while (!WindowShouldClose())
    {
        double frameStart = GetTime();

        // ---- input
        for (int k = 0; k < 7; k++)
            if (IsKeyPressed(KEY_ONE + k)) speedIdx = k;
        view.speedLabel = speedLabels[speedIdx];

        if (IsKeyPressed(KEY_H)) view.showHelp = !view.showHelp;
        if (IsKeyPressed(KEY_C)) view.showCones = !view.showCones;
        if (IsKeyPressed(KEY_P)) view.paused = !view.paused;
        if (IsKeyPressed(KEY_UP) && swarm.timeLimit < MAX_TIME_LIMIT) swarm.timeLimit += 5;
        if (IsKeyPressed(KEY_DOWN) && swarm.timeLimit > MIN_TIME_LIMIT) swarm.timeLimit -= 5;
        if (IsKeyPressed(KEY_S)) save_results("");
        if (IsKeyPressed(KEY_E))
        {
            epochIdx = (epochIdx + 1) % epochOptionCount;
            view.epochTarget = epochOptions[epochIdx];
            targetDone = view.epochTarget && swarm.historyCount >= view.epochTarget;
            toast(view.epochTarget ? TextFormat("Will stop and save after %d epochs", view.epochTarget)
                                   : "No epoch limit");
        }
        if (IsKeyPressed(KEY_R))
        {
            restart(swarm.mode, swarm.allowOverlap, "Learning reset");
            targetDone = 0;
        }
        if (IsKeyPressed(KEY_N))
        {
            LearnMode next = (swarm.mode + 1) % MODE_COUNT;
            restart(next, swarm.allowOverlap,
                    next == MODE_SWARM ? "Swarm learning (restarted)" : "Standard AI (restarted)");
            targetDone = 0;
        }
        if (IsKeyPressed(KEY_O))
        {
            restart(swarm.mode, !swarm.allowOverlap,
                    !swarm.allowOverlap ? "Overlap ON: triangles can pass through each other (restarted)"
                                        : "Overlap OFF: triangles can touch but not overlap (restarted)");
            targetDone = 0;
        }
        if (IsKeyPressed(KEY_M)) // new map: brains are kept, the graph starts again
        {
            mapIndex = (mapIndex + 1) % NUM_MAPS;
            map_load(&map, mapIndex);
            swarm_clear_history(&swarm);
            swarm.bestTimeEver = -1;
            swarm_start_run(&swarm, &map);
            targetDone = 0;
            toast(TextFormat("Map: %s (brains kept, graph restarted)", map.name));
        }
        int endNow = IsKeyPressed(KEY_SPACE);

        // ---- update: fixed steps per frame; at MAX keep stepping until the frame budget is used
        int steps = speeds[speedIdx];
        for (int i = 0; !view.paused && (steps == 0 ? GetTime() - frameStart < 0.013 : i < steps); i++)
        {
            swarm_step(&swarm, &map);
            if (endNow || swarm_run_over(&swarm))
            {
                endNow = 0;
                swarm_learn(&swarm, &map);
                swarm_start_run(&swarm, &map);
                if (view.epochTarget && !targetDone && swarm.historyCount >= view.epochTarget)
                {
                    targetDone = 1;
                    view.paused = 1;
                    save_results(TextFormat("Done %d epochs. ", view.epochTarget));
                    break;
                }
                if (steps != 0) break; // at fixed speeds, show the start of each epoch
            }
        }

        if (view.toastTimer > 0) view.toastTimer -= GetFrameTime();
        render_frame(&map, &swarm, &view);
    }

    CloseWindow();
    return 0;
}
