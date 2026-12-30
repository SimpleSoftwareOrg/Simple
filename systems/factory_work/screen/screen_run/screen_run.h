#ifndef SYSTEMS_FACTORY_WORK_SCREEN_SCREEN_RUN_SCREEN_RUN_H
#define SYSTEMS_FACTORY_WORK_SCREEN_SCREEN_RUN_SCREEN_RUN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum { SCREEN_RUN_NONE = 0, SCREEN_RUN_DIGITS = 8, SCREEN_RUN_ID_DIGITS = 19, SCREEN_RUN_LIMIT_DIGITS = 4 };

typedef struct screen_run_scratch {
    a2ui_scratch_t wire;
    a2ui_in_event_t event;
    char note[RUN_NOTE_MAX];
} screen_run_scratch;

extern const ev_module screen_run_module;

__attribute__((warn_unused_result)) uint8_t screen_run_verb(const a2ui_in_event_t *event);
__attribute__((warn_unused_result)) uint32_t screen_run_number(core_str_t text);
__attribute__((warn_unused_result)) uint32_t screen_run_issue(a2ui_scratch_t *scratch, core_str_t context);
__attribute__((warn_unused_result)) uint64_t screen_run_id(a2ui_scratch_t *scratch, core_str_t context);
__attribute__((warn_unused_result)) bool screen_run_read(screen_run_scratch *scratch, core_str_t line, run_asked *asked);
__attribute__((warn_unused_result)) bool screen_run_read_start(screen_run_scratch *scratch, core_str_t line, run_start_asked *asked);
__attribute__((warn_unused_result)) bool screen_run_read_again(screen_run_scratch *scratch, core_str_t line, run_again_asked *asked);
__attribute__((warn_unused_result)) bool screen_run_read_show(screen_run_scratch *scratch, core_str_t line, run_show_asked *asked);

#endif
