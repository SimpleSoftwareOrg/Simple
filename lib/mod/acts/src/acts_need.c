#include <stddef.h>

#include "lib/mod/acts/src/acts_glue.h"

enum { SECOND_MICROS = 1000000 };

const clockwake_probe acts_clock_probe = {
    .selector = "acts.clock", .wake_offset = offsetof(acts_clock, wake_s), .need = acts_need_view};

static int64_t seconds_until(int64_t until_us, int64_t now_us) {
    if (now_us < 0) return CLOCKWAKE_DATA_MAX_S;
    if (until_us <= now_us) return 0;
    return (until_us - now_us - 1) / SECOND_MICROS + 1;
}

clockwake_need acts_need(const acts_waiting *waiting, int64_t time_us) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    int64_t first_us = INT64_MAX;
    if (waiting->count == 0u) return none;
    if (time_us == INT64_MIN) return clockwake_data(0, false);
    for (uint32_t index = 0; index < acts_held(waiting); index++) {
        int64_t end_us = acts_end_of(&waiting->rows[index]);
        if (end_us < first_us) first_us = end_us;
    }
    return clockwake_data(seconds_until(first_us, time_us), true);
}

clockwake_need acts_need_view(const ev_view *view, int64_t time_us) {
    const acts_waiting *waiting = acts_read_waiting(view);
    clockwake_need none = {.seconds = 0, .data_time = false};
    return waiting == NULL ? none : acts_need(waiting, time_us);
}

void acts_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    (void)event;
    (void)clockwake_after_start(out, ACTS_SLOT_WAKE, acts_need_view(view, head->time_us));
}

void acts_clock_on_tick(acts_clock *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void acts_clock_on_started(acts_clock *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void acts_clock_on_wake(acts_clock *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
