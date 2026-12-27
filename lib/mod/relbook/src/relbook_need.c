#include <stddef.h>

#include "lib/mod/relbook/src/relbook_glue.h"

const clockwake_probe relbook_clock_probe = {
    .selector = "relbook.clock", .wake_offset = offsetof(relbook_clock, wake_s), .need = relbook_need_view};

static clockwake_need need_of(relbook_next next) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    if (next.what == RELBOOK_REST) return need;
    if (next.what == RELBOOK_WAIT) return clockwake_data(next.left_s, next.left_s > 0u);
    need.seconds = 1;
    return need;
}

clockwake_need relbook_need(const relbook_book *book, int64_t time_us) {
    clockwake_need need = {.seconds = relbook_stopped_live(book) < RELBOOK_SYSTEMS, .data_time = false};
    for (uint32_t place = 0; place < book->count; place++) {
        need = clockwake_least(need, need_of(relbook_next_of(book, place, time_us, false)));
    }
    return need;
}

clockwake_need relbook_need_view(const ev_view *view, int64_t time_us) {
    const relbook_book *book = relbook_read_book(view);
    clockwake_need none = {.seconds = 0, .data_time = false};
    return book == NULL ? none : relbook_need(book, time_us);
}

void relbook_clock_on_tick(relbook_clock *state, const ev_head *head, const clock_tick *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void relbook_clock_on_started(relbook_clock *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0;
}

void relbook_clock_on_wake(relbook_clock *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
