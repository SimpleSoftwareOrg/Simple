#include <stddef.h>

#include "lib/mod/passkeys/src/passkeys_glue.h"

enum { SECOND_MICROS = 1000000 };

const clockwake_probe passkeys_clock_probe = {
    .selector = "passkeys.clock", .wake_offset = offsetof(passkeys_clock, wake_s), .need = passkeys_need_view};

static int64_t seconds_until(int64_t until_us, int64_t now_us) {
    if (now_us < 0) return CLOCKWAKE_DATA_MAX_S;
    if (until_us <= now_us) return 0;
    return (until_us - now_us - 1) / SECOND_MICROS + 1;
}

clockwake_need passkeys_need(const passkeys_sessions *sessions, int64_t time_us) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    int64_t first_us = INT64_MAX;
    if (sessions->count == 0u) return none;
    if (time_us == INT64_MIN) return clockwake_data(0, false);
    for (uint32_t index = 0; index < passkeys_sessions_held(sessions); index++) {
        if (sessions->rows[index].until_us < first_us) first_us = sessions->rows[index].until_us;
    }
    return clockwake_data(seconds_until(first_us, time_us), true);
}

clockwake_need passkeys_need_view(const ev_view *view, int64_t time_us) {
    const passkeys_sessions *sessions = passkeys_read_sessions(view);
    clockwake_need none = {.seconds = 0, .data_time = false};
    return sessions == NULL ? none : passkeys_need(sessions, time_us);
}

void passkeys_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    (void)event;
    (void)clockwake_after_start(out, PASSKEYS_SLOT_WAKE, passkeys_need_view(view, head->time_us));
}

void passkeys_clock_on_tick(passkeys_clock *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void passkeys_clock_on_started(passkeys_clock *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void passkeys_clock_on_wake(passkeys_clock *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
