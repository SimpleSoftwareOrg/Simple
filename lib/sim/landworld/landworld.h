#ifndef LIB_SIM_LANDWORLD_LANDWORLD_H
#define LIB_SIM_LANDWORLD_LANDWORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/simrng/simrng.h"

enum { LANDWORLD_PACKAGES = 64, LANDWORLD_CHECKS = 1024, LANDWORLD_CHANGES = 512, LANDWORLD_MACHINES = 8 };
enum { LANDWORLD_STACK = 16, LANDWORLD_REDS = 16, LANDWORLD_KEYS = 16, LANDWORLD_MOVES = 1024 };

typedef struct landworld_config {
    uint64_t seed;
    uint32_t packages;
    uint32_t uses_most;
    uint32_t checks;
    uint32_t check_least_s;
    uint32_t check_most_s;
    uint32_t changes;
    uint32_t changes_an_hour;
    uint32_t machines;
    uint32_t build_fixed_s;
} landworld_config;

typedef struct landworld_check {
    uint16_t package;
    uint16_t run_s;
} landworld_check;

typedef struct landworld_change {
    uint64_t edits;
    uint32_t arrives_s;
} landworld_change;

typedef struct landworld_plan {
    landworld_config config;
    uint64_t uses[LANDWORLD_PACKAGES];
    landworld_check checks[LANDWORLD_CHECKS];
    landworld_change changes[LANDWORLD_CHANGES];
} landworld_plan;

typedef struct landworld_move {
    uint64_t digest;
    uint32_t at_s;
    uint32_t change_count;
} landworld_move;

typedef struct landworld {
    const landworld_plan *plan;
    simrng_t random;
    uint32_t now_s;
    uint32_t main_count;
    uint32_t move_count;
    uint32_t lost_keys;
    uint16_t main[LANDWORLD_CHANGES];
    landworld_move moves[LANDWORLD_MOVES];
    bool in_main[LANDWORLD_CHANGES];
    uint64_t numbers[LANDWORLD_CHANGES];
    uint64_t touched[LANDWORLD_CHANGES];
    uint32_t key_counts[LANDWORLD_CHECKS];
    uint64_t green_keys[LANDWORLD_CHECKS][LANDWORLD_KEYS];
} landworld;

typedef struct landworld_stack {
    uint16_t changes[LANDWORLD_STACK];
    uint32_t count;
} landworld_stack;

typedef struct landworld_order {
    landworld_stack stack;
    uint32_t machine;
    uint32_t slots;
} landworld_order;

typedef struct landworld_answer {
    uint32_t required;
    uint32_t seen;
    uint32_t reds;
    uint32_t time_s;
    uint32_t work_s;
    uint16_t red[LANDWORLD_REDS];
    uint64_t green[LANDWORLD_CHECKS / 64];
    uint64_t keys[LANDWORLD_PACKAGES];
} landworld_answer;

typedef enum { LANDWORLD_OK = 0, LANDWORLD_E_STACK, LANDWORLD_E_ORDER, LANDWORLD_E_FULL } landworld_rc;

bool landworld_invent(landworld_plan *plan, const landworld_config *config);
uint32_t landworld_overlap_permille(const landworld *world);

bool landworld_start(landworld *world, const landworld_plan *plan);
bool landworld_advance(landworld *world, uint32_t now_s);
uint32_t landworld_open(const landworld *world, uint16_t *changes, uint32_t capacity);
bool landworld_is_stack(const landworld *world, const landworld_stack *stack);
landworld_rc landworld_move_main(landworld *world, const landworld_stack *stack, uint64_t digest);

uint64_t landworld_key(const landworld *world, const landworld_stack *stack, uint32_t check);
landworld_rc landworld_build(landworld *world, const landworld_order *order, landworld_answer *answer);
landworld_rc landworld_run(landworld *world, const landworld_order *order, uint32_t check, landworld_answer *answer);
void landworld_keep(landworld *world, const landworld_answer *answer);

#endif
