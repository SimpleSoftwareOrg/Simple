#include "apps/desk/handover/desk_handover.h"

#include <stddef.h>

desk_handover_todo desk_handover_next(desk_handover *state, const desk_handover_seen *seen) {
    (void)state;
    (void)seen;
    return (desk_handover_todo){0};
}

desk_handover_console desk_handover_wait(uint64_t asked, uint64_t said, uint64_t waited_ms) {
    (void)asked;
    (void)said;
    (void)waited_ms;
    return DESK_CONSOLE_WAIT;
}
