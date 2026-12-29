#ifndef SYSTEMS_FACTORY_WORK_SCREEN_SCREEN_PRESS_SCREEN_PRESS_H
#define SYSTEMS_FACTORY_WORK_SCREEN_SCREEN_PRESS_SCREEN_PRESS_H

#include <stdint.h>

#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/uiscreens/uiscreens.h"

typedef struct screen_count {
    int64_t presses;
    uint64_t opened;
    uint64_t closed;
} screen_count;

typedef struct screen_press_state {
    screen_count count;
} screen_press_state;

typedef struct screen_press_scratch {
    a2ui_scratch_t wire;
    a2ui_in_event_t event;
} screen_press_scratch;

_Static_assert(sizeof(screen_count) == 24, "screen.count is 24 bytes");

extern const ev_module screen_press_module;
__attribute__((warn_unused_result)) a2ui_view_rc_t screen_press_render(const uiscreens_draw *draw);

#endif
