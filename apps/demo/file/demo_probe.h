#ifndef APPS_DEMO_FILE_DEMO_PROBE_H
#define APPS_DEMO_FILE_DEMO_PROBE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/root/root.h"

enum {
    DEMO_PROBE_LEAVE_WORDS = 1,
    DEMO_PROBE_SCAN_MARGIN = 16,
    DEMO_PROBE_WORDS = 2048,
    DEMO_PROBE_LEAVE_FRAMES = 600,
    DEMO_PROBE_PAGE_ROOM_BYTES = 65536
};

typedef enum demo_probe_phase {
    DEMO_PROBE_SEAT = 0,
    DEMO_PROBE_TOLD,
    DEMO_PROBE_OWNED,
    DEMO_PROBE_PHASES
} demo_probe_phase;

typedef struct demo_probe_page_room {
    bool taken;
    bool recorded[DEMO_PROBE_PHASES];
    uint32_t visits[DEMO_PROBE_PHASES];
    uintptr_t sink;
    uintptr_t words[DEMO_PROBE_PHASES][DEMO_PROBE_WORDS];
} demo_probe_page_room;

typedef struct demo_probe_watch_room {
    uint32_t visits;
    uintptr_t sink;
    uintptr_t words[2][DEMO_PROBE_WORDS];
} demo_probe_watch_room;

extern const root_club_page demo_probe_page;
extern const root_watch_plan demo_probe_watch;

__attribute__((warn_unused_result)) uintptr_t demo_probe_leave(uint32_t depth, uintptr_t seed);
__attribute__((warn_unused_result)) bool demo_probe_check(void *context, char *problem, uint32_t capacity);

#endif
