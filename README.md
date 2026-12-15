# Lampyris: a learning swarm

200 triangles learn how to get from **A** to **B** as quickly as possible.
**They don't know where B is.** They can't see it, even when it's in front of them.
They only know the goals they are scored on:

- **be quick**
- **get as close as possible**
- **don't be one of the slowest**, because the slowest quarter get penalised

Each one senses only what is inside a **60° cone in front of it** (walls and other
triangles), plus its own compass heading and the clock.

![The whole window: arena and sidebar](docs/media/ui.gif)

## See it learn

| Epoch 1: nobody knows anything | After 120 epochs of swarm learning |
|---|---|
| ![Untrained swarm](docs/media/untrained.gif) | ![Trained swarm](docs/media/trained-swarm.gif) |
| They all burst out of A in their own direction. | They head round the wall together, in the same general direction. |

| Zigzag (down, then up) | Standard AI mode (press N) | Overlap mode (press O) |
|---|---|---|
| ![Zigzag](docs/media/zigzag-swarm.gif) | ![Standard AI](docs/media/standard-ai.gif) | ![Overlap](docs/media/overlap.gif) |
| A learned route plan gets them down, through the gap, and back up. | Neural network + genetic algorithm, with the same senses and goals. | Triangles can pass through each other (Gates map). |

Colour shows direction: a swarm flying the same way turns one colour.
Remake the GIFs with `make gifs` (needs `ffmpeg` and a display).

## How they behave (swarm rules)

Each triangle steers using a few simple behaviours. It only reacts to what is inside its 60° cone:

- **Separation:** turn away from triangles that are too close. If one is dead ahead, sidestep instead of tailing it.
  They may **touch** but never overlap, and they shouldn't follow each other nose-to-tail.
- **Alignment:** turn to fly the same way as the neighbours it can see, so the swarm moves in the same general direction.
- **Cohesion:** drift towards neighbours that are further away, so the swarm stays together.
- **Walls:** turn away from walls, and slow down if something is ahead.
- **Route plan:** a heading for each 5 seconds of the run (0–5 s, 5–10 s, ...), steered by compass.
  It starts random. The plan is not told where B is: it is learned by trial, from which routes scored well.
- **Wander:** a little randomness, so they explore.

Nobody tells them where B is. Each triangle has its own strength for every behaviour (11 behaviour settings + 6 route headings), and those strengths are what it learns.

## How it learns (social learning, not copying)

There is no leader and no copying. The swarm learns with **particle swarm optimisation**:

1. **Run 1:** every triangle gets random settings and random starting directions, so they all do their own thing.
   **Everyone starts at exactly the same spot, A**, so nobody gets a head start. Inside the start circle around A
   they may overlap (drawn faded). Once a triangle leaves the circle it is solid for good, and the no-overlap rule applies.
   Set `SAME_START_SPOT 0` in `config.h` to go back to a grid of start spots.
2. Each run lasts **30 seconds** (the default), or less if everyone reaches B.
3. **Score** (the goals):
   - **close:** the share of the real path (around walls) it covered, so 1 means it reached B
   - **quick:** a bonus of up to 3 for reaching B early. It is measured from the time limit (0) to the
     map's fastest possible time (full bonus), so every second saved counts the same, right down to the limit.
   - **slow penalty:** the slowest 25% of the swarm lose 0.5. "Slowest" means arrivals ranked by
     time, with non-arrivers below them, ranked by how close they got.
   - minus up to 0.4 for time spent following another triangle, plus up to 0.15 for flying the same way as neighbours

   Start spots are shuffled every run, so a lucky spot doesn't count. All the weights are in `config.h`.
4. **Adapting:** after the run, each triangle shifts its settings a little towards
   - **its own best run so far**, and
   - **the best-scoring triangle it actually met** (saw in its cone) during this run, as that triangle's settings are now.
     It learns from what works in the swarm today, not from an old record, so everyone doesn't pile onto one route.

   Good ideas spread from neighbour to neighbour through the swarm instead of coming from one leader.
   Old best scores slowly fade, so the swarm keeps adapting.

Press **L** to watch what the swarm has learned. The bars show the average of each setting and how spread out the swarm still is.
Route headings show as a compass dial, with a bar for how much the swarm agrees on that heading.

## Steady improvement

- **Same conditions every run** (`FIXED_CONDITIONS` in `config.h`): every triangle starts in the same spot,
  facing the same direction, with the same random wandering. A score only goes up or down because the
  brain changed, not because of luck, so the learning can trust it.
- **Learning settles down:** in swarm mode the "momentum" of change falls from 0.7 to 0.3 over 150 runs.
  In standard AI mode the mutation size shrinks from 0.4 to 0.1 over 150 runs.

## Standard AI mode (press N)

This switches to the usual way an AI is taught to do this, so you can compare the two:

- each triangle gets a **neural network** brain (22 inputs, 12 hidden, 4 outputs). It has the same senses:
  cone, compass and clock, and never B.
- a **genetic algorithm** learns: after each run the best 10% are kept unchanged. The rest are bred from top
  scorers (each parent is the best of 4 picked at random), with small random mutations.
- same rules (no overlapping), same goals and same score.

Switching mode starts the learning again.

## Rules

- Triangles **can touch but cannot overlap** each other or the walls (this is enforced by the physics),
  except inside the start circle, or when overlap mode is ON.
- **Senses** cover only the 60° cone in front: 7 wall rays and the triangles visible in the cone. B is never sensed.
- "Following" means another triangle is right in front of its nose (within 3 radii and 15°) and heading the same way.
  Those triangles get a red outline.

## Build and run

Needs [raylib](https://www.raylib.com/).

```sh
make            # builds build/lampyris, build/train and build/compare
make run        # opens the window
```

## The window

The arena is on the left. The sidebar on the right shows:

- **status:** learning mode, map, overlap on/off, speed (or PAUSED)
- **epoch:** the current epoch, the target (if set) with a progress bar, and the time left in this epoch
- **this epoch:** live bars for reached B, flying the same direction, and following someone
- **last epoch:** how many arrived, first and average time, best time ever
- **progress per epoch:** a small graph of reached B, same direction, following, and the **best time so far**
  (gold, as a share of the epoch time, so lower is faster). The dashed line is the fastest possible time.
- **learned settings:** the swarm average and spread of each setting, and the route plan
  (one dial per 5 s, where brighter means the swarm agrees more)

Press **H** for the controls.

| Key       | Action                                              |
|-----------|-----------------------------------------------------|
| 1–7       | speed: x1, x2, x4, x8, x16, x32, MAX                |
| P         | pause / resume                                      |
| Space     | end this epoch now                                  |
| E         | epochs to run: no limit, 10, 25, 50 … 1000          |
| S         | save results now (CSV + PNG graph)                  |
| Up / Down | time per epoch ±5 s                                 |
| M         | next map (keeps the brains, restarts the graph)     |
| N         | learning: swarm / standard AI (restarts learning)   |
| O         | overlap on / off (restarts learning)                |
| R         | reset learning                                      |
| C         | show every triangle's vision cone                   |
| H         | help                                                |

## Best time

- **Best time** is the average arrival time of the **fastest 10%** of the swarm (20 triangles) in an epoch.
  Triangles that don't arrive count as the full time limit. This keeps improving as more of the swarm learns
  fast routes, instead of depending on one lucky triangle.
- **Record** is the single fastest arrival ever. It levels off early, because it soon gets close to the physical limit.
- **Fastest possible** (approximate) is the shortest route around the walls at top speed, from the best start spot.
  It is the line both of the others are heading towards.

## Overlap mode (press O)

Normally triangles can touch but never overlap. With overlap ON they can pass straight through
each other; walls are still solid. Everything else stays the same, so you can compare how much the
no-overlap rule slows the swarm down. Saved results are labelled "overlap".

## Epochs, saving and comparing results

1. Press **E** to choose how many epochs to run, and **7** for maximum speed.
2. When the epoch count is reached, the simulation **pauses and saves automatically** (press **S** to save at any time):
   - `results/<date>_<mode>_<map>[_overlap]_<N>ep.csv`: one row per epoch (arrived, first time,
     average time, same direction %, following %, average score, record time, fastest-10% time, best fastest-10% time),
     with the map's fastest possible time in the header
   - `results/<...>.png`: graphs of seven numbers per epoch. The thin line is each epoch and the thick line is a moving average.
     In the **best time** panel, the thick line is the best so far and the dashed line is the fastest possible.
     A **summary** panel lists each result's best time (and the epoch it was set in), record, fastest possible,
     and the average number that reached B over the last 10 epochs.
3. To compare several saved results in one graph:

```sh
./build/compare results/a.csv results/b.csv [-o out.png] [-t "My title"]
make compare FILES="results/a.csv results/b.csv"
```

Each result is drawn in its own colour (up to 8), and the output goes to `results/compare_<date>.png` by default.

To train without the window (faster, and it saves the same CSV + PNG):

```sh
./build/train MAP EPOCHS MODE OVERLAP     # e.g. ./build/train 1 150 0 0
make train MAP=1 EPOCHS=150 MODE=1 OVERLAP=1
```

MAP is 0–3 (One wall, Zigzag, Pillars, Gates), MODE is 0 for swarm or 1 for standard AI, and OVERLAP is 0 or 1.

## Project layout

```
src/
  config.h    all tunable numbers (swarm size, speed, FOV, learning rates...)
  main.c      window, input, main loop
  swarm.c/h     triangles: senses, movement, collisions, scoring
  brain.c/h     swarm behaviours, route plan and their learnable settings
  learning.c/h  social learning (particle swarm optimisation)
  neural.c/h    standard AI mode: neural network + genetic algorithm helpers
  map.c/h     walls, A and B, maps, path-distance field used for scoring
  render.c/h    all drawing: arena, sidebar, help overlay, messages
  results.c/h   saving CSV + PNG graphs, loading CSVs, plotting comparisons
  rng.c/h     random numbers
tools/
  record.c      records one epoch as PNG frames (used to make the GIFs)
  make_gifs.sh  remakes docs/media/*.gif
  train.c     headless trainer (no window), saves results
  compare.c   overlays several saved results in one PNG
legacy/
  window_original.c   the original single-file version
```
