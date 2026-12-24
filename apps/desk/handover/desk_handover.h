#ifndef APPS_DESK_HANDOVER_DESK_HANDOVER_H
#define APPS_DESK_HANDOVER_DESK_HANDOVER_H

#include <stdbool.h>
#include <stdint.h>

enum { DESK_HANDOVER_WAIT_MS = 3000 };

typedef struct desk_handover_seen {
    uint64_t asked;
    bool held;
    bool running;
    bool locked;
} desk_handover_seen;

typedef struct desk_handover {
    uint64_t asked;
    uint64_t said;
    bool locked;
} desk_handover;

typedef struct desk_handover_todo {
    uint64_t say_up;
    bool drop_queued;
    bool release;
    bool hold;
} desk_handover_todo;

typedef enum desk_handover_console {
    DESK_CONSOLE_WAIT = 0,
    DESK_CONSOLE_TAKE = 1,
    DESK_CONSOLE_RELEASE_AND_TAKE = 2
} desk_handover_console;

desk_handover_todo desk_handover_next(desk_handover *state, const desk_handover_seen *seen);
desk_handover_console desk_handover_wait(uint64_t asked, uint64_t said, uint64_t waited_ms);

#endif
