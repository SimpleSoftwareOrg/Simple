#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_programs.h"
#include "apps/factory/app/factory_programs_inner.h"

enum { LIST_LEAST_PIECES = 2 };

static uint8_t slot_of(uint8_t slot) {
    return slot == CONTAINER_FIXED ? PROCD_SLOT_NONE : PROCD_SLOT_UINT;
}

static uint8_t source_of(uint8_t slot) {
    return slot == CONTAINER_RUN_ID ? PROCD_FROM_RUN_ID : PROCD_FROM_REQUEST;
}

bool factory_box_row(const container_list *list, const char *name, procd_template *templates, procd_program *row) {
    uint32_t count = list->count;
    if (count < LIST_LEAST_PIECES || count - 1u > PROCD_TEMPLATES_MAX) return false;
    for (uint32_t index = 1; index < count; index++) {
        const container_piece *piece = &list->pieces[index];
        templates[index - 1u] = (procd_template){.prefix = piece->prefix, .suffix = piece->suffix,
                                                 .slot = slot_of(piece->slot), .source = source_of(piece->slot)};
    }
    *row = (procd_program){.name = name, .path = list->pieces[0].prefix, .templates = templates,
                           .template_count = count - 1u};
    return true;
}

static bool lists_of(factory_programs *programs, const container_spec *spec) {
    if (!container_run_list(spec, &programs->lists[FACTORY_PROGRAM_RUN])) return false;
    return container_kill_list(spec, &programs->lists[FACTORY_PROGRAM_KILL]);
}

static bool container_rows_of(factory_programs *programs, const container_spec *spec) {
    if (!lists_of(programs, spec)) return false;
    if (!factory_box_row(&programs->lists[FACTORY_PROGRAM_RUN], container_run_program,
                programs->templates[FACTORY_PROGRAM_RUN], &programs->rows[FACTORY_PROGRAM_RUN])) {
        return false;
    }
    return factory_box_row(&programs->lists[FACTORY_PROGRAM_KILL], container_kill_program,
                  programs->templates[FACTORY_PROGRAM_KILL], &programs->rows[FACTORY_PROGRAM_KILL]);
}

bool factory_beside_ok(const container_spec *beside) {
    for (uint32_t index = 0; index < CONTAINER_BESIDE; index++) {
        if (beside[index].place != CONTAINER_SECOND_PLACE + index) return false;
    }
    return true;
}

static bool beside_rows_of(factory_programs *programs, const container_spec *beside) {
    if (!factory_beside_ok(beside)) return false;
    for (uint32_t index = 0; index < CONTAINER_BESIDE; index++) {
        container_list *list = &programs->beside[index];
        if (!container_run_list(&beside[index], list)) return false;
        if (!factory_box_row(list, container_program_of(beside[index].place), programs->beside_templates[index],
                             &programs->rows[FACTORY_PROGRAM_SECOND + index])) {
            return false;
        }
    }
    return true;
}

bool factory_step_row(const clone_rows_list *list, const char *name, procd_template *templates, procd_program *row) {
    uint32_t count = list->count;
    if (count < LIST_LEAST_PIECES || count - 1u > PROCD_TEMPLATES_MAX) return false;
    for (uint32_t index = 1; index < count; index++) {
        const clone_rows_piece *piece = &list->pieces[index];
        templates[index - 1u] = (procd_template){
            .prefix = piece->text, .slot = piece->slot == CLONE_ROWS_FIXED ? PROCD_SLOT_NONE : PROCD_SLOT_IDENT};
    }
    *row = (procd_program){.name = name, .path = list->pieces[0].text, .templates = templates,
                           .environment = clone_rows_environment, .template_count = count - 1u,
                           .env_count = CLONE_ROWS_ENV_COUNT};
    return true;
}

static bool clone_rows_of(factory_programs *programs, const clone_rows_spec *clone) {
    for (uint8_t step = 0; step < CLONE_ROWS_STEPS; step++) {
        uint32_t row = FACTORY_PROGRAM_CLONE + step;
        clone_rows_list *list = &programs->steps[step];
        if (!clone_rows_build(clone, step, list)) return false;
        if (!factory_step_row(list, clone_rows_programs[step], programs->templates[row], &programs->rows[row])) return false;
    }
    return true;
}

static bool brief_rows_of(factory_programs *programs, const brief_rows_spec *brief) {
    if (!brief_rows_build(brief, &programs->brief)) return false;
    memcpy(&programs->rows[FACTORY_PROGRAM_BRIEF], programs->brief.rows, sizeof programs->brief.rows);
    return true;
}

static bool list_rows_of(factory_programs *programs, const list_rows_spec *issues) {
    if (!list_rows_build(issues, &programs->issues)) return false;
    programs->rows[FACTORY_PROGRAM_ISSUES] = programs->issues.row;
    return true;
}

static bool result_rows_of(factory_programs *programs, const factory_programs_spec *spec) {
    if (!harvest_rows_build(&spec->container, &programs->harvest)) return false;
    if (!scan_rows_build(&spec->scan, &programs->scan)) return false;
    programs->rows[FACTORY_PROGRAM_HARVEST] = programs->harvest.row;
    programs->rows[FACTORY_PROGRAM_HARVEST_AGAIN] = programs->harvest.again;
    programs->rows[FACTORY_PROGRAM_HARVEST_CLEAR] = programs->harvest.clear;
    programs->rows[FACTORY_PROGRAM_AGENT_CLEAR] = programs->harvest.agent_clear;
    programs->rows[FACTORY_PROGRAM_SCAN] = programs->scan.row;
    programs->rows[FACTORY_PROGRAM_SCAN_PUBLISH] = programs->scan.publish;
    programs->rows[FACTORY_PROGRAM_SCAN_TEXT] = programs->scan.text;
    return true;
}

static bool last_rows_of(factory_programs *programs, const factory_programs_spec *spec) {
    if (!publish_rows_build(&spec->publish, &programs->publish)) return false;
    if (!discard_rows_build(&spec->discard, &programs->discard)) return false;
    if (!pull_rows_build(&spec->pull, &programs->pull)) return false;
    if (!said_rows_build(&spec->said, &programs->said)) return false;
    if (!disk_rows_build(&spec->disk, &programs->disk)) return false;
    programs->rows[FACTORY_PROGRAM_PULL] = programs->pull.row;
    programs->rows[FACTORY_PROGRAM_SAID] = programs->said.row;
    programs->rows[FACTORY_PROGRAM_DISK] = programs->disk.row;
    memcpy(&programs->rows[FACTORY_PROGRAM_PUBLISH], programs->publish.rows, sizeof programs->publish.rows);
    memcpy(&programs->rows[FACTORY_PROGRAM_DISCARD], programs->discard.rows, sizeof programs->discard.rows);
    return true;
}

bool factory_programs_build(factory_programs *programs, const factory_programs_spec *spec) {
    if (programs == NULL || spec == NULL) return false;
    memset(programs, 0, sizeof *programs);
    if (!container_rows_of(programs, &spec->container) || !clone_rows_of(programs, &spec->clone)) return false;
    if (!brief_rows_of(programs, &spec->brief) || !list_rows_of(programs, &spec->issues)) return false;
    if (!beside_rows_of(programs, spec->beside)) return false;
    if (!result_rows_of(programs, spec) || !last_rows_of(programs, spec)) return false;
    programs->row_count = FACTORY_PROGRAMS;
    return factory_more_rows(programs, spec);
}
