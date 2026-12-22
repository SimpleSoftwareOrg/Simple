#ifndef SYSTEMS_FACTORY_WORK_SCREEN_SCREEN_RUN_SCREEN_RUN_H
#define SYSTEMS_FACTORY_WORK_SCREEN_SCREEN_RUN_SCREEN_RUN_H

#include <stdint.h>

#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum { SCREEN_RUN_NONE = 0 };

typedef struct screen_run_scratch {
    a2ui_scratch_t wire;
    a2ui_in_event_t event;
} screen_run_scratch;

extern const ev_module screen_run_module;

uint8_t screen_run_button(const a2ui_in_event_t *event);

#endif
