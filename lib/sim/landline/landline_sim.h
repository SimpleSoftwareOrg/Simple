#ifndef LIB_SIM_LANDLINE_LANDLINE_SIM_H
#define LIB_SIM_LANDLINE_LANDLINE_SIM_H

#include "lib/sim/landline/landline_world.h"
#include "lib/sim/landworld/landworld.h"

typedef enum { ORDER_SIM_NO_GAP = 0, ORDER_SIM_NO_HOME, ORDER_SIM_NO_REPOSITORY, ORDER_SIM_NO_PROOF_SETTINGS, ORDER_SIM_GAPS } order_sim_gap;

typedef struct order_sim_faults {
    uint32_t silent_build;
    uint32_t failed_build;
    uint32_t red_hosted;
    uint32_t lost_move;
    uint32_t lost_answer;
    uint32_t other_writer;
    uint32_t not_covered;
    uint32_t sealed_change;
    uint32_t stored;
    uint32_t restart_every;
    uint32_t restart_at;
    uint32_t silent_after;
    uint32_t silent_s;
    uint32_t silent_changes;
    uint32_t silent_later;
    uint32_t missing_changes;
    uint32_t silent_commit;
    uint32_t never_made;
    order_sim_gap gap;
    bool without_hosted;
    bool always_fails;
    bool with_programs;
} order_sim_faults;

typedef struct order_sim_counts {
    uint32_t lists;
    uint32_t builds;
    uint32_t hosted;
    uint32_t moves;
    uint32_t moved;
    uint32_t restarts;
    uint32_t strange;
    uint32_t silent_from_s;
    uint32_t commits;
} order_sim_counts;

enum { ORDER_SIM_PROJECT = 1, ORDER_SIM_STEP_S = 60 };

__attribute__((warn_unused_result)) bool order_sim_open(const landworld_config *config, const order_sim_faults *faults);
__attribute__((warn_unused_result)) bool order_sim_run(uint32_t steps);
__attribute__((warn_unused_result)) bool order_sim_over(void);
void order_sim_change(const order_sim_faults *faults);
__attribute__((warn_unused_result)) bool order_sim_offer(void);
__attribute__((warn_unused_result)) bool order_sim_restart(void);
__attribute__((warn_unused_result)) const order_sim_counts *order_sim_seen(void);
__attribute__((warn_unused_result)) bool order_sim_is_guilty(uint32_t change);
__attribute__((warn_unused_result)) bool order_sim_is_in_main(uint32_t change);
__attribute__((warn_unused_result)) uint32_t order_sim_main_count(void);
__attribute__((warn_unused_result)) uint32_t order_sim_count(uint16_t kind, uint8_t what);
__attribute__((warn_unused_result)) const order_world_record *order_sim_last(uint16_t kind);

#endif
