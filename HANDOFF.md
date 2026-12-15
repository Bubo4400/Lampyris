# Lampyris: handoff

_Last updated: 2026-12-15_

## What this is

A C + raylib simulation of 200 triangles that **learn, as a swarm, to get from A to B** as fast as possible.
It started as a single `window.c` of triangles drifting around (kept in `legacy/window_original.c`) and grew
step by step from the owner's requests. `README.md` is the user-facing guide. This file is for whoever picks up the work next.

**Status:** everything builds with no warnings (`gcc -Wall -Wextra`, raylib 6.2, Linux). Both learning modes learn on all
4 maps. Git repository on branch `main`, remote `origin` = `git@github.com:Bubo4400/Lampyris.git`.

## What it looks like right now

These GIFs are recorded from the current code (`make gifs` remakes them; see "Code map" for how).

![The whole window: arena and sidebar](docs/media/ui.gif)

| Epoch 1 (untrained) | One wall, after 120 epochs of swarm learning |
|---|---|
| ![Untrained swarm](docs/media/untrained.gif) | ![Trained swarm](docs/media/trained-swarm.gif) |
| Everyone bursts out of A in their own direction (same start spot, start circle). | The swarm goes round the wall as a group. |

| Zigzag, 150 epochs, swarm | One wall, 120 epochs, standard AI | Gates, 150 epochs, overlap ON |
|---|---|---|
| ![Zigzag](docs/media/zigzag-swarm.gif) | ![Standard AI](docs/media/standard-ai.gif) | ![Overlap](docs/media/overlap.gif) |
| The learned route plan goes down, through the gap, and back up. | More spread out: more following, less of the same direction (see the results). | Triangles pass through each other; walls are still solid. |

Worth noticing when you watch them:

- In the trained GIFs, many triangles **bunch up against the right-hand wall around B** instead of flying straight in.
  They can't sense B, so the learned route brings them close and they find it by bumping around. A route-plan or
  scoring improvement could tighten this. It's a good candidate for the next piece of work.
- Colour = heading. A trained swarm turning mostly one colour is the "same general direction" requirement working.

## The owner's requirements (in the order they were asked for)

These describe what the project must keep doing. Don't undo them without asking.

1. Triangles learn A → B **as a swarm**. Each epoch defaults to **30 s**, and the goal is to be as quick as possible.
2. **Senses:** only a **60° cone in front** (walls, other triangles), plus the triangle's own compass heading and the clock.
3. **They do not know where B is.** B is never sensed, not even when it's in view. They only know the goals they are scored on:
   **be quick, get as close as possible, and the slow ones are penalised.**
4. **No overlapping:** triangles may touch but not overlap, and they **should not follow each other**
   (no nose-to-tail lines). They should fly in the **same general direction**.
5. **Swarm mode must not copy a leader's brain.** It learns by adapting to the swarm (social learning).
   An earlier "everyone copies the leader + mutation" version was explicitly rejected.
6. A **"standard AI" mode** (neural network + genetic algorithm), so the two approaches can be compared (key **N**).
7. **Steady improvement**, with less run-to-run randomness.
8. **Overlap mode** (key **O**): triangles may pass through each other.
9. **Set a number of epochs**, then **auto-save graphs** (CSV + PNG) and **compare** saved runs.
10. **Best time** on the graphs, and it should **improve steadily** instead of flattening out.
11. **Everyone starts at exactly the same spot (A).**
12. A **clean, organised UI** (they found the first version cluttered).

How the owner likes to work: they want things done without lots of questions, and in plain language. They read
results as "does it improve steadily", so when you report back, give numbers over epochs.

## Build, run, test

```sh
make                 # build/lampyris (game), build/train (no window), build/compare
make run
./build/train MAP EPOCHS MODE OVERLAP   # MAP 0-3, MODE 0 swarm / 1 standard AI, OVERLAP 0/1
./build/compare results/a.csv results/b.csv -o out.png -t "title"
```

- **How changes are checked:** there are no unit tests. Learning changes are checked by running
  `build/train` on **all 4 maps × both modes for ~150 epochs in parallel** (8 jobs, about 5–10 minutes),
  then averaging each block of 25 epochs. The train table columns are
  `epoch arrived first avg top10% same-dir following score`.
  A typical summary one-liner:
  `awk '$1+0>0 && NF>=8 {t=$5; sub("s","",t); a[int(($1-1)/25)]+=t; n[int(($1-1)/25)]++} END{for(i=0;i<6;i++) printf " %.2f", a[i]/n[i]}'`
- **`build/train` and `build/compare` write into `results/`.** Delete test output afterwards, because the owner
  uses that folder for their own runs. It's git-ignored.
- **Screenshots of the game:** compile a copy of `main.c` that calls `TakeScreenshot()` after N frames,
  linked against the `build/*.o` files (except `main.o`).

## Code map (`src/`)

| File | What it does |
|---|---|
| `config.h` | **Every tunable number**: swarm size, speeds, cone, scoring weights, learning rates, the start spot, seeds |
| `main.c` | Window, keyboard input, epoch loop, epoch target + auto-save, MAX speed (steps until 13 ms of the frame is used) |
| `swarm.c/h` | Core sim: `perceive()` (cone senses), `swarm_step()` (move + collisions), scoring, per-epoch stats/history, dispatches to the learning mode |
| `brain.c/h` | **Swarm-mode brain:** steering behaviours (separation, alignment, cohesion, wall avoid, wander, brake) + a learned **route plan** (one compass heading per 5 s). Genes are stored 0..1 and mapped to real ranges in `GENES[]` |
| `learning.c/h` | **Swarm-mode learning:** particle swarm optimisation (PSO). Each triangle moves towards its own best and towards the **best-scoring triangle it met this epoch (that triangle's current genes)** |
| `neural.c/h` | **Standard AI mode:** a 22→12→4 tanh network (turn, throttle, 2 memory values) + GA helpers. The GA itself is `learn_genetic()` in `swarm.c` (10% elite, tournament of 4, crossover, shrinking mutation) |
| `map.c/h` | 4 maps (One wall, Zigzag, Pillars, Gates), ray casts, wall push-out, a **flow field** (path distance to B, used **only** for scoring) and `map_shortest_route()` (visibility graph, for the "fastest possible" time) |
| `render.c/h` | Arena + right-hand **sidebar** (status chips, epoch, live bars, last epoch, mini graph, learned settings/route dials), help overlay (H), short pop-up messages |
| `results.c/h` | CSV write/read, PNG graphs (4×2 grid: 7 metrics + a summary), shared by the game, `train` and `compare` |
| `rng.c/h` | xorshift. A **global** stream for learning, and **`Rng` streams** for the simulation (reseeded each epoch) |

`tools/train.c` runs epochs with no window. `tools/compare.c` overlays up to 8 CSVs in one PNG.
`tools/record.c` trains a swarm and then records one epoch off-screen as PNG frames. `tools/make_gifs.sh` (`make gifs`)
uses it plus `ffmpeg` to remake the README GIFs in `docs/media/` (6 GIFs, about 16 MB in all, about 10 minutes to remake).
Learning in the recorder is seeded (12345), so the GIFs come out the same every time. Two gotchas:
the frames must have **no alpha channel**, or ffmpeg writes a transparent GIF that clears every frame
(hence `ImageFormat(..., R8G8B8)` and `format=rgb24`). And render textures are upside down (`ImageFlipVertical`).

## Key design decisions and why

- **Fixed conditions** (`FIXED_CONDITIONS 1`): the sim RNG is reseeded with `CONDITIONS_SEED` every epoch, so start
  headings and wandering are identical each time. A score only changes when a brain changes. This was the biggest
  single fix for the swarm "not improving steadily".
- **Same start spot** (`SAME_START_SPOT 1`): everyone spawns exactly on A. Collisions (and the "following" check) only apply
  between triangles that have both **left the start circle** (`START_ZONE_RADIUS`). Inside the circle, overlap is allowed.
- **Scoring** (`score()` in `swarm.c`): closeness along the real path (flow field) + up to `SCORE_QUICK`=3 for speed,
  **normalised between the time limit and the map's fastest possible time** (so time saved near the limit still counts)
  − `SLOW_PENALTY` for the slowest 25% − `FOLLOW_PENALTY` × fraction of time spent following + `ALIGN_BONUS` × alignment.
- **"Best time" = average of the fastest 10%** (non-arrivals count as the time limit). The single fastest arrival ("record")
  plateaus quickly near the physical limit, so it isn't a useful measure of progress. The "fastest possible" time is approximate:
  agents sometimes beat it slightly, because collision pushes can add a little speed and the route model ignores rounded corners.
- **Swarm learning learns from the current genes of the best neighbour met this epoch**, not from stored personal bests.
  Learning from stored records made everyone converge on one stale route and jam the gaps. Arrivals collapsed (Zigzag went to 0).
- **A route plan with a compass** exists because, with no knowledge of B, purely reactive steering can't produce a direction.
  The plan is learned by trial; nothing tells it where B is.
- **PNG drawing:** raylib's `ImageDraw*` functions **don't blend alpha**. They write it straight in, so all graph colours
  are pre-blended solid colours. `ImageDrawText` needs the default font, which needs a window, so `train`/`compare`
  open a **hidden** window (`FLAG_WINDOW_HIDDEN`). With no display, `train` still writes the CSV but no PNG.
- `TextFormat()` returns rotating static buffers, so nesting a few calls is fine, but don't keep its results for long.

## Tried and rejected (don't repeat these)

- Copy the leader + mutate (rejected by the owner).
- PSO restarting from its personal best after a worse epoch: One wall improved, but Zigzag got stuck at about 14 arrivals.
- Faster forgetting of best scores (`LEARN_FORGET` 0.95): worse everywhere, and Zigzag collapsed.
- A small "be quick" bonus (max 1, divided by the time limit): best times stalled 2–3 s above the limit.

## Latest results (same start spot, 150 epochs, averages of 25-epoch blocks, first → last)

| Map (fastest possible) | Swarm: best time / arrived / following | Standard AI: best time / arrived / following |
|---|---|---|
| One wall (7.25 s) | 13.6 → 8.0 s / 76 → 155 / ~5–7% | 24.2 → 8.6 s / 8 → 167 / 8 → 23% |
| Zigzag (7.63 s) | 16.2 → 10.6 s / 41 → 107 / 8 → 13% | 27.5 → 10.8 s / 6 → 136 / 7 → 23% |
| Pillars (6.75 s) | 10.4 → 7.2, ending at 8.4 s / **51 → 39** / 8 → 14% | 18.6 → 7.1 s / 21 → 142 / 5 → 28% |
| Gates (7.44 s) | 16.9 → 9.3 s / 31 → 66 / 10 → 13% | 26.4 → 10.4 s / 10 → 150 / 6 → 34% |

Results vary between training sessions (learning randomness is seeded from the clock), so compare trends, not single numbers.

### With overlap ON (key O / `./build/train MAP 150 MODE 1`)

Same settings (same start spot, 150 epochs, averages of 25-epoch blocks, first → last). Triangles can pass through each other;
walls are still solid.

| Map (fastest possible) | Swarm: best time / arrived / following / same direction | Standard AI: best time / arrived / following / same direction |
|---|---|---|
| One wall (7.25 s) | 10.3 → 8.1 s / 61 → 86 / 10 → 25% / 56 → 84% | 21.6 → 8.8 s / 16 → 101 / 11 → 20% / 26 → 48% |
| Zigzag (7.63 s) | 15.8 → 10.9 s / 50 → 60 / 9 → 12% / 43 → 48% | 24.7 → 10.2 s / 16 → 138 / 11 → 43% / 25 → 52% |
| Pillars (6.75 s) | 11.5 → 7.6 s / 48 → 42 / 7 → 18% / 50 → 65% | 19.2 → 6.8 s / 21 → 128 / 10 → 32% / 30 → 38% |
| Gates (7.44 s) | 14.5 → 8.9 s / 68 → 119 / 9 → 12% / 43 → 54% | 25.8 → 9.9 s / 10 → 129 / 10 → 35% / 28 → 64% |

**Overlap vs no overlap (last 25 epochs, best time / arrived):**

| Map | Swarm, no overlap | Swarm, overlap | Standard AI, no overlap | Standard AI, overlap |
|---|---|---|---|---|
| One wall | 8.0 s / 155 | 8.1 s / **86** | 8.6 s / 167 | 8.8 s / **101** |
| Zigzag | 10.6 s / 107 | 10.9 s / **60** | 10.8 s / 136 | 10.2 s / 138 |
| Pillars | 8.4 s / 39 | 7.6 s / 42 | 7.1 s / 142 | 6.8 s / 128 |
| Gates | 9.3 s / 66 | 8.9 s / **119** | 10.4 s / 150 | 9.9 s / 129 |

What it shows (one training session per setting, so treat it as a first look):

- **Best times barely change** (within about ±0.8 s). Being able to pass through each other doesn't make the fastest triangles faster.
  Their speed is limited by the route, not by traffic.
- **Fewer triangles reach B in most cases**, especially One wall (155 → 86 swarm, 167 → 101 AI) and Zigzag swarm (107 → 60).
  Gates swarm is the exception (66 → 119).
- **Following goes up** (swarm up to 25%, AI up to 43%). When triangles can stack on the same route, the "following" check
  fires more and they lose score for it. That penalty probably explains the drop in arrivals:
  the scoring still punishes following even though, with overlap ON, it costs nothing physically.
- **Same direction goes up** for swarm on One wall (84%) and Pillars (65%). The swarm flies more as one group when it doesn't have to spread out.
- Possible follow-up: turn the following penalty off (or down) in overlap mode, and re-test.

## Known issues / good next steps

1. **Standard AI ignores the swarm rules.** Following climbs to 23–34%, and same-direction is around 40–50%. Options: give its
   score a bigger following penalty, or add separation/alignment inputs. Check with the owner first: they may *want*
   this contrast, since it's the comparison mode.
2. **Swarm mode on Pillars:** arrivals slowly drop over time (51 → 39) while its fastest 10% stays near the limit.
   The scoring now rewards speed strongly, and the slow-penalty may push the swarm towards "a few fast" rather than "many arrive".
   Try lowering `SCORE_QUICK` slightly, or rewarding arrivals more.
3. **Gates** is the hardest map for swarm mode (about 66 arrivals).
4. **Changing the time limit (Up/Down) during training** changes the scoring scale mid-history. Consider restarting the
   history, as switching map does.
5. **Map switching (M)** keeps the brains but restarts the graph. The route plan doesn't transfer well between maps.
6. **Overlap mode still applies the following penalty**, which seems to lower arrivals (see the overlap results above).
   Decide with the owner whether "following" should still count when overlap is ON.
7. **Bunching at B:** trained triangles often pile up against the right-hand wall near B before finding it
   (visible in the GIFs above).
8. Performance: the sim is O(N²) per step (sensing + collisions). Fine for 200; a spatial grid would be needed for bigger swarms.
