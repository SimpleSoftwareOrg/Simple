#ifndef LIB_SIM_FLEETSIM_TESTS_FLEETKIT_H
#define LIB_SIM_FLEETSIM_TESTS_FLEETKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/nodework/catalog/nodebook_book.h"
#include "lib/sim/fleetsim/fleetsim.h"

enum { FLEETKIT_JOBS = 64, FLEETKIT_TRIES = 256, FLEETKIT_CLUSTER = 7, FLEETKIT_WALL_MS = 600000, FLEETKIT_INBOX = 4,
       FLEETKIT_ORDER = 4 };

typedef struct fleetkit_try {
    uint64_t seq;
    uint64_t ordered_ms;
    uint64_t begun_ms;
    uint64_t ended_ms;
    uint32_t begun;
    uint32_t ended;
    uint16_t host;
} fleetkit_try;

typedef struct fleetkit_host {
    uint64_t taken_ms;
    uint64_t longest_silence_ms;
    uint64_t taken_sum;
    uint64_t beat_ms;
    uint32_t taken;
    uint32_t backwards;
    uint32_t orders;
    uint32_t opened;
    uint32_t stopped;
} fleetkit_host;

typedef struct fleetkit_job {
    uint64_t number;
    uint32_t results;
    uint32_t closed;
    int32_t code;
    uint8_t digest;
} fleetkit_job;

typedef struct fleetkit {
    fleetsim fleet;
    boxsim_script scripts[FLEETKIT_JOBS];
    fleetkit_job jobs[FLEETKIT_JOBS];
    fleetkit_try tries[FLEETKIT_TRIES];
    fleetkit_host from[FLEETSIM_HOSTS];
    uint32_t faulted[FLEETSIM_FAULT_KINDS];
    netsim_frame forged;
    uint64_t last_stored;
    uint64_t last_turn_ms;
    uint64_t longest_gap_ms;
    uint64_t die_at_step;
    uint32_t job_count;
    uint32_t try_count;
    uint32_t turns;
    uint32_t late_frames;
    uint32_t sent_to_first;
    uint32_t strangers;
    uint32_t missed;
    uint32_t impossible_acts;
    uint64_t order_at_ms;
    uint32_t order_count;
    fleetsim_what order[FLEETKIT_ORDER];
    bool forges;
    bool exclusive;
} fleetkit;

extern fleetkit fleetkit_world;

__attribute__((warn_unused_result)) bool fleetkit_open(uint64_t seed, uint32_t hosts);
__attribute__((warn_unused_result)) bool fleetkit_open_with(uint32_t hosts, const fleetsim_fault *faults, uint32_t count);
__attribute__((warn_unused_result)) bool fleetkit_ask(uint32_t cpu_ms, uint32_t start_ms);
__attribute__((warn_unused_result)) bool fleetkit_run(uint32_t seconds);
__attribute__((warn_unused_result)) bool fleetkit_restart(uint16_t host);
__attribute__((warn_unused_result)) bool fleetkit_revive(uint16_t host);
void fleetkit_forge_stop(uint16_t node, uint64_t seq);

__attribute__((warn_unused_result)) const nodebook_state *fleetkit_book(void);
__attribute__((warn_unused_result)) uint32_t fleetkit_begun(void);
__attribute__((warn_unused_result)) uint64_t fleetkit_boot_of_box(uint16_t host, uint64_t seq);
__attribute__((warn_unused_result)) bool fleetkit_no_key_began_twice(void);
__attribute__((warn_unused_result)) bool fleetkit_each_job_has_its_result(void);
__attribute__((warn_unused_result)) bool fleetkit_each_job_ended_once(void);
__attribute__((warn_unused_result)) bool fleetkit_is_empty(void);
__attribute__((warn_unused_result)) bool fleetkit_work_is_done(void);
__attribute__((warn_unused_result)) bool fleetkit_folds_same(void);

#endif
