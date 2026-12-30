#include <string.h>

#include "apps/factory/app/factory_programs_inner.h"

typedef struct factory_more {
    const factory_project_spec *spec;
    factory_project_rows *own;
    procd_program *rows;
} factory_more;

static bool put_row(const factory_more *more, project_rows_own place, const procd_program *row) {
    char *name = more->own->names[place];
    if (strcmp(row->name, project_rows_programs[place]) != 0) return false;
    if (!project_rows_name(row->name, more->spec->number, name, PROJECT_ROWS_NAME_BYTES)) return false;
    more->rows[place] = *row;
    more->rows[place].name = name;
    return true;
}

static bool put_box(const factory_more *more, uint32_t index, const container_spec *spec) {
    static const project_rows_own boxes[FACTORY_LIVE_RUNS] = {PROJECT_ROWS_DOCKER, PROJECT_ROWS_DOCKER_SECOND,
                                                              PROJECT_ROWS_DOCKER_THIRD, PROJECT_ROWS_DOCKER_FOURTH};
    project_rows_own place = boxes[index];
    container_list *list = &more->own->boxes[index];
    procd_program row;
    if (!container_run_list(spec, list)) return false;
    if (!factory_box_row(list, project_rows_programs[place], more->own->box_templates[index], &row)) return false;
    return put_row(more, place, &row);
}

static bool put_harvest(const factory_more *more) {
    harvest_rows *harvest = &more->own->harvest;
    if (!harvest_rows_build(&more->spec->container, harvest)) return false;
    return put_row(more, PROJECT_ROWS_HARVEST, &harvest->row) && put_row(more, PROJECT_ROWS_HARVEST_AGAIN, &harvest->again);
}

static bool put_clone(const factory_more *more) {
    factory_project_rows *own = more->own;
    procd_program row;
    if (!clone_rows_build(&more->spec->clone, CLONE_ROWS_COPY, &own->copy)) return false;
    if (!factory_step_row(&own->copy, clone_rows_programs[CLONE_ROWS_COPY], own->copy_templates, &row)) return false;
    if (!put_row(more, PROJECT_ROWS_CLONE, &row)) return false;
    if (!clone_rows_build(&more->spec->clone, CLONE_ROWS_GATE, &own->gate)) return false;
    if (!factory_step_row(&own->gate, clone_rows_programs[CLONE_ROWS_GATE], own->gate_templates, &row)) return false;
    return put_row(more, PROJECT_ROWS_GATE, &row);
}

static bool put_issues(const factory_more *more) {
    factory_project_rows *own = more->own;
    if (!brief_rows_build(&more->spec->brief, &own->brief) || !list_rows_build(&more->spec->issues, &own->issues)) return false;
    return put_row(more, PROJECT_ROWS_ISSUE, &own->brief.rows[BRIEF_ROWS_ISSUE]) &&
           put_row(more, PROJECT_ROWS_ISSUES, &own->issues.row);
}

static bool put_publish(const factory_more *more) {
    static const uint8_t steps[][2] = {{PROJECT_ROWS_REF, PUBLISH_ROWS_REF}, {PROJECT_ROWS_PUSH, PUBLISH_ROWS_PUSH},
                                       {PROJECT_ROWS_FETCH, PUBLISH_ROWS_FETCH}, {PROJECT_ROWS_FIND, PUBLISH_ROWS_FIND},
                                       {PROJECT_ROWS_MAKE, PUBLISH_ROWS_MAKE}};
    factory_project_rows *own = more->own;
    if (!publish_rows_build(&more->spec->publish, &own->publish) || !pull_rows_build(&more->spec->pull, &own->pull)) return false;
    for (size_t index = 0; index < sizeof steps / sizeof steps[0]; index++) {
        if (!put_row(more, steps[index][0], &own->publish.rows[steps[index][1]])) return false;
    }
    return put_row(more, PROJECT_ROWS_PULL, &own->pull.row);
}

static bool put_project(const factory_more *more) {
    if (more->spec->number <= PROJECT_ROWS_FIRST) return false;
    if (!factory_beside_ok(more->spec->beside) || !put_box(more, 0u, &more->spec->container)) return false;
    for (uint32_t index = 0; index < CONTAINER_BESIDE; index++) {
        if (!put_box(more, index + 1u, &more->spec->beside[index])) return false;
    }
    return put_harvest(more) && put_clone(more) && put_issues(more) && put_publish(more);
}

bool factory_more_rows(factory_programs *programs, const factory_programs_spec *spec) {
    if (spec->more_count > FACTORY_PROJECTS_MORE || (spec->more_count > 0u && spec->more == NULL)) return false;
    for (uint32_t index = 0; index < spec->more_count; index++) {
        const factory_more more = {.spec = &spec->more[index], .own = &programs->more[index],
                                   .rows = &programs->rows[programs->row_count]};
        if (!put_project(&more)) return false;
        programs->row_count += PROJECT_ROWS_OWN;
    }
    return true;
}
