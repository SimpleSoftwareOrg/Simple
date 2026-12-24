#include <stddef.h>
#include <string.h>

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

static bool end_row(acts_waiting *waiting, const acts_open *row, ev_out *out) {
    acts_ended ended = {.act = row->act, .reference = row->reference, .how = ACTS_LATE, .asking_part = row->asking_part};
    if (!acts_emit_ended(out, &ended)) return false;
    acts_drop(waiting, ended.act);
    return true;
}

static bool end_over(acts_waiting *waiting, int64_t now_us, ev_out *out) {
    const acts_open *row = acts_first_over(waiting, now_us);
    while (row != NULL) {
        if (!end_row(waiting, row, out)) return false;
        row = acts_first_over(waiting, now_us);
    }
    return true;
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
    if (!end_over(after, head->time_us, out)) return;
    tail.bytes = ev_view_tail(view, &tail.len);
    acts_waiting_on_asked(after, head, event, tail);
    ask_for_clock(view, head, after, out);
}

static uint8_t why_not(const ev_view *view, const acts_waiting *waiting, const acts_agreed *event, int64_t now_us) {
    acts_rights rights = {.members = acts_read_members(view), .teams = acts_read_teams(view), .keys = acts_read_keys(view)};
    acts_answer fits = acts_yes_fits(waiting, event, now_us);
    if (fits == ACTS_NOT_OPEN) return ACTS_WHY_NO_SUCH_ACT;
    if (fits == ACTS_OTHER_QUESTION) return ACTS_WHY_OTHER_QUESTION;
    if (fits == ACTS_HAS_ITS_YES) return ACTS_WHY_AGREED_ALREADY;
    if (fits == ACTS_TIME_UNKNOWN) return ACTS_WHY_NO_TIME;
    if (fits == ACTS_IS_OVER) return ACTS_WHY_OVER;
    if (rights.members == NULL || rights.teams == NULL || rights.keys == NULL) return ACTS_WHY_NO_RIGHT;
    return acts_yes_allowed(&rights, acts_of(waiting, event->act), event) == ACTS_COUNTS ? 0u : ACTS_WHY_NO_RIGHT;
}

static acts_accepted yes_to(const acts_open *row, const acts_agreed *event, const ev_head *head) {
    acts_accepted accepted = {.until_us = acts_end_agreed(head->time_us), .act = row->act, .reference = row->reference,
                              .asker = row->asker, .whose = row->whose, .person = event->person, .kind = row->kind,
                              .asker_class = row->asker_class, .asking_part = row->asking_part,
                              .agreed = head->seq, .key = event->key};
    memcpy(accepted.subject_digest, row->subject_digest, sizeof accepted.subject_digest);
    return accepted;
}

void acts_on_agreed(const ev_view *view, const ev_head *head, const acts_agreed *event, ev_out *out) {
    acts_not_counted refused = {
        .act = event->act, .reference = event->reference, .person = event->person, .asking_part = event->asking_part};
    acts_waiting *after = copy_of_waiting(view, out);
    acts_accepted accepted;
    if (after == NULL) return;
    refused.why = why_not(view, after, event, head->time_us);
    if (refused.why != 0u) {
        (void)acts_emit_not_counted(out, &refused);
        return;
    }
    accepted = yes_to(acts_of(after, event->act), event, head);
    if (!acts_emit_accepted(out, &accepted)) return;
    acts_waiting_on_accepted(after, head, &accepted);
    ask_for_clock(view, head, after, out);
}

void acts_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    acts_waiting *after = copy_of_waiting(view, out);
    if (after == NULL || !end_over(after, head->time_us, out)) return;
    (void)clockwake_after_tick(out, ACTS_SLOT_WAKE, acts_need(after, head->time_us), event);
}
