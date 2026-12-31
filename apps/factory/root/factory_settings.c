#include "apps/factory/root/factory_settings.h"

#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/projects/projects_setting.h"
#include "apps/factory/root/factory_procs.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/mod/project/catalog/project_book.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_disk/run_disk.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

static const char factory_runs_setting[] = "FACTORY_RUNS_AT_ONCE";
static const char factory_runs_refused[] = "FACTORY_RUNS_AT_ONCE must be 1, 2, 3 or 4";
static const char factory_disk_unset_refused[] = "factory disk watch state was not checked before start";
static const char runs_digits[] = "01234";
enum { FIRST_PROJECT = 0, SECOND_PROJECT, THIRD_PROJECT, FOURTH_PROJECT, FIFTH_PROJECT, PROJECT_PLACES };

_Static_assert(PROJECTS_MOST == PROJECT_PLACES, "a setting for every project");
_Static_assert(sizeof runs_digits == RUN_RUNS_MAX + 2, "a digit for every number of runs");

static uint32_t runs_given(core_str_t value) {
    if (value.len == 0u) return RUN_RUNS_DEFAULT;
    if (value.len != 1u) return 0;
    for (uint32_t runs = RUN_RUNS_DEFAULT; runs <= RUN_RUNS_MAX; runs++) {
        if (memcmp(value.ptr, &runs_digits[runs], 1u) == 0) return runs;
    }
    return 0;
}

static uint8_t refuse_setting(root_setting_job *job, const char *text) {
    core_buf_t line;
    if (job == NULL || job->problem == NULL || !core_buf_init(&line, job->problem, job->problem_bytes)) {
        return ROOT_SETTING_REFUSED;
    }
    core_buf_put_str(&line, core_str_from_cstr(text));
    return ROOT_SETTING_REFUSED;
}

static uint8_t make_limit(root_setting_job *job) {
    uint32_t runs = runs_given(secrets_local(job->store, core_str_from_cstr(factory_runs_setting)));
    run_limit limit = {.runs = core_at_most_u8(runs, RUN_RUNS_MAX)};
    if (runs == 0u || job->payload == NULL || job->capacity < sizeof limit) {
        return refuse_setting(job, factory_runs_refused);
    }
    memcpy(job->payload, &limit, sizeof limit);
    job->length = sizeof limit;
    if (job->state != NULL && run_ledger_limit(job->state) == runs) return ROOT_SETTING_SAME;
    return ROOT_SETTING_POST;
}

uint8_t factory_settings_watch(root_setting_job *job, uint8_t watch) {
    run_disk_watch event = {.watch = watch};
    const run_disk_state *disk;
    if (job == NULL || job->payload == NULL || job->capacity < sizeof event) {
        return refuse_setting(job, factory_disk_unset_refused);
    }
    memcpy(job->payload, &event, sizeof event);
    job->length = sizeof event;
    if (job->state == NULL) return ROOT_SETTING_SAME;
    if (watch == 0u) return refuse_setting(job, factory_disk_unset_refused);
    disk = job->state;
    return disk->look.watch == watch ? ROOT_SETTING_SAME : ROOT_SETTING_POST;
}

static uint8_t make_watch(root_setting_job *job) {
    return factory_settings_watch(job, factory_procs_disk_watch());
}

static uint8_t make_first(root_setting_job *job) {
    return projects_setting(factory_procs_view().projects, FIRST_PROJECT, job);
}

static uint8_t make_second(root_setting_job *job) {
    return projects_setting(factory_procs_view().projects, SECOND_PROJECT, job);
}

static uint8_t make_third(root_setting_job *job) {
    return projects_setting(factory_procs_view().projects, THIRD_PROJECT, job);
}

static uint8_t make_fourth(root_setting_job *job) {
    return projects_setting(factory_procs_view().projects, FOURTH_PROJECT, job);
}

static uint8_t make_fifth(root_setting_job *job) {
    return projects_setting(factory_procs_view().projects, FIFTH_PROJECT, job);
}

const root_setting factory_settings[] = {
    {.make = make_limit, .selector = "run.ledger", .state_bytes = sizeof(run_ledger_book), .system = FACTORY_TASK,
     .kind = RUN_LIMIT},
    {.make = make_watch, .selector = "run.disk", .state_bytes = sizeof(run_disk_state), .system = FACTORY_TASK,
     .kind = RUN_DISK_WATCH},
    {.make = make_first, .selector = "projects.book", .state_bytes = sizeof(project_book), .system = FACTORY_TASK,
     .kind = PROJECTS_SET},
    {.make = make_second, .selector = "projects.book", .state_bytes = sizeof(project_book), .system = FACTORY_TASK,
     .kind = PROJECTS_SET},
    {.make = make_third, .selector = "projects.book", .state_bytes = sizeof(project_book), .system = FACTORY_TASK,
     .kind = PROJECTS_SET},
    {.make = make_fourth, .selector = "projects.book", .state_bytes = sizeof(project_book), .system = FACTORY_TASK,
     .kind = PROJECTS_SET},
    {.make = make_fifth, .selector = "projects.book", .state_bytes = sizeof(project_book), .system = FACTORY_TASK,
     .kind = PROJECTS_SET},
};

_Static_assert(sizeof factory_settings / sizeof factory_settings[0] == FACTORY_SETTINGS, "every setting has its place");
