#ifndef APPS_FACTORY_APP_FACTORY_PROGRAMS_H
#define APPS_FACTORY_APP_FACTORY_PROGRAMS_H

#include <stdbool.h>

#include "apps/factory/brief_rows/brief_rows.h"
#include "apps/factory/clone_rows/clone_rows.h"
#include "apps/factory/container/container.h"
#include "apps/factory/discard_rows/discard_rows.h"
#include "apps/factory/disk_rows/disk_rows.h"
#include "apps/factory/harvest_rows/harvest_rows.h"
#include "apps/factory/list_rows/list_rows.h"
#include "apps/factory/publish_rows/publish_rows.h"
#include "apps/factory/pull_rows/pull_rows.h"
#include "apps/factory/said_rows/said_rows.h"
#include "apps/factory/scan_rows/scan_rows.h"
#include "lib/drv/proc/proc.h"
#include "systems/factory_work/run/run_discard/run_discard.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_publish/run_publish.h"
#include "lib/fmt/project_rows/project_rows.h"

enum {
    FACTORY_CONTAINER_PROGRAMS = 2,
    FACTORY_PROGRAM_RUN = 0,
    FACTORY_PROGRAM_KILL = 1,
    FACTORY_PROGRAM_CLONE = 2,
    FACTORY_PROGRAM_BRIEF = FACTORY_PROGRAM_CLONE + CLONE_ROWS_STEPS,
    FACTORY_PROGRAM_ISSUES = FACTORY_PROGRAM_BRIEF + BRIEF_ROWS_COUNT,
    FACTORY_PROGRAM_HARVEST = FACTORY_PROGRAM_ISSUES + 1,
    FACTORY_PROGRAM_HARVEST_AGAIN = FACTORY_PROGRAM_HARVEST + 1,
    FACTORY_PROGRAM_HARVEST_CLEAR = FACTORY_PROGRAM_HARVEST_AGAIN + 1,
    FACTORY_PROGRAM_AGENT_CLEAR = FACTORY_PROGRAM_HARVEST_CLEAR + 1,
    FACTORY_PROGRAM_SCAN = FACTORY_PROGRAM_HARVEST + HARVEST_ROWS_COUNT,
    FACTORY_PROGRAM_SCAN_PUBLISH = FACTORY_PROGRAM_SCAN + 1,
    FACTORY_PROGRAM_SCAN_TEXT = FACTORY_PROGRAM_SCAN_PUBLISH + 1,
    FACTORY_PROGRAM_PUBLISH = FACTORY_PROGRAM_SCAN_TEXT + 1,
    FACTORY_PROGRAM_DISCARD = FACTORY_PROGRAM_PUBLISH + PUBLISH_ROWS_COUNT,
    FACTORY_PROGRAM_PULL = FACTORY_PROGRAM_DISCARD + DISCARD_ROWS_COUNT,
    FACTORY_PROGRAM_SAID = FACTORY_PROGRAM_PULL + 1,
    FACTORY_PROGRAM_DISK = FACTORY_PROGRAM_SAID + 1,
    FACTORY_PROGRAM_SECOND = FACTORY_PROGRAM_DISK + 1,
    FACTORY_PROGRAM_THIRD = FACTORY_PROGRAM_SECOND + 1,
    FACTORY_PROGRAM_FOURTH = FACTORY_PROGRAM_THIRD + 1,
    FACTORY_PROGRAMS = FACTORY_PROGRAM_FOURTH + 1
};

enum {
    FACTORY_PROJECTS_MORE = 4,
    FACTORY_PROGRAMS_MOST = FACTORY_PROGRAMS + FACTORY_PROJECTS_MORE * PROJECT_ROWS_OWN
};

enum { FACTORY_LIVE_RUNS = 4, FACTORY_PROGRAMS_OF_A_RUN = 2, FACTORY_PULL_LOOKS = 1, FACTORY_ISSUE_LOOKS = 1,
       FACTORY_DISK_LOOKS = 1 };

enum {
    FACTORY_STEPS_AT_ONCE = FACTORY_LIVE_RUNS * FACTORY_PROGRAMS_OF_A_RUN + RUN_PUBLISH_SLOTS + RUN_DISCARD_SLOTS +
                            FACTORY_PULL_LOOKS + FACTORY_ISSUE_LOOKS + FACTORY_DISK_LOOKS
};

enum { FACTORY_RUN_LIMIT = RUN_KEEP_ACTIVE_MAX + RUN_KEEP_HELPERS_MAX };

_Static_assert(FACTORY_STEPS_AT_ONCE <= RUN_KEEP_ACTIVE_MAX, "every step the factory can ask for at once finds a place");
_Static_assert(FACTORY_RUN_LIMIT > RUN_KEEP_ACTIVE_MAX, "the driver has a child slot for a stop helper");
_Static_assert(FACTORY_RUN_LIMIT <= PROCD_RUNS_MAX, "the driver can hold every run the factory keeps");
_Static_assert(FACTORY_PROGRAMS_MOST <= PROCD_PROGRAMS_MAX, "the driver holds every row of five projects");

_Static_assert(FACTORY_LIVE_RUNS == RUN_RUNS_MAX, "as many runs as the setting may ask for");
_Static_assert(FACTORY_LIVE_RUNS == RUN_PLACE_LAST && FACTORY_LIVE_RUNS == CONTAINER_LAST_PLACE, "a place for every run");
_Static_assert(FACTORY_PROGRAM_FOURTH - FACTORY_PROGRAM_SECOND + 1 == CONTAINER_BESIDE, "a row for every place but the first");
_Static_assert(CONTAINER_BESIDE == CONTAINER_LAST_PLACE - CONTAINER_FIRST_PLACE, "every place but the first is beside it");

typedef struct factory_project_rows {
    container_list boxes[FACTORY_LIVE_RUNS];
    procd_template box_templates[FACTORY_LIVE_RUNS][PROCD_TEMPLATES_MAX];
    clone_rows_list copy;
    clone_rows_list gate;
    procd_template copy_templates[PROCD_TEMPLATES_MAX];
    procd_template gate_templates[PROCD_TEMPLATES_MAX];
    brief_rows brief;
    list_rows issues;
    harvest_rows harvest;
    publish_rows publish;
    pull_rows pull;
    char names[PROJECT_ROWS_OWN][PROJECT_ROWS_NAME_BYTES];
} factory_project_rows;

typedef struct factory_programs {
    container_list lists[FACTORY_CONTAINER_PROGRAMS];
    clone_rows_list steps[CLONE_ROWS_STEPS];
    brief_rows brief;
    list_rows issues;
    harvest_rows harvest;
    scan_rows scan;
    publish_rows publish;
    discard_rows discard;
    pull_rows pull;
    said_rows said;
    disk_rows disk;
    procd_template templates[FACTORY_PROGRAM_BRIEF][PROCD_TEMPLATES_MAX];
    procd_program rows[FACTORY_PROGRAMS_MOST];
    uint32_t row_count;
    uint32_t reserved;
    procd_template beside_templates[CONTAINER_BESIDE][PROCD_TEMPLATES_MAX];
    container_list beside[CONTAINER_BESIDE];
    factory_project_rows more[FACTORY_PROJECTS_MORE];
} factory_programs;

typedef struct factory_project_spec {
    container_spec container;
    container_spec beside[CONTAINER_BESIDE];
    clone_rows_spec clone;
    brief_rows_spec brief;
    list_rows_spec issues;
    publish_rows_spec publish;
    pull_rows_spec pull;
    uint32_t number;
    uint32_t reserved;
} factory_project_spec;

typedef struct factory_programs_spec {
    container_spec container;
    container_spec beside[CONTAINER_BESIDE];
    clone_rows_spec clone;
    brief_rows_spec brief;
    list_rows_spec issues;
    scan_rows_spec scan;
    publish_rows_spec publish;
    discard_rows_spec discard;
    pull_rows_spec pull;
    said_rows_spec said;
    disk_rows_spec disk;
    const factory_project_spec *more;
    uint32_t more_count;
    uint32_t reserved;
} factory_programs_spec;

__attribute__((warn_unused_result)) bool factory_programs_build(factory_programs *programs, const factory_programs_spec *spec);

#endif
