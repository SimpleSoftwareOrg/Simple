#ifndef LIB_SIM_LANDPLAIN_LANDPLAIN_H
#define LIB_SIM_LANDPLAIN_LANDPLAIN_H

#include "lib/sim/landworld/landscore.h"

enum { LANDPLAIN_BATCH = 8, LANDPLAIN_SLOTS = 1024 };

typedef enum { LANDPLAIN_FAIR = 0, LANDPLAIN_LANDS_ALL, LANDPLAIN_RETURNS_ALL } landplain_judge;

typedef struct landplain_rule {
    uint32_t batch_most;
    uint32_t machine_slots;
    uint32_t ends_s;
    bool repeats_elsewhere;
    landplain_judge judge;
} landplain_rule;

typedef struct landplain {
    landworld *world;
    const landplain_rule *rule;
    landscore *score;
    uint32_t machine;
    uint32_t other;
    uint32_t red_count;
    uint16_t reds[LANDWORLD_REDS];
    uint16_t open[LANDWORLD_ROWS];
    landworld_stack batch;
    landworld_answer answer;
    bool stuck;
} landplain;

__attribute__((warn_unused_result)) bool landplain_run(landplain *now, landworld *world, const landplain_rule *rule, landscore *score);

#endif
