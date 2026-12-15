// Recorder: trains a swarm without showing it, then plays ONE epoch off-screen
// and saves every few steps as a PNG frame (turn them into a GIF with ffmpeg,
// see tools/make_gifs.sh).
//
//   ./build/record MAP EPOCHS MODE OVERLAP SECONDS VIEW OUT_DIR "caption"
//
//   MAP      0-3 (One wall, Zigzag, Pillars, Gates)
//   EPOCHS   epochs to train before recording (0 = untrained)
//   MODE     0 swarm, 1 standard AI
//   OVERLAP  0 / 1
//   SECONDS  how much of the epoch to record (stops early if everyone has arrived)
//   VIEW     0 = arena only, 1 = whole window with the sidebar
//   OUT_DIR  where frame_0000.png ... go (must exist)
//
// Frames are taken every 3 simulation steps = 20 frames per simulated second.

#include <stdio.h>
#include <stdlib.h>

#include "../src/map.h"
#include "../src/render.h"
#include "../src/rng.h"
#include "../src/swarm.h"
#include "raylib.h"

#define STEPS_PER_FRAME 3

static Map map;
static Swarm swarm;

int main(int argc, char **argv)
{
    if (argc < 8)
    {
        fprintf(stderr, "usage: %s MAP EPOCHS MODE OVERLAP SECONDS VIEW OUT_DIR [caption]\n", argv[0]);
        return 1;
    }
    int mapIndex = atoi(argv[1]), epochs = atoi(argv[2]), overlap = atoi(argv[4]), view = atoi(argv[6]);
    LearnMode mode = (LearnMode)atoi(argv[3]);
    float seconds = (float)atof(argv[5]);
    const char *outDir = argv[7], *caption = argc > 8 ? argv[8] : "";

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(WINDOW_W, SCREEN_H, "lampyris-record");
    if (!IsWindowReady())
    {
        fprintf(stderr, "no display available\n");
        return 1;
    }

    rng_seed(12345u); // same learning every time, so the GIFs can be remade
    map_load(&map, mapIndex);
    swarm_init(&swarm, mode, overlap);
    for (int e = 0; e < epochs; e++)
    {
        swarm_start_run(&swarm, &map);
        do swarm_step(&swarm, &map);
        while (!swarm_run_over(&swarm));
        swarm_learn(&swarm, &map);
    }
    printf("trained %d epochs: last epoch %d arrived, best time %.2f s\n", epochs, swarm.lastArrived,
           swarm.bestTopTime);

    RenderTexture2D rt = LoadRenderTexture(WINDOW_W, SCREEN_H);
    ViewOptions v = { .speedLabel = "x1" };
    swarm_start_run(&swarm, &map);

    int frame = 0, extra = 20; // keep recording 1 s after everyone has arrived
    for (int step = 0; step < seconds / SIM_DT && extra > 0; step++)
    {
        if (swarm_run_over(&swarm)) extra--;
        else swarm_step(&swarm, &map);
        if (step % STEPS_PER_FRAME) continue;

        BeginTextureMode(rt);
        render_scene(&map, &swarm, &v);
        if (caption[0])
        {
            int w = MeasureText(caption, 28) + 36;
            DrawRectangle(20, 20, w, 50, Fade(BLACK, 0.7f));
            DrawText(caption, 38, 31, 28, RAYWHITE);
        }
        EndTextureMode();

        Image img = LoadImageFromTexture(rt.texture);
        ImageFlipVertical(&img); // render textures are stored upside down
        if (!view) ImageCrop(&img, (Rectangle){ 0, 0, SCREEN_W, SCREEN_H });
        // drop the alpha channel: faded drawing leaves it below 255 in places, which makes
        // ffmpeg write a transparent GIF that clears every frame
        ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
        ExportImage(img, TextFormat("%s/frame_%04d.png", outDir, frame++));
        UnloadImage(img);
    }
    printf("wrote %d frames to %s\n", frame, outDir);

    UnloadRenderTexture(rt);
    CloseWindow();
    return 0;
}
