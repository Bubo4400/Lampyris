// All tunable settings in one place.
#ifndef CONFIG_H
#define CONFIG_H

// ---- window: arena on the left, sidebar on the right
#define SCREEN_W 1280 // arena width (the map)
#define SCREEN_H 720
#define SIDEBAR_W 320
#define WINDOW_W (SCREEN_W + SIDEBAR_W)

// ---- swarm
#define SWARM_SIZE 200

// ---- triangle body
#define AGENT_SIZE 7.0f      // tip distance from centre
#define AGENT_RADIUS 7.0f    // collision radius (>= AGENT_SIZE so triangles never overlap)
#define MAX_SPEED 150.0f     // px / s
#define MAX_TURN 4.0f        // rad / s

// ---- senses (only a 60 degree cone in front)
#define FOV_DEG 60.0f
#define NUM_RAYS 7           // sensor rays spread across the cone
#define WALL_RANGE 160.0f
#define AGENT_RANGE 110.0f

// ---- time
#define SIM_DT (1.0f / 60.0f) // fixed physics step: results don't depend on frame rate
#define DEFAULT_TIME_LIMIT 30.0f
#define MIN_TIME_LIMIT 5.0f
#define MAX_TIME_LIMIT 120.0f

// ---- swarm rules
#define MAX_NEIGHBOURS 16          // how many visible triangles each one reacts to
#define FOLLOW_DIST (AGENT_RADIUS * 3) // "following" = this close, straight ahead,
#define FOLLOW_ANGLE_DEG 15.0f         //   within this angle of the nose,
#define FOLLOW_HEADING_DEG 30.0f       //   and pointing the same way
#define START_SPREAD_DEG 360.0f    // random starting directions: they begin doing their own thing
#define SAME_START_SPOT 1          // 1 = everyone starts exactly at A; 0 = a grid of spots around A
#define START_ZONE_RADIUS 22.0f    // inside this circle around A they may overlap (they all start there);
                                   // once a triangle leaves it, it is solid for good

// ---- route plan
// Triangles do NOT know where B is. Each one has a learned route plan: a
// heading for each ROUTE_SEGMENT seconds of the run, steered by compass.
#define ROUTE_STEPS 6
#define ROUTE_SEGMENT 5.0f

// ---- scoring: the goals they are judged on (they never see B itself)
#define SCORE_CLOSE 1.0f     // get as close as possible (1 = reached B)
#define SCORE_QUICK 3.0f     // be quick: bonus for reaching B early, measured between the time
                             // limit (0) and the fastest possible time (full bonus)
#define SLOW_FRACTION 0.25f  // the slowest quarter of the swarm...
#define SLOW_PENALTY 0.5f    // ...lose this much
#define FOLLOW_PENALTY 0.4f  // score lost for spending a whole run following someone
#define ALIGN_BONUS 0.15f    // score gained for flying the same way as visible neighbours

// ---- social learning (particle swarm optimisation)
// Between runs each triangle moves its settings towards
//   - its own best run so far, and
//   - the best-scoring triangle it met (saw) during this run, as it is now.
// Nobody copies anyone; they drift towards what works around them.
#define LEARN_INERTIA_START 0.7f // how much of last change carries on (early runs)...
#define LEARN_INERTIA_END 0.3f   // ...falling to this, so the swarm settles down
#define LEARN_INERTIA_RUNS 150   // over this many runs
#define LEARN_SELF 1.2f          // pull towards own best
#define LEARN_SOCIAL 1.6f        // pull towards best neighbour met
#define LEARN_MAX_STEP 0.06f     // biggest change per run (settings are scaled 0..1)
#define LEARN_FORGET 0.99f       // old best scores fade slowly, as the rest of the swarm changes

// ---- steadiness
// 1 = every run starts the same way (same spots, same starting directions,
// same wandering), so a score only changes when the brain changes, not by luck.
#define FIXED_CONDITIONS 1
#define CONDITIONS_SEED 2026u

// ---- "standard AI" mode: neural network + genetic algorithm
#define GA_ELITE_PCT 10        // best 10% kept unchanged
#define GA_TOURNAMENT 4        // parents picked as the best of 4 random triangles
#define GA_MUTATION_RATE 0.08f // chance each weight changes
#define GA_MUTATION_START 0.4f // size of changes early on...
#define GA_MUTATION_END 0.1f   // ...shrinking to this
#define GA_MUTATION_RUNS 150

// ---- map
#define MAX_WALLS 32
#define FLOW_CELL 10
#define FLOW_W (SCREEN_W / FLOW_CELL)
#define FLOW_H (SCREEN_H / FLOW_CELL)
#define GOAL_RADIUS 28.0f

#define HISTORY_LEN 2000
#define TOP_FRACTION 0.1f // "best time" = average of the fastest 10% (non-arrivals count as the time limit)

#endif
