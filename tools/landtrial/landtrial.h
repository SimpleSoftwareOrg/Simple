#ifndef TOOLS_LANDTRIAL_LANDTRIAL_H
#define TOOLS_LANDTRIAL_LANDTRIAL_H

#include "lib/base/core/buf.h"
#include "lib/sim/landplain/landplain.h"
#include "lib/sim/landsim/landsim.h"

enum { LANDTRIAL_RECORDS = 32768, LANDTRIAL_TEXT = 32768, LANDTRIAL_SEEDS = 8, LANDTRIAL_CASES = 7 };
enum { LANDTRIAL_SIMPLE_RULES = 4, LANDTRIAL_ORDER = LANDTRIAL_SIMPLE_RULES, LANDTRIAL_RULES };

typedef enum {
    LANDTRIAL_CHANGES = 0, LANDTRIAL_LANDED, LANDTRIAL_WORLDS_WITHOUT_LANDING, LANDTRIAL_WRONG_BLAME, LANDTRIAL_WRONG_BLAME_WORST,
    LANDTRIAL_WRONGLY_LANDED, LANDTRIAL_WRONGLY_LANDED_WORST, LANDTRIAL_LANDED_UNSTEADY, LANDTRIAL_MEDIAN_S, LANDTRIAL_90TH_S,
    LANDTRIAL_LONGEST_S, LANDTRIAL_SENT_BACK, LANDTRIAL_LEFT_OVER, LANDTRIAL_BUILD_WORK_S, LANDTRIAL_BUILDS, LANDTRIAL_RUNS,
    LANDTRIAL_UNTOUCHED_S, LANDTRIAL_GUILTY_PERMILLE, LANDTRIAL_OVERLAP_PERMILLE, LANDTRIAL_MEASURES
} landtrial_measure;

enum { LANDTRIAL_FAILS_LANDED = 1, LANDTRIAL_FAILS_BLAME = 2, LANDTRIAL_FAILS_WAIT = 4, LANDTRIAL_FAILS_WORK = 8, LANDTRIAL_FAILS_END = 16 };

typedef struct landtrial_case {
    const char *name;
    uint32_t changes;
    uint32_t changes_an_hour;
    uint32_t checks;
    uint32_t check_most_s;
    uint32_t build_fixed_s;
    uint32_t breaks_permille;
    uint32_t breaks_with_permille;
    uint32_t main_breaks;
    uint32_t sick_one_in;
    uint32_t unsteady_reds;
    uint32_t unsteady_runs;
    uint32_t ends_hours;
    bool is_only_shown;
} landtrial_case;

typedef struct landtrial_request {
    const landtrial_case *cases;
    uint32_t case_count;
    uint32_t seeds;
    uint64_t first_seed;
    landblame_answer (*blame)(const landblame_question *question);
} landtrial_request;

typedef struct landtrial_sum {
    uint64_t all[LANDTRIAL_MEASURES];
} landtrial_sum;

typedef struct landtrial_room {
    landworld_config config;
    landplain_rule rule;
    landsim_setup setup;
    landworld_plan plan;
    landworld world;
    landworld replay;
    landscore score;
    landplain plain;
    landsim sim;
    landsim_record log[LANDTRIAL_RECORDS];
    landtrial_sum rules[LANDTRIAL_RULES];
    uint32_t failures[LANDTRIAL_CASES];
} landtrial_room;

extern const landtrial_case landtrial_cases[LANDTRIAL_CASES];

void landtrial_world(landworld_config *world, const landtrial_case *tried, uint64_t seed);
bool landtrial_run_case(landtrial_room *room, const landtrial_request *request, const landtrial_case *tried);
void landtrial_add(landtrial_sum *sum, landtrial_room *room);
uint64_t landtrial_untouched_s(landworld *replay, const landworld *world, const landscore *score);
uint32_t landtrial_best_simple(const landtrial_sum *rules);
uint32_t landtrial_failures(const landtrial_sum *order, const landtrial_sum *simple);
uint32_t landtrial_put_case(core_buf_t *text, const landtrial_case *tried, const landtrial_sum *rules, uint32_t seeds);
bool landtrial_write(landtrial_room *room, const landtrial_request *request, core_buf_t *text);

#endif
