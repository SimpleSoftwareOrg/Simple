#ifndef LIB_SIM_FLEETSIM_TESTS_FLEETSWEEP_LEDGER_H
#define LIB_SIM_FLEETSIM_TESTS_FLEETSWEEP_LEDGER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/fleetsim/tests/fleetsweep.h"

enum { FLEETSWEEP_ASKS = 200, FLEETSWEEP_TRIES = 1024, FLEETSWEEP_CLUSTER = 7 };

typedef struct fleetsweep_ask {
    uint64_t number;
    uint64_t waits_from_ms;
    uint32_t job;
    uint32_t stored;
    uint32_t results;
    uint32_t dropped;
    bool known;
    bool done;
    bool same_result;
} fleetsweep_ask;

typedef struct fleetsweep_try {
    attemptfile_end end;
    uint64_t seq;
    uint64_t owed_at_ms;
    uint32_t ask;
    uint16_t host;
    bool placed;
    bool held;
    bool denied;
    bool begun;
    bool lives;
    bool unsure;
    bool died;
    bool kept;
    bool stored;
} fleetsweep_try;

typedef struct fleetsweep_world {
    fleetsim fleet;
    const fleetsweep_plan *plan;
    fleetsweep_result *result;
    fleetsweep_ask asks[FLEETSWEEP_ASKS];
    fleetsweep_try tries[FLEETSWEEP_TRIES];
    uint64_t last_stored;
    uint64_t quiet_ms;
    uint32_t ask_count;
    uint32_t try_count;
    fleetsweep_plant plant;
    bool some_unsure;
    bool log_is_cut;
} fleetsweep_world;

void fleetsweep_break(fleetsweep_world *world, fleetsweep_check check, uint64_t number);
__attribute__((warn_unused_result)) const fleetsweep_job *fleetsweep_job_of(const fleetsweep_world *world, uint32_t ask);
__attribute__((warn_unused_result)) fleetsweep_try *fleetsweep_try_of(fleetsweep_world *world, uint64_t seq);
__attribute__((warn_unused_result)) bool fleetsweep_is_result(const attemptfile_end *end);

void fleetsweep_ledger_note(fleetsweep_world *world, const fleetsim_note *note);
void fleetsweep_ledger_settle(fleetsweep_world *world);
__attribute__((warn_unused_result)) ports_kfs_err_t fleetsweep_end_file(fleetsweep_world *world, const fleetsweep_try *row);

__attribute__((warn_unused_result)) bool fleetsweep_log_walk(fleetsweep_world *world, rawfile_visit_fn visit, void *context);
void fleetsweep_log_read(fleetsweep_world *world);
__attribute__((warn_unused_result)) bool fleetsweep_all_done(const fleetsweep_world *world);
void fleetsweep_check_end(fleetsweep_world *world);

__attribute__((warn_unused_result)) const ev_module *fleetsweep_placement(fleetsweep_plant plant);
void fleetsweep_plant_note(fleetsweep_world *world, const fleetsim_note *note);

#endif
