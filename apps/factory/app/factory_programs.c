#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_programs.h"

static uint8_t slot_of(uint8_t slot) {
    return slot == CONTAINER_FIXED ? PROCD_SLOT_NONE : PROCD_SLOT_UINT;
}

static uint8_t source_of(uint8_t slot) {
    return slot == CONTAINER_RUN_ID ? PROCD_FROM_RUN_ID : PROCD_FROM_REQUEST;
}

static bool row_of(const container_list *list, const char *name, procd_template *templates, procd_program *row) {
    uint32_t count = list->count;
    if (count < 2u || count - 1u > PROCD_TEMPLATES_MAX) return false;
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

bool factory_programs_build(factory_programs *programs, const container_spec *spec) {
    if (programs == NULL) return false;
    memset(programs, 0, sizeof *programs);
    if (!lists_of(programs, spec)) return false;
    if (!row_of(&programs->lists[FACTORY_PROGRAM_RUN], container_run_program,
                programs->templates[FACTORY_PROGRAM_RUN], &programs->rows[FACTORY_PROGRAM_RUN])) {
        return false;
    }
    return row_of(&programs->lists[FACTORY_PROGRAM_KILL], container_kill_program,
                  programs->templates[FACTORY_PROGRAM_KILL], &programs->rows[FACTORY_PROGRAM_KILL]);
}
