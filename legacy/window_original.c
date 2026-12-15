#include <math.h>

#include "raylib.h"

#define N 200
#define SIZE 10.0f
#define SPEED 80.0f

typedef struct
{
    Vector2 pos;
    Vector2 dir;
} agent;

int main(void)
{
    // Creating window
    const int W = 1280, H = 720;
    InitWindow(W, H, "triangles");
    SetTargetFPS(60);

    // Creating each agent
    agent agents[N];
    for (int i = 0; i < N; i++)
    {
        float angle = GetRandomValue(0, 359) * DEG2RAD;
        agents[i].pos = (Vector2){ GetRandomValue(0, W), GetRandomValue(0, H) };
        agents[i].dir = (Vector2){ cosf(angle), sinf(angle) };
    }

    while (!WindowShouldClose())
    {
        // Update
        float dt = GetFrameTime();

        for (int i = 0; i < N; i++)
        {
            agent *a = &agents[i];
            a->pos.x += a->dir.x * SPEED * dt;
            a->pos.y += a->dir.y * SPEED * dt;

            if (a->pos.x < 0)
                a->pos.x += W;
            if (a->pos.x > W)
                a->pos.x -= W;
            if (a->pos.y < 0)
                a->pos.y += H;
            if (a->pos.y > H)
                a->pos.y -= H;
        }

        // Drawing
        BeginDrawing();
        ClearBackground((Color){ 20, 20, 28, 255 });

        for (int i = 0; i < N; i++)
        {
            Vector2 p = agents[i].pos;
            Vector2 d = agents[i].dir;
            Vector2 perp = { d.y, -d.x };

            Vector2 tip = { p.x + d.x * SIZE, p.y + d.y * SIZE };
            Vector2 left = { p.x - d.x * SIZE * 0.5f + perp.x * SIZE * 0.5f,
                             p.y - d.y * SIZE * 0.5f + perp.y * SIZE * 0.5f };
            Vector2 right = { p.x - d.x * SIZE * 0.5f - perp.x * SIZE * 0.5f,
                              p.y - d.y * SIZE * 0.5f - perp.y * SIZE * 0.5f };

            DrawTriangle(tip, left, right, SKYBLUE);
        }

        DrawFPS(10, 10);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
