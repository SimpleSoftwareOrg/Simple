#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_PARTS_RUN_PARTS_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_PARTS_RUN_PARTS_H

#include <stdint.h>

typedef enum run_screen_live {
    RUN_SCREEN_FIXED = 0,
    RUN_SCREEN_LIVE_ROOT,
    RUN_SCREEN_LIVE_PAGE,
    RUN_SCREEN_LIVE_HEAD,
    RUN_SCREEN_LIVE_FREE,
    RUN_SCREEN_LIVE_DISK,
    RUN_SCREEN_LIVE_LISTS,
    RUN_SCREEN_LIVE_CARD,
    RUN_SCREEN_LIVE_RUN,
    RUN_SCREEN_LIVE_BUTTONS,
    RUN_SCREEN_LIVE_BODY,
    RUN_SCREEN_LIVE_PATCH,
    RUN_SCREEN_LIVE_PARTS,
    RUN_SCREEN_LIVE_END,
    RUN_SCREEN_LIVE_LOG,
    RUN_SCREEN_LIVE_START,
    RUN_SCREEN_LIVE_TONE,
    RUN_SCREEN_LIVE_PUBLISH,
    RUN_SCREEN_LIVE_LINES,
    RUN_SCREEN_LIVE_NOTE,
    RUN_SCREEN_LIVE_SWITCH,
    RUN_SCREEN_LIVE_FIELD,
    RUN_SCREEN_LIVE_AGAIN,
    RUN_SCREEN_LIVE_OPEN
} run_screen_live;

typedef struct run_screen_prop {
    const char *key;
    const char *json;
} run_screen_prop;

typedef struct run_screen_part {
    const char *name;
    const char *type;
    const run_screen_prop *props;
    uint32_t count;
    run_screen_live live;
} run_screen_part;

__attribute__((warn_unused_result)) const run_screen_part *run_screen_part_at(uint32_t index);

#endif
