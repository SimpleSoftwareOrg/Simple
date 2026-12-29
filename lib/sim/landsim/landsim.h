#ifndef LIB_SIM_LANDSIM_LANDSIM_H
#define LIB_SIM_LANDSIM_LANDSIM_H

#include "lib/ds/landblame/landblame.h"
#include "lib/ds/landbook/landbook.h"
#include "lib/ds/landrule/landrule.h"
#include "lib/sim/landworld/landscore.h"

enum { LANDSIM_ROWS = 1024, LANDSIM_VOID_S = 600, LANDSIM_LOOK_S = 600, LANDSIM_DOUBTS = 3 };
enum { LANDSIM_JOBS = 32 };

typedef enum { LANDSIM_NO_RECORD = 0, LANDSIM_FACT, LANDSIM_RUN_ASKED, LANDSIM_RUN_ANSWERED } landsim_kind;

typedef struct landsim_record {
    landsim_kind kind;
    uint32_t time_s;
    landbook_run run;
    bool run_is_void;
    bool run_is_on_repairs;
    landline_fact fact;
    uint64_t red_trees[LANDLINE_NAMED_REDS];
} landsim_record;

typedef struct landsim_machine {
    uint32_t doubts;
    uint32_t failures;
    uint32_t pause_s;
    uint32_t rests_until_s;
} landsim_machine;

typedef struct landsim_tries {
    uint64_t digest;
    uint64_t machines;
} landsim_tries;

typedef struct landsim_state {
    landline line;
    landbook_row book[LANDSIM_ROWS];
    landbook_run runs[LANDWORLD_MACHINES];
    bool is_busy[LANDWORLD_MACHINES];
    uint32_t last_jobs[LANDWORLD_MACHINES];
    uint32_t began_s[LANDWORLD_MACHINES];
    uint32_t looked_s[LANDWORLD_CHECKS];
    uint32_t repairs_looked_s[LANDWORLD_CHECKS];
    uint32_t newest;
    landsim_machine machines[LANDWORLD_MACHINES];
    landsim_tries tries[LANDLINE_BUILDS];
} landsim_state;

typedef enum { LANDSIM_BEFORE_THE_RECORD = 0, LANDSIM_BEFORE_THE_ACTION, LANDSIM_AFTER_THE_ACTION } landsim_moment;

typedef struct landsim_stop {
    uint32_t record;
    landsim_moment moment;
    uint32_t lasts_s;
    landsim_state *lost;
} landsim_stop;

typedef struct landsim_post {
    uint32_t late_one_in;
    uint32_t late_s;
    uint32_t repeats;
    uint32_t again_s;
} landsim_post;

typedef struct landsim_job {
    landbook_run run;
    bool is_build;
    uint32_t comes_s;
    uint32_t times;
    landworld_answer answer;
} landsim_job;

typedef struct landsim_setup {
    landblame_answer (*blame)(const landblame_question *question);
    landrule_build (*next_build)(const landline *line, uint32_t now_s);
    landrule_landing (*may_land)(const landline *line);
    landsim_record *log;
    uint32_t capacity;
    uint32_t machine_slots;
    uint32_t ends_s;
    landsim_stop stop;
    landsim_post post;
} landsim_setup;

typedef struct landsim {
    const landsim_setup *setup;
    landworld *world;
    landscore *score;
    uint32_t records;
    uint32_t stops;
    bool stuck;
    bool may_act;
    bool stopped;
    landsim_state state;
    landsim_record next;
    bool is_judged[LANDWORLD_CHECKS];
    uint16_t open[LANDWORLD_ROWS];
    landsim_job jobs[LANDSIM_JOBS];
} landsim;

__attribute__((warn_unused_result)) bool landsim_fold(landsim_state *state, const landsim_record *record);
__attribute__((warn_unused_result)) bool landsim_is_out(const landsim_state *state, uint32_t machines, uint32_t machine);
__attribute__((warn_unused_result)) bool landsim_run(landsim *sim, landworld *world, const landsim_setup *setup, landscore *score);

#endif
