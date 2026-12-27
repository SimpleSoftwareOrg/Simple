#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/order/src/order_part.h"

order_seen order_look(const ev_view *view, int64_t time_us) {
    return (order_seen){.book = order_read_book(view), .intake = order_read_intake(view), .projects = order_read_projects(view),
                        .homes = order_read_homes(view), .time_us = time_us};
}

bool order_begin(order_step *step, const ev_view *view, const ev_head *head, ev_out *out) {
    uint32_t bytes = 0;
    order_seen seen = order_look(view, head->time_us);
    order_scratch *scratch = ev_scratch(out, &bytes);
    if (seen.book == NULL || seen.intake == NULL || scratch == NULL || bytes < sizeof *scratch) return false;
    memcpy(&scratch->after, seen.book, sizeof scratch->after);
    seen.book = &scratch->after;
    *step = (order_step){.view = view, .head = head, .out = out, .scratch = scratch, .after = &scratch->after, .seen = seen};
    return true;
}

bool order_put_tail(ev_out *out, unsigned char *place, ev_bytes tail) {
    if (place == NULL) return false;
    if (tail.len != 0) memcpy(place, tail.bytes, tail.len);
    ev_commit(out);
    return true;
}

void order_wake_later(const order_step *step) {
    const order_book *before = order_read_book(step->view);
    (void)clockwake_after_step(step->out, ev_view_kind(step->view, ORDER_BIND_CLOCK_WAKE), order_need(&step->seen), before->wake_s);
}

bool order_digest_set(const uint8_t digest[LANDING_DIGEST_BYTES]) {
    uint32_t together = 0;
    for (uint32_t index = 0; index < LANDING_DIGEST_BYTES; index++) together |= digest[index];
    return together != 0;
}

bool order_drop(const order_step *step, const order_line *line) {
    landing_dropped event = {.build = line->now.build, .project = line->project, .why = LANDING_DROPPED_NOT_IN_LINE};
    bool wrote = order_emit_dropped(step->out, &event);
    order_book_on_dropped(step->after, step->head, &event);
    return wrote;
}

bool order_want_commit(const order_step *step, const order_line *line) {
    const intake_change *change = intake_find(step->seen.intake, line->now.change);
    if (change == NULL || change->offer.version != line->now.version) return false;
    landing_fit_wanted event = {.landing = line->landing + 1, .on_landing = line->landing, .changes = 1, .what = LANDING_FIT_COMMITS,
                                .id_bytes = line->id_bytes};
    landing_fit_row one = {.change = line->now.change, .version = line->now.version};
    ev_bytes rows = {.bytes = (const unsigned char *)&one, .len = sizeof one};
    memcpy(event.on_commit, line->commit, sizeof event.on_commit);
    memcpy(event.question, line->now.question, sizeof event.question);
    memcpy(one.commit, change->offer.commit, sizeof one.commit);
    bool wrote = order_put_tail(step->out, order_emit_fit_wanted(step->out, &event, rows.len), rows);
    order_book_on_fit_wanted(step->after, step->head, &event, rows);
    return wrote;
}

static void fill_ids(landing_opened *event, const order_line *line) {
    memcpy(event->from_commit, line->commit, sizeof event->from_commit);
    memcpy(event->to_commit, line->now.commit, sizeof event->to_commit);
    memcpy(event->from_tree, line->tree, sizeof event->from_tree);
    memcpy(event->to_tree, line->now.tree, sizeof event->to_tree);
    memcpy(event->question, line->now.question, sizeof event->question);
    memcpy(event->answer, line->now.answer, sizeof event->answer);
}

bool order_open(const order_step *step, const order_line *line) {
    const intake_change *change = intake_find(step->seen.intake, line->now.change);
    if (change == NULL || change->offer.version != line->now.version) return false;
    landing_opened event = {.landing = line->landing + 1, .before = line->landing, .build = line->now.proven,
                            .attempt = step->after->newest_attempt + 1, .project = line->project, .changes = 1,
                            .line = LANDING_LINE_LATEST, .id_bytes = line->id_bytes, .tree_kind = LANDING_TREE_GIT};
    landing_opened_row one = {.item = change->offer.item, .change = line->now.change, .version = line->now.version};
    ev_bytes rows = {.bytes = (const unsigned char *)&one, .len = sizeof one};
    memcpy(one.commit, change->offer.commit, sizeof one.commit);
    fill_ids(&event, line);
    bool wrote = order_put_tail(step->out, order_emit_opened(step->out, &event, rows.len), rows);
    order_book_on_opened(step->after, step->head, &event, rows);
    return wrote;
}

static void fill_proof(landing_left *event, const order_line *line) {
    if (line->now.change != event->change) return;
    memcpy(event->proof, line->now.answer, sizeof event->proof);
    event->proof_bytes = line->now.answer_bytes;
}

bool order_leave(const order_step *step, const order_change *row, landing_left *event, core_str_t name) {
    const order_line *line = order_line_of(step->after, row->project);
    const intake_change *change = intake_find(step->seen.intake, row->change);
    ev_bytes tail = {.bytes = (const unsigned char *)name.ptr, .len = name.len & UINT32_MAX};
    if (line == NULL) return false;
    if (change != NULL) event->item = change->offer.item;
    event->change = row->change;
    event->version = row->version;
    event->seat = row->seat;
    event->project = line->project;
    event->landing = line->landing;
    event->id_bytes = line->id_bytes;
    event->name_bytes = name.len & UINT16_MAX;
    memcpy(event->tree, row->tree, sizeof event->tree);
    fill_proof(event, line);
    bool wrote = order_put_tail(step->out, order_emit_left(step->out, event, tail.len), tail);
    order_book_on_left(step->after, step->head, event);
    return wrote;
}

bool order_say_door(const order_step *step, const landing_door *event) {
    bool wrote = order_emit_door(step->out, event);
    order_book_on_door(step->after, step->head, event);
    return wrote;
}

bool order_shut(const order_step *step, uint32_t project, uint8_t reason) {
    landing_door event = {.project = project, .reason = reason, .state = LANDING_DOOR_BEGINS, .way = LANDING_WAY_SHUT};
    return order_say_door(step, &event);
}

bool order_end_door(const order_step *step, const order_line *line, uint8_t reason) {
    uint32_t others = line->doors & ~((uint32_t)1 << reason);
    landing_door event = {.project = line->project, .reason = reason, .state = LANDING_DOOR_ENDS,
                          .way = others == 0 ? LANDING_WAY_OPEN : LANDING_WAY_SHUT};
    return order_say_door(step, &event);
}
