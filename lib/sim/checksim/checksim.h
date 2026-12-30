#ifndef LIB_SIM_CHECKSIM_CHECKSIM_H
#define LIB_SIM_CHECKSIM_CHECKSIM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/checkfigures/checkfigures.h"
#include "lib/ds/checkpick/checkpick.h"
#include "lib/ds/checkrule/checkrule.h"
#include "lib/ds/faultbook/faultbook.h"
#include "lib/sim/simrng/simrng.h"

enum {
    CHECKSIM_CORNERS = 100,
    CHECKSIM_PLACES = 20,
    CHECKSIM_CHECKS = 2000,
    CHECKSIM_KINDS = 3,
    CHECKSIM_DAYS = 365,
    CHECKSIM_EDITS = 400,
    CHECKSIM_EDITS_BEFORE_GOOD = 100,
    CHECKSIM_REPAIR_DAY = 31,
    CHECKSIM_ADD_DAY = 61,
    CHECKSIM_SWITCH_DAY = 91,
    CHECKSIM_LATE_DAY = 200,
    CHECKSIM_MOVES = 2048,
    CHECKSIM_LEAKS = 1024
};

typedef enum {
    CHECKSIM_USELESS = 0,
    CHECKSIM_LATE,
    CHECKSIM_NOISY,
    CHECKSIM_UNSTEADY,
    CHECKSIM_USEFUL,
    CHECKSIM_GUARDED,
    CHECKSIM_WEEKLY,
    CHECKSIM_PLANTED
} checksim_planted;

typedef struct checksim_plan {
    uint64_t seed;
    uint64_t draws;
    checkrule_limits limits;
    bool everything;
} checksim_plan;

typedef struct checksim_check {
    uint64_t version;
    uint64_t waited_ms;
    uint32_t wait_ms;
    uint32_t noise;
    uint32_t share;
    uint32_t runs;
    uint32_t catches;
    uint32_t false_alarms;
    uint32_t unsteady;
    uint32_t left_out;
    uint32_t first_day;
    uint32_t asked_runs;
    uint32_t times_drawn;
    uint32_t times_back;
    uint32_t drawn_day;
    uint32_t back_day;
    checkrule_state state;
    checkrule_group group;
} checksim_check;

typedef struct checksim_kind {
    uint32_t sees;
    uint32_t chance;
    uint32_t hidden;
} checksim_kind;

typedef struct checksim_leak {
    uint32_t corner;
    uint32_t kind;
    uint32_t day;
} checksim_leak;

typedef struct checksim_report {
    uint64_t waited_ms;
    uint64_t left_out_ms;
    uint64_t digest;
    uint32_t edits;
    uint32_t made;
    uint32_t on_edit;
    uint32_t late;
    uint32_t passed_unseen;
    uint32_t in_production;
    uint32_t false_alarms;
    uint32_t to_drawn;
    uint32_t wrong_moves;
    uint32_t back;
    uint32_t sweeps;
    uint32_t closed;
} checksim_report;

typedef struct checksim {
    checksim_plan plan;
    uint32_t day;
    checkrule_stage stage;
    simrng_t world;
    simrng_t draws;
    uint32_t moves[CHECKSIM_MOVES];
    uint32_t leak_count;
    checksim_leak leaks[CHECKSIM_LEAKS];
    checksim_kind kinds[CHECKSIM_CORNERS][CHECKSIM_KINDS];
    checksim_check checks[CHECKSIM_CHECKS];
    checkfigures_row rows[CHECKSIM_CHECKS];
    checkpick_check asked[CHECKSIM_PLACES];
    checkpick_answer answer;
    faultbook book;
    checksim_report report;
} checksim;

__attribute__((warn_unused_result)) uint32_t checksim_index(uint32_t corner, uint32_t place);
void checksim_init(checksim *sim, const checksim_plan *plan);
void checksim_day(checksim *sim);
void checksim_year(checksim *sim, const checksim_plan *plan);

#endif
