#include <stddef.h>

#include "tools/crew/examples/05/src/lampwatch_glue.h"

static clockwake_need need_of(uint32_t end_s, const ev_head *head) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    if (end_s == 0) return none;
    return clockwake_data(clockwake_left(end_s, LAMPWATCH_AFTER_S, head->time_us), ev_time_known(head));
}

void lampwatch_on_turned(const ev_view *view, const ev_head *head, const lamp_turned *event, ev_out *out) {
    const lampwatch_wait *wait = lampwatch_read_wait(view);
    (void)event;
    if (wait == NULL) return;
    (void)clockwake_after_step(out, LAMP_CLOCK_WAKE, need_of(clockwake_end(head->time_us, LAMPWATCH_AFTER_S), head), wait->wake_s);
}

void lampwatch_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const lampwatch_wait *wait = lampwatch_read_wait(view);
    const lamp_quiet quiet = {.after_s = LAMPWATCH_AFTER_S};
    if (wait == NULL || wait->end_s == 0) return;
    if (ev_time_known(head) && clockwake_left(wait->end_s, LAMPWATCH_AFTER_S, head->time_us) == 0) {
        (void)lampwatch_emit_quiet(out, &quiet);
        return;
    }
    (void)clockwake_after_tick(out, LAMP_CLOCK_WAKE, need_of(wait->end_s, head), event);
}

void lampwatch_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const lampwatch_wait *wait = lampwatch_read_wait(view);
    (void)event;
    if (wait == NULL) return;
    (void)clockwake_after_start(out, LAMP_CLOCK_WAKE, need_of(wait->end_s, head));
}
