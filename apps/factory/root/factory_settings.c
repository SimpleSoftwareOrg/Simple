#include "apps/factory/root/factory_settings.h"

#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_agent.h"
#include "apps/factory/root/factory_procs.h"
#include "lib/base/core/buf.h"
#include "lib/drv/secrets/secrets.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_disk/run_disk.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

static const char factory_runs_setting[] = "FACTORY_RUNS_AT_ONCE";
static const char factory_runs_refused[] = "FACTORY_RUNS_AT_ONCE must be 1 or 2";
static const char factory_runs_alone[] =
    "FACTORY_ENGINE=agy works on one run at a time: the way out has no limits and no socket per run yet; take out FACTORY_RUNS_AT_ONCE";
static const char factory_runs_engine[] = "agy";
static const char factory_disk_unset_refused[] = "factory disk watch state was not checked before start";
static const char runs_digits[] = "012";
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

static bool shares_a_way_out(const root_setting_job *job, uint32_t runs) {
    core_str_t engine = secrets_local(job->store, core_str_from_cstr(factory_agent_engine_setting));
    return runs > RUN_RUNS_DEFAULT && core_str_eq(engine, core_str_from_cstr(factory_runs_engine));
}

static uint8_t make_limit(root_setting_job *job) {
    uint32_t runs = runs_given(secrets_local(job->store, core_str_from_cstr(factory_runs_setting)));
    run_limit limit = {.runs = runs & UINT8_MAX};
    if (runs == 0u || job->payload == NULL || job->capacity < sizeof limit) {
        return refuse_setting(job, factory_runs_refused);
    }
    if (shares_a_way_out(job, runs)) return refuse_setting(job, factory_runs_alone);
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

const root_setting factory_settings[FACTORY_SETTINGS] = {
    {.make = make_limit, .selector = "run.ledger", .state_bytes = sizeof(run_ledger_book), .system = FACTORY_TASK,
     .kind = RUN_LIMIT},
    {.make = make_watch, .selector = "run.disk", .state_bytes = sizeof(run_disk_state), .system = FACTORY_TASK,
     .kind = RUN_DISK_WATCH},
};
