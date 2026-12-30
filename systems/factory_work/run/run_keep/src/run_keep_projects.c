#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/project_rows/project_rows.h"
#include "systems/factory_work/run/run_keep/src/run_keep_internal.h"
#include "systems/factory_work/run/steps/steps.h"

_Static_assert((int)RUN_PROJECT_FIRST == (int)PROJECT_ROWS_FIRST, "the first project is the one with the plain names");

static const char run_keep_mirror[] = "mirror";

void run_keep_table_on_project(run_table *table, const ev_head *head, const run_project_set *event) {
    run_keep_projects *projects = &table->projects;
    run_keep_project *row = &projects->rows[projects->next % RUN_KEEP_PROJECTS];
    (void)head;
    if (event->project <= RUN_PROJECT_FIRST) return;
    if (row->run_id > projects->dropped) projects->dropped = row->run_id;
    *row = (run_keep_project){.run_id = event->run_id, .project = event->project};
    projects->next = (projects->next + 1u) % RUN_KEEP_PROJECTS;
    if (projects->used < RUN_KEEP_PROJECTS) projects->used++;
}

uint32_t run_keep_project_of(const run_table *table, uint64_t run_id) {
    for (uint32_t index = 0; index < table->projects.used; index++) {
        if (table->projects.rows[index].run_id == run_id) return table->projects.rows[index].project;
    }
    return run_id <= table->projects.dropped ? 0u : RUN_PROJECT_FIRST;
}

static uint64_t run_of(const run_wanted *event) {
    uint64_t step = run_keep_target_of(event->run_id);
    if (steps_is(step, STEPS_PUBLISH_FIRST, STEPS_PULL)) return event->task_id;
    return steps_field(step) == 0u ? step : steps_run(step);
}

static bool put_name(run_keep_tail *into, const char *plain, uint32_t project) {
    bool good = project_rows_own_name(plain) ? project_rows_name(plain, project, into->name, sizeof into->name)
                                             : project_rows_name(plain, PROJECT_ROWS_FIRST, into->name, sizeof into->name);
    size_t len;
    if (!good) return false;
    len = strlen(into->name);
    return len <= PROC_PROGRAM_BYTES_MAX && core_narrow_u32(len, &into->name_bytes);
}

static bool put_folder(run_keep_tail *into, const run_wanted *event, uint32_t project) {
    size_t len;
    into->folder_bytes = event->cwd_bytes;
    if (event->cwd_bytes != sizeof run_keep_mirror - 1u || memcmp(into->rest, run_keep_mirror, event->cwd_bytes) != 0) return true;
    into->rest += event->cwd_bytes;
    into->rest_bytes -= event->cwd_bytes;
    into->marked = true;
    if (!project_rows_place(run_keep_mirror, project, into->folder, sizeof into->folder)) return false;
    len = strlen(into->folder);
    return len <= PROC_PROGRAM_BYTES_MAX && core_narrow_u32(len, &into->folder_bytes);
}

bool run_keep_tail_of(const run_table *table, const run_wanted *event, ev_bytes tail, run_keep_tail *into) {
    char plain[RUN_KEEP_NAME_ROOM] = {0};
    uint32_t project = run_keep_project_of(table, run_of(event));
    if (event->program_bytes > PROC_PROGRAM_BYTES_MAX || (uint32_t)event->program_bytes + event->cwd_bytes > tail.len) return false;
    memset(into, 0, sizeof *into);
    memcpy(plain, tail.bytes, event->program_bytes);
    into->rest = tail.bytes + event->program_bytes;
    into->rest_bytes = tail.len - event->program_bytes;
    return put_name(into, plain, project) && put_folder(into, event, project);
}
