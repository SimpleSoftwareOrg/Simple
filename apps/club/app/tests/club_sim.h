#ifndef APPS_CLUB_APP_TESTS_CLUB_SIM_H
#define APPS_CLUB_APP_TESTS_CLUB_SIM_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/tests/club_disk.h"
#include "lib/rt/rawfile/tests/walk_kit.h"
#include "lib/sim/hostsim/hostsim.h"

enum { CLUB_SIM_RUN_STEPS = 64, CLUB_SIM_PEOPLE = 120, CLUB_SIM_ROOM = 1864248, CLUB_SIM_RANGE_POINTS = 12 };

typedef enum {
    CLUB_SIM_SOUND = 0,
    CLUB_SIM_STILL_RUNNING,
    CLUB_SIM_UNREADABLE,
    CLUB_SIM_NOT_A_PREFIX,
    CLUB_SIM_EFFECT_UNCOMMITTED,
    CLUB_SIM_NOT_RECOVERED
} club_sim_left;

typedef struct club_sim_range {
    uint64_t first;
    uint64_t last;
} club_sim_range;

extern hostsim club_sim_host;
extern walk_kit_file club_sim_clean;
extern walk_kit_file club_sim_walked;

const root_config *club_sim_root(uint16_t group_steps);
bool club_sim_people(uint32_t count);
uint32_t club_sim_tool(const char *tool, const char *arguments);
bool club_sim_served(core_str_t answer);
bool club_sim_fresh(const root_config *config);
bool club_sim_again(void);
bool club_sim_stopped(void);
bool club_sim_die_at(uint64_t point);
bool club_sim_walk(walk_kit_file *file);
bool club_sim_walk_left(walk_kit_file *file);
uint64_t club_sim_points(void);
uint64_t club_sim_syncs(void);
const char *club_sim_fold_differs(void);
bool club_sim_recovered(void);
bool club_sim_replays_same(void);
uint64_t club_sim_state_bytes(void);
bool club_sim_flip_caught(uint64_t place);
bool club_sim_until(bool restart, uint64_t point);
uint64_t club_sim_clean_points(bool restart);
club_sim_left club_sim_crash_left(uint16_t system, uint16_t effect_kind);
void club_sim_groups(uint32_t bound, walk_kit_groups *groups);
uint64_t club_sim_ranges_cover(const club_sim_range *ranges, uint32_t count, uint64_t points);

#endif
