#include <stddef.h>
#include <string.h>

#include "lib/mod/explore/exploreplan/src/exploreplan_part.h"

static bool begin_step(exploreplan_turn *turn, const ev_view *view, const ev_head *head, ev_out *out) {
    uint32_t bytes = 0;
    const exploreplan_book *book = exploreplan_read_book(view);
    exploreplan_scratch *scratch = ev_scratch(out, &bytes);
    if (book == NULL || scratch == NULL || bytes < sizeof *scratch) return false;
    memcpy(&scratch->after, book, sizeof *book);
    *turn = (exploreplan_turn){.view = view, .head = head, .out = out, .after = &scratch->after, .wake_s = book->wake_s};
    return true;
}

static clockwake_need need_after(const exploreplan_turn *turn) {
    return exploreplan_need(turn->after, turn->head->time_us, ev_time_known(turn->head));
}

void exploreplan_on_version_told(const ev_view *view, const ev_head *head,
                                 const explore_version_told *event, ev_out *out) {
    exploreplan_turn turn;
    exploreplan_telling telling = {.head = head, .event = event};
    if (!begin_step(&turn, view, head, out)) return;
    telling.tail.bytes = ev_view_tail(view, &telling.tail.len);
    explore_refused refused = {.about = head->seq, .what = EXPLOREPLAN_REFUSED_WHAT_VERSION_TOLD};
    exploreplan_take_told(turn.after, &telling);
    refused.reason = telling.refused;
    if (refused.reason != 0) exploreplan_emit_refused(out, &refused);
    if (!exploreplan_emit_pending(&turn)) return;
    clockwake_after_step(out, ev_view_kind(view, EXPLOREPLAN_BIND_CLOCK_WAKE), need_after(&turn), turn.wake_s);
}

void exploreplan_on_tally(const ev_view *view, const ev_head *head, const explore_tally *event, ev_out *out) {
    const exploreplan_book *book = exploreplan_read_book(view);
    if (book == NULL) return;
    explore_refused refused = {.about = head->seq, .target = event->target, .what = EXPLOREPLAN_REFUSED_WHAT_TALLY};
    refused.reason = exploreplan_tally_refusal(book, event);
    if (refused.reason != 0) exploreplan_emit_refused(out, &refused);
}

void exploreplan_on_rested(const ev_view *view, const ev_head *head, const explore_rested *event, ev_out *out) {
    const exploreplan_book *book = exploreplan_read_book(view);
    if (book == NULL) return;
    explore_refused refused = {.about = head->seq, .target = event->target, .what = EXPLOREPLAN_REFUSED_WHAT_RESTED};
    refused.reason = exploreplan_rested_refusal(book, event);
    if (refused.reason != 0) exploreplan_emit_refused(out, &refused);
}

void exploreplan_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    exploreplan_turn turn;
    if (!begin_step(&turn, view, head, out)) return;
    exploreplan_book_on_clock_tick(turn.after, head, event);
    if (!exploreplan_emit_pending(&turn)) return;
    clockwake_after_tick(out, ev_view_kind(view, EXPLOREPLAN_BIND_CLOCK_WAKE), need_after(&turn), event);
}

void exploreplan_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const exploreplan_book *book = exploreplan_read_book(view);
    (void)event;
    if (book == NULL) return;
    clockwake_after_start(out, ev_view_kind(view, EXPLOREPLAN_BIND_CLOCK_WAKE),
                                exploreplan_need(book, head->time_us, ev_time_known(head)));
}

static clockwake_need exploreplan_need_view(const ev_view *view, int64_t time_us) {
    return exploreplan_need(exploreplan_read_book(view), time_us, time_us != INT64_MIN);
}

const clockwake_probe exploreplan_clock_probe = {
    .selector = "explore.exploreplan",
    .wake_offset = offsetof(exploreplan_book, wake_s),
    .need = exploreplan_need_view,
};
