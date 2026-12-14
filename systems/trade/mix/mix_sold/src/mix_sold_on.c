#include <string.h>

#include "systems/trade/mix/mix_sold/src/mix_sold_part.h"

enum { MICROS_PER_SECOND = 1000000 };

static mix_sold_scratch *scratch_of(ev_out *out, const mix_sold_book *book) {
    uint32_t bytes = 0;
    mix_sold_scratch *scratch = ev_scratch(out, &bytes);
    if (book == NULL || scratch == NULL || bytes < sizeof *scratch) return NULL;
    memcpy(&scratch->after, book, sizeof scratch->after);
    return scratch;
}

static bool send_due(const ev_view *view, const ev_head *head, ev_out *out, mix_sold_scratch *scratch) {
    mix_sold_pick pick = {.night = 0, .final = 0};
    mix_night_sold sent;
    if (!ev_time_known(head) || !mix_sold_pick_due(&scratch->after, head->time_us / MICROS_PER_SECOND, &pick)) return false;
    if (!mix_sold_emit(out, mix_sold_read_book(view), &pick, scratch)) return false;
    sent = (mix_night_sold){.night = pick.night, .final = pick.final};
    mix_sold_book_on_night_sold(&scratch->after, head, &sent, (ev_bytes){0});
    return true;
}

void mix_sold_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    mix_sold_scratch *scratch = scratch_of(out, mix_sold_read_sold(view));
    if (scratch == NULL) return;
    (void)send_due(view, head, out, scratch);
    (void)clockwake_after_tick(out, MIX_CLOCK_WAKE, mix_sold_need(&scratch->after, head->time_us), event);
}

void mix_sold_on_lines(const ev_view *view, const ev_head *head, const mix_put_receipt_lines *event, ev_out *out) {
    const mix_sold_book *book = mix_sold_read_sold(view);
    mix_sold_scratch *scratch = scratch_of(out, book);
    if (scratch == NULL) return;
    mix_sold_book_on_lines(&scratch->after, head, event, (ev_bytes){0});
    (void)clockwake_after_step(out, MIX_CLOCK_WAKE, mix_sold_need(&scratch->after, head->time_us), book->wake_s);
}

void mix_sold_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    (void)event;
    (void)clockwake_after_start(out, MIX_CLOCK_WAKE, mix_sold_need(mix_sold_read_sold(view), head->time_us));
}

void mix_sold_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const mix_sold_book *book = mix_sold_read_sold(view);
    (void)head;
    (void)event;
    if (book == NULL) return;
    (void)clockwake_after_step(out, MIX_CLOCK_WAKE, clockwake_data(MIX_SOLD_RETRY_S, true), book->wake_s);
}
