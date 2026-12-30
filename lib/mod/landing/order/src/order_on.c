#include <string.h>

#include "lib/mod/landing/order/src/order_part.h"

static void close_or_open(const order_step *step, const landing_wished *event, uint32_t project) {
    bool stops = event->what == LANDING_WISH_STOP;
    landing_door door = {.wish = step->head->seq, .project = project, .person = event->person, .way = LANDING_WAY_SHUT,
                         .reason = stops ? LANDING_REASON_STOPPED : event->reason,
                         .state = stops ? LANDING_DOOR_BEGINS : LANDING_DOOR_ENDS};
    uint32_t bit = (uint32_t)1 << door.reason;
    const order_line *line = order_line_of(step->after, project);
    if (!stops && (line->doors & ~bit) == 0) door.way = LANDING_WAY_OPEN;
    order_say_door(step, &door);
}

static uint32_t change_doors(const order_step *step, const landing_wished *event) {
    uint32_t reason = event->what == LANDING_WISH_STOP ? LANDING_REASON_STOPPED : event->reason;
    uint32_t changed = 0;
    for (uint32_t index = 0; index < ORDER_PROJECTS && reason < ORDER_DOOR_BITS; index++) {
        const order_line *line = &step->after->lines[index];
        bool shut = (line->doors >> reason & 1u) != 0;
        if (line->project == 0 || shut == (event->what == LANDING_WISH_STOP)) continue;
        close_or_open(step, event, line->project);
        changed++;
    }
    return changed;
}

void order_on_wished(const ev_view *view, const ev_head *head, const landing_wished *event, ev_out *out) {
    order_step step;
    if (event->what != LANDING_WISH_STOP && event->what != LANDING_WISH_OPEN) return;
    if (!order_begin(&step, view, head, out)) return;
    uint32_t changed = change_doors(&step, event);
    landing_answered answer = {.about = head->seq, .answer_to = event->answer_to,
                               .result = changed != 0 ? LANDING_RESULT_TAKEN : LANDING_RESULT_TAKEN_ALREADY};
    order_emit_answered(out, &answer);
    order_wake_later(&step);
}

void order_on_offered(const ev_view *view, const ev_head *head, const landing_offered *event, ev_out *out) {
    order_step step;
    if (!order_begin(&step, view, head, out)) return;
    order_book_on_offered(step.after, head, event);
    order_wake_later(&step);
}

void order_on_joined(const ev_view *view, const ev_head *head, const landing_joined *event, ev_out *out) {
    order_step step;
    if (!order_begin(&step, view, head, out)) return;
    order_book_on_joined(step.after, head, event);
    order_wake_later(&step);
}

void order_on_held(const ev_view *view, const ev_head *head, const landing_held *event, ev_out *out) {
    order_step step;
    if (!order_begin(&step, view, head, out)) return;
    order_book_on_held(step.after, head, event);
    order_wake_later(&step);
}

void order_on_left(const ev_view *view, const ev_head *head, const landing_left *event, ev_out *out) {
    order_step step;
    if (!order_begin(&step, view, head, out)) return;
    order_book_on_left(step.after, head, event);
    order_wake_later(&step);
}

static ev_bytes tail_of(const ev_view *view) {
    ev_bytes tail = {0};
    tail.bytes = ev_view_tail(view, &tail.len);
    return tail;
}

void order_on_fit_wanted(const ev_view *view, const ev_head *head, const landing_fit_wanted *event, ev_out *out) {
    order_step step;
    if (!order_begin(&step, view, head, out)) return;
    order_book_on_fit_wanted(step.after, head, event, tail_of(view));
    order_wake_later(&step);
}

void order_on_fitted(const ev_view *view, const ev_head *head, const landing_fitted *event, ev_out *out) {
    order_step step;
    if (!order_begin(&step, view, head, out)) return;
    order_book_on_fitted(step.after, head, event);
    order_wake_later(&step);
}

void order_on_answer_came(const ev_view *view, const ev_head *head, const landing_answer_came *event, ev_out *out) {
    order_step step;
    if (!order_begin(&step, view, head, out)) return;
    const order_line *line = order_line_of_build(step.after, event->build);
    if (line != NULL) order_take_answer(&step, line, event);
    order_wake_later(&step);
}

static uint8_t doubt_of(const order_try *now, const landing_said *event) {
    if (order_digest_set(event->commit) && memcmp(event->commit, now->commit, sizeof now->commit) != 0) return LANDING_REASON_OTHER_WRITER;
    if (order_digest_set(event->tree) && memcmp(event->tree, now->tree, sizeof now->tree) != 0) return LANDING_REASON_WRONG_TREE;
    return LANDING_REASON_NONE;
}

static void land(const order_step *step, const order_line *line, const landing_said *event) {
    landing_landed landed = {.opened = event->order, .landing = line->now.landing, .attempt = event->attempt, .project = line->project,
                             .changes = 1, .id_bytes = line->id_bytes, .tree_kind = LANDING_TREE_GIT};
    uint8_t doubt = doubt_of(&line->now, event);
    memcpy(landed.commit, line->now.commit, sizeof landed.commit);
    memcpy(landed.tree, line->now.tree, sizeof landed.tree);
    order_emit_landed(step->out, &landed);
    order_book_on_landed(step->after, step->head, &landed);
    if (doubt != LANDING_REASON_NONE) order_shut(step, line->project, doubt);
}

static void take_word(const order_step *step, const landing_said *event) {
    const order_line *line = order_line_of_wanted(step->after, event->order);
    if (event->program != LANDING_PROGRAM_MOVE || line == NULL || !order_is_moving(&line->now)) return;
    order_book_on_said(step->after, step->head, event);
    if (event->result == LANDING_SAID_DONE || event->result == LANDING_SAID_WAS_DONE) land(step, line, event);
    if (event->result == LANDING_SAID_MOVED_BY_OTHER) order_shut(step, line->project, LANDING_REASON_OTHER_WRITER);
    if (event->result == LANDING_SAID_STOP_THE_LINE) order_shut(step, line->project, LANDING_REASON_OLD_NUMBER);
}

void order_on_said(const ev_view *view, const ev_head *head, const landing_said *event, ev_out *out) {
    order_step step;
    if (!order_begin(&step, view, head, out)) return;
    take_word(&step, event);
    order_wake_later(&step);
}

void order_on_landed(const ev_view *view, const ev_head *head, const landing_landed *event, ev_out *out) {
    order_step step;
    if (!order_begin(&step, view, head, out)) return;
    order_book_on_landed(step.after, head, event);
    order_wake_later(&step);
}

void order_on_moved_outside(const ev_view *view, const ev_head *head, const landing_moved_outside *event, ev_out *out) {
    order_step step;
    if (!order_begin(&step, view, head, out)) return;
    order_book_on_moved_outside(step.after, head, event);
    order_wake_later(&step);
}

static uint8_t why_it_ends(const order_try *now) {
    if (now->unproven != 0) return LANDING_LEFT_NO_PROOF;
    return now->moves >= ORDER_MOVES_MOST ? LANDING_LEFT_NO_MOVE : LANDING_LEFT_NO_ANSWER;
}

static bool give_back(const order_step *step, const order_line *line) {
    landing_left event = {.why = why_it_ends(&line->now)};
    const order_change *row = order_change_of(step->after, line->now.change);
    if (row == NULL) return false;
    order_leave(step, row, &event, (core_str_t){NULL, 0});
    return true;
}

static bool send_away(const order_step *step, const order_line *line) {
    landing_left event = {.why = LANDING_LEFT_PROTECTED};
    const order_change *row = order_front(step->after, line->project);
    if (row == NULL) return false;
    order_leave(step, row, &event, (core_str_t){NULL, 0});
    return true;
}

static bool ask_build(const order_step *step, const order_line *line) {
    order_ask_build(step, line, (core_str_t){line->now.text, line->now.text_bytes});
    return true;
}

static bool stop_line(const order_step *step, const order_line *line) {
    order_shut(step, line->project, LANDING_REASON_STOPPED);
    return true;
}

static bool tell_silence(const order_step *step, const order_line *line) {
    order_tell_silence(step, line);
    return true;
}

static bool turn_door(const order_step *step, const order_line *line) {
    uint8_t reason = order_door_to_turn(&step->seen, line);
    if (order_is_shut(line, reason)) order_end_door(step, line, reason);
    else order_shut(step, line->project, reason);
    return true;
}

static bool (*const acts[])(const order_step *step, const order_line *line) = {
    [ORDER_DROPS] = order_drop, [ORDER_ASKS_LISTS] = order_ask_lists, [ORDER_ASKS_BUILD] = ask_build,
    [ORDER_TELLS_SILENCE] = tell_silence, [ORDER_WANTS_COMMIT] = order_want_commit, [ORDER_ASKS_HOSTED] = order_ask_hosted,
    [ORDER_OPENS] = order_open, [ORDER_GIVES_BACK] = give_back, [ORDER_SENDS_AWAY] = send_away, [ORDER_SHUTS] = stop_line,
    [ORDER_TURNS_THE_DOOR] = turn_door,
};

static bool do_next(const order_step *step, const order_line *line) {
    order_act act = order_next(&step->seen, line);
    return act != ORDER_DOES_NOTHING && acts[act](step, line);
}

void order_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    order_step step;
    uint32_t done = 0;
    if (!order_begin(&step, view, head, out)) return;
    order_book_on_clock_tick(step.after, head, event);
    for (uint32_t index = 0; index < ORDER_PROJECTS && done < ORDER_STEP_MANY; index++) {
        if (step.after->lines[index].project != 0 && do_next(&step, &step.after->lines[index])) done++;
    }
    clockwake_after_tick(out, ev_view_kind(view, ORDER_BIND_CLOCK_WAKE), order_need(&step.seen), event);
}

void order_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    order_step step;
    if (!order_begin(&step, view, head, out)) return;
    order_book_on_started(step.after, head, event);
    clockwake_after_start(out, ev_view_kind(view, ORDER_BIND_CLOCK_WAKE), order_need(&step.seen));
}
