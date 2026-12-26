#include "tools/crew/examples/05/src/lampwatch_glue.h"

void lampwatch_wait_on_turned(lampwatch_wait *state, const ev_head *head) {
    state->end_s = clockwake_end(head->time_us, LAMPWATCH_AFTER_S);
}

void lampwatch_wait_on_quiet(lampwatch_wait *state) {
    state->end_s = 0;
}

void lampwatch_wait_on_look(lampwatch_wait *state) {
    state->wake_s = 0;
}

void lampwatch_wait_on_wake(lampwatch_wait *state, const clock_wake *event) {
    state->wake_s = clockwake_fold(state->wake_s, event);
}
