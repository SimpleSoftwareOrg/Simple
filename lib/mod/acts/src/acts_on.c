#include <stddef.h>

#include "lib/mod/acts/src/acts_glue.h"
#include "lib/mod/acts/src/acts_inner.h"

static acts_waiting *copy_of_waiting(const ev_view *view, ev_out *out) {
    const acts_waiting *waiting = acts_read_waiting(view);
    uint32_t bytes = 0;
    acts_waiting *copy = ev_scratch(out, &bytes);
    if (waiting == NULL || copy == NULL || bytes < sizeof *copy) return NULL;
    *copy = *waiting;
    return copy;
}

static void ask_for_clock(const ev_view *view, const ev_head *head, const acts_waiting *after, ev_out *out) {
    const acts_clock *clock = acts_read_clock(view);
    if (clock == NULL) return;
    (void)clockwake_after_step(out, ACTS_SLOT_WAKE, acts_need(after, head->time_us), clock->wake_s);
}

void acts_on_asked(const ev_view *view, const ev_head *head, const acts_asked *event, ev_out *out) {
    acts_ended ended = {.act = head->seq, .reference = event->reference, .asking_part = event->asking_part};
    acts_waiting *after = copy_of_waiting(view, out);
    acts_asking answer;
    ev_bytes tail = {.bytes = NULL};
    if (after == NULL) return;
    answer = acts_may_ask(after, event, head->time_us);
    if (answer == ACTS_IS_KNOWN) return;
    if (answer != ACTS_IS_NEW) {
        ended.how = answer == ACTS_CAME_TOO_LATE ? ACTS_LATE : ACTS_REFUSED;
        (void)acts_emit_ended(out, &ended);
        return;
    }
    tail.bytes = ev_view_tail(view, &tail.len);
    acts_waiting_on_asked(after, head, event, tail);
    ask_for_clock(view, head, after, out);
}

static bool end_row(acts_waiting *waiting, const acts_open *row, uint8_t how, ev_out *out) {
    acts_ended ended = {.act = row->act, .reference = row->reference, .how = how, .asking_part = row->asking_part};
    if (!acts_emit_ended(out, &ended)) return false;
    acts_drop(waiting, ended.act);
    return true;
}

static uint8_t end_after_yes(const ev_view *view, const acts_open *row, const acts_agreed *event, acts_answer fits) {
    acts_rights rights = {.members = acts_read_members(view), .teams = acts_read_teams(view), .keys = acts_read_keys(view)};
    if (fits == ACTS_IS_OVER) return ACTS_LATE;
    if (fits != ACTS_COUNTS || rights.members == NULL || rights.teams == NULL || rights.keys == NULL) return ACTS_REFUSED;
    return acts_yes_allowed(&rights, row, event) == ACTS_COUNTS ? 0u : ACTS_REFUSED;
}

void acts_on_agreed(const ev_view *view, const ev_head *head, const acts_agreed *event, ev_out *out) {
    acts_waiting *after = copy_of_waiting(view, out);
    acts_answer fits;
    uint8_t how;
    if (after == NULL) return;
    fits = acts_yes_fits(after, event, head->time_us);
    if (fits == ACTS_NOT_OPEN || fits == ACTS_OTHER_QUESTION || fits == ACTS_HAS_ITS_YES) return;
    how = end_after_yes(view, acts_of(after, event->act), event, fits);
    acts_waiting_on_agreed(after, head, event);
    if (how != 0u && !end_row(after, acts_of(after, event->act), how, out)) return;
    ask_for_clock(view, head, after, out);
}

static void end_late(acts_waiting *waiting, int64_t now_us, ev_out *out) {
    uint32_t place = 0;
    while (place < acts_held(waiting)) {
        const acts_open *row = &waiting->rows[place];
        if (now_us < acts_end_of(row)) {
            place++;
            continue;
        }
        if (!end_row(waiting, row, ACTS_LATE, out)) return;
    }
}

void acts_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    acts_waiting *after = copy_of_waiting(view, out);
    if (after == NULL) return;
    if (ev_time_known(head)) end_late(after, head->time_us, out);
    (void)clockwake_after_tick(out, ACTS_SLOT_WAKE, acts_need(after, head->time_us), event);
}
