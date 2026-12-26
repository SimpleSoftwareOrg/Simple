#include "tools/lake/placereplay/placereplay_read.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "lib/base/core/parse.h"

enum { MACHINE_FIELDS = 8, CLASS_FIELDS = 10, JOB_FIELDS = 12, FIELDS_MOST = JOB_FIELDS, FIRST_FIGURE = 5 };

typedef struct placereplay_form {
    const char *header;
    uint32_t fields;
    uint32_t rows;
    bool (*take)(void *into, const core_str_t *fields);
} placereplay_form;

typedef struct placereplay_intake {
    const placereplay_places *places;
    placereplay_jobs *jobs;
} placereplay_intake;

_Static_assert(sizeof(demand) == COSTBOOK_ANSWERS * sizeof(uint32_t), "a demand is nine figures");

static const char *const end_names[PLACEREPLAY_ENDS] = {"exit", "wall", "memory", "disk"};
static const uint32_t cut_figures[PLACEREPLAY_ENDS] = {COSTBOOK_FIGURES, COSTBOOK_RUN, COSTBOOK_MEMORY, COSTBOOK_SPACE};

static bool take_until(core_str_t *rest, const char *mark, core_str_t *part) {
    return core_str_split_once(*rest, core_str_from_cstr(mark), part, rest);
}

static bool split(core_str_t line, core_str_t *fields, uint32_t count) {
    for (uint32_t index = 0; index + 1u < count; index++) {
        if (!take_until(&line, "\t", &fields[index])) return false;
    }
    fields[count - 1u] = line;
    return true;
}

static uint32_t read_rows(core_str_t rest, const placereplay_form *form, void *into) {
    core_str_t fields[FIELDS_MOST];
    core_str_t line;
    uint32_t number = 1;
    if (!take_until(&rest, "\n", &line) || !core_str_eq(line, core_str_from_cstr(form->header))) return number;
    while (rest.len > 0) {
        number++;
        if (number > form->rows + 1u || !take_until(&rest, "\n", &line)) return number;
        if (!split(line, fields, form->fields) || !form->take(into, fields)) return number;
    }
    return 0;
}

static bool number_of(core_str_t field, uint64_t most, uint64_t *number) {
    if (field.len > 1 && field.ptr[0] == '0') return false;
    return core_parse_u64(field, number) && *number <= most;
}

static bool figures_of(const core_str_t *fields, uint32_t count, uint32_t *figures) {
    for (uint32_t index = 0; index < count; index++) {
        uint64_t number = DEMAND_UNKNOWN;
        if (fields[index].len > 0 && !number_of(fields[index], DEMAND_LARGEST, &number)) return false;
        figures[index] = number & UINT32_MAX;
    }
    return true;
}

static bool is_name(core_str_t field) {
    if (field.len == 0 || field.len > PLACEREPLAY_NAME_BYTES) return false;
    for (size_t index = 0; index < field.len; index++) {
        if (field.ptr[index] <= ' ' || field.ptr[index] > '~') return false;
    }
    return true;
}

static uint32_t machine_named(const placereplay_machines *machines, core_str_t name) {
    uint32_t index = 0;
    while (index < machines->count && !core_str_eq(machines->rows[index].name, name)) index++;
    return index;
}

static uint32_t class_named(const placereplay_classes *classes, core_str_t name) {
    uint32_t index = 0;
    while (index < classes->count && !core_str_eq(classes->rows[index].name, name)) index++;
    return index;
}

static bool is_amount(uint32_t figure) {
    return figure != 0 && figure != DEMAND_UNKNOWN;
}

static bool take_machine(void *into, const core_str_t *fields) {
    placereplay_machines *machines = into;
    placereplay_machine *row = &machines->rows[machines->count];
    uint32_t figures[MACHINE_FIELDS - 1];
    if (!is_name(fields[0]) || machine_named(machines, fields[0]) != machines->count) return false;
    if (!figures_of(fields + 1, MACHINE_FIELDS - 1, figures)) return false;
    row->name = fields[0];
    row->size = (demand_claim){figures[0], figures[2], figures[3], figures[4], figures[5], 0};
    row->speed_milli = figures[1];
    row->held_s = figures[6];
    machines->count++;
    return is_amount(figures[0]) && is_amount(figures[1]) && is_amount(figures[2]) && is_amount(figures[3]) &&
           row->held_s != DEMAND_UNKNOWN;
}

static bool take_class(void *into, const core_str_t *fields) {
    placereplay_classes *classes = into;
    placereplay_class *row = &classes->rows[classes->count];
    uint32_t figures[COSTBOOK_ANSWERS];
    if (!is_name(fields[0]) || class_named(classes, fields[0]) != classes->count) return false;
    if (!figures_of(fields + 1, COSTBOOK_ANSWERS, figures)) return false;
    row->name = fields[0];
    memcpy(&row->first, figures, sizeof row->first);
    classes->count++;
    return figures[COSTBOOK_MEMORY] != DEMAND_UNKNOWN && figures[COSTBOOK_SPACE] != DEMAND_UNKNOWN &&
           figures[COSTBOOK_SAFE_MEMORY] != DEMAND_UNKNOWN && figures[COSTBOOK_SAFE_SPACE] != DEMAND_UNKNOWN;
}

static bool end_of(core_str_t field, placereplay_end *end) {
    *end = PLACEREPLAY_EXIT;
    while (*end < PLACEREPLAY_ENDS && !core_str_eq(field, core_str_from_cstr(end_names[*end]))) (*end)++;
    return *end < PLACEREPLAY_ENDS;
}

static bool take_used(const core_str_t *fields, placereplay_jobs *jobs, placereplay_job *row) {
    uint32_t figures[COSTBOOK_ANSWERS];
    if (!figures_of(fields, COSTBOOK_FIGURES, figures)) return false;
    figures[COSTBOOK_SAFE_MEMORY] = DEMAND_UNKNOWN;
    figures[COSTBOOK_SAFE_SPACE] = DEMAND_UNKNOWN;
    figures[cut_figures[row->end]] = DEMAND_UNKNOWN;
    for (uint32_t index = 0; index < COSTBOOK_FIGURES; index++) jobs->known[index] += figures[index] != DEMAND_UNKNOWN ? 1u : 0u;
    memcpy(&row->used, figures, sizeof row->used);
    return true;
}

static bool take_job(void *into, const core_str_t *fields) {
    const placereplay_intake *intake = into;
    placereplay_jobs *jobs = intake->jobs;
    placereplay_job *row = &jobs->rows[jobs->count];
    row->kind = 0;
    row->job_class = class_named(intake->places->classes, fields[2]);
    row->machine = machine_named(intake->places->machines, fields[3]);
    if (!number_of(fields[0], PLACEREPLAY_LATEST_MS, &row->asked_ms)) return false;
    if (jobs->count > 0 && row->asked_ms < jobs->rows[jobs->count - 1u].asked_ms) return false;
    if (fields[1].len > 0 && !number_of(fields[1], UINT64_MAX, &row->kind)) return false;
    if (row->job_class == intake->places->classes->count || row->machine == intake->places->machines->count) return false;
    if (!end_of(fields[4], &row->end) || !take_used(fields + FIRST_FIGURE, jobs, row)) return false;
    jobs->count++;
    return true;
}

uint32_t placereplay_read_machines(core_str_t text, placereplay_machines *machines) {
    static const placereplay_form form = {"name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s",
                                          MACHINE_FIELDS, PLACEREPLAY_MACHINES, take_machine};
    machines->count = 0;
    return read_rows(text, &form, machines);
}

uint32_t placereplay_read_classes(core_str_t text, placereplay_classes *classes) {
    static const placereplay_form form = {
        "class\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib\tsafe_memory_kib\tsafe_space_kib",
        CLASS_FIELDS, PLACEREPLAY_CLASSES, take_class};
    classes->count = 0;
    return read_rows(text, &form, classes);
}

uint32_t placereplay_read_jobs(core_str_t text, const placereplay_places *places, placereplay_jobs *jobs) {
    static const placereplay_form form = {
        "asked_ms\tkind\tclass\tmachine\tend\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib",
        JOB_FIELDS, PLACEREPLAY_JOBS, take_job};
    placereplay_intake intake = {places, jobs};
    jobs->count = 0;
    memset(jobs->known, 0, sizeof jobs->known);
    return read_rows(text, &form, &intake);
}
