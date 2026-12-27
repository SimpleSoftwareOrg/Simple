#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/intake/src/intake_part.h"

bool intake_begin(intake_step *step, const ev_view *view, const ev_head *head, ev_out *out) {
    uint32_t bytes = 0;
    const intake_book *book = intake_read_book(view);
    intake_scratch *scratch = ev_scratch(out, &bytes);
    if (book == NULL || scratch == NULL || bytes < sizeof *scratch) return false;
    memcpy(&scratch->after, book, sizeof scratch->after);
    *step = (intake_step){.view = view, .head = head, .out = out, .after = &scratch->after,
                          .left = 1, .joined = 1, .held = 1};
    return true;
}

ev_bytes intake_tail(const ev_view *view) {
    ev_bytes tail = {0};
    tail.bytes = ev_view_tail(view, &tail.len);
    return tail;
}

void intake_put_tail(ev_out *out, unsigned char *place, ev_bytes tail) {
    if (place == NULL) return;
    if (tail.len != 0) memcpy(place, tail.bytes, tail.len);
    ev_commit(out);
}

void intake_answer(intake_step *step, uint64_t answer_to, const intake_place *place) {
    landing_answered event = {.about = step->head->seq, .answer_to = answer_to, .change = place->change, .version = place->version,
                              .result = place->verdict.result, .why = place->verdict.why};
    if (!intake_is_known(step->after, event.change) && event.result == LANDING_RESULT_REFUSED) {
        event.change = 0;
        event.version = 0;
    }
    (void)intake_emit_answered(step->out, &event);
    intake_book_on_answered(step->after, step->head, &event);
}

static void join(intake_step *step, const intake_change *row) {
    bool judge = row->trial.protected == LANDING_GUARD_JUDGE || row->trial.protected == LANDING_GUARD_NOT_KNOWN;
    landing_joined event = {.seat = step->after->newest_seat + 1, .change = row->offer.change, .version = row->offer.version,
                            .project = row->offer.project, .class = row->yes.class, .alone = judge ? 1 : 0};
    if (row->seat != 0) {
        event.seat = row->seat;
        event.alone = row->alone;
    }
    step->joined--;
    (void)intake_emit_joined(step->out, &event);
    intake_book_on_joined(step->after, step->head, &event);
}

static void hold(intake_step *step, const intake_change *row) {
    landing_held event = {.seat = row->seat, .change = row->offer.change, .version = row->offer.version,
                          .project = row->offer.project, .why = intake_wanted_hold(step->after, row)};
    step->held--;
    (void)intake_emit_held(step->out, &event);
    intake_book_on_held(step->after, step->head, &event);
}

static bool costs_a_try(uint8_t why) {
    return why >= LANDING_LEFT_RED && why <= LANDING_LEFT_UNSTEADY;
}

void intake_leave(intake_step *step, const intake_change *row, landing_left *event, ev_bytes paths) {
    event->item = row->offer.item;
    event->change = row->offer.change;
    event->version = row->offer.version;
    event->seat = row->seat;
    event->project = row->offer.project;
    event->id_bytes = row->offer.id_bytes;
    event->costs = costs_a_try(event->why) ? 1 : 0;
    step->left--;
    intake_put_tail(step->out, intake_emit_left(step->out, event, paths.len), paths);
    intake_book_on_left(step->after, step->head, event);
}

static void send_away(intake_step *step, const intake_change *row) {
    landing_left event = {.why = row->goes.why, .person = row->goes.person, .refusal = row->goes.refusal};
    if (step->said != NULL && (event.why == LANDING_LEFT_REFUSED || event.why == LANDING_LEFT_NOT_HERE)) {
        memcpy(event.proof, step->said->output, sizeof event.proof);
        event.proof_bytes = step->said->output_bytes;
    }
    intake_leave(step, row, &event, (ev_bytes){0});
}

void intake_settle(intake_step *step, uint32_t change) {
    const intake_change *row = intake_find(step->after, change);
    if (row == NULL || intake_is_open(step->after, row)) return;
    if (row->goes.why != 0) {
        if (step->left != 0) send_away(step, row);
        return;
    }
    bool joins = row->seat == 0 ? intake_may_join(step->after, row) : row->seat_class != row->yes.class;
    if (joins && step->joined != 0) join(step, row);
    if (step->held != 0 && row->held_why != intake_wanted_hold(step->after, row)) hold(step, row);
}

void intake_settle_all(intake_step *step, uint32_t project) {
    const intake_change *row = intake_next(step->after, 0);
    while (row != NULL) {
        uint32_t change = row->offer.change;
        if (project == 0 || row->offer.project == project) intake_settle(step, change);
        row = intake_next(step->after, change);
    }
}

void intake_want_trial(const intake_step *step, uint32_t change) {
    const intake_change *row = intake_find(step->after, change);
    const intake_latest *latest = row == NULL ? NULL : intake_latest_of(step->after, row->offer.project);
    if (latest == NULL || latest->landing == 0) return;
    landing_fit_wanted event = {.on_landing = latest->landing, .changes = 1, .what = LANDING_FIT_TREES, .id_bytes = latest->id_bytes};
    landing_fit_row one = {.change = row->offer.change, .version = row->offer.version};
    ev_bytes rows = {.bytes = (const unsigned char *)&one, .len = sizeof one};
    memcpy(event.on_commit, latest->commit, sizeof event.on_commit);
    memcpy(one.commit, row->offer.commit, sizeof one.commit);
    intake_put_tail(step->out, intake_emit_fit_wanted(step->out, &event, rows.len), rows);
    intake_book_on_fit_wanted(step->after, step->head, &event, rows);
}

static uint32_t rank_of(const intake_book *book, const intake_change *row) {
    return intake_is_among(book, row, 1) ? 0 : 1;
}

static uint32_t first_to_try(const intake_step *step) {
    const intake_change *best = NULL;
    uint32_t least = 0;
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        const intake_change *row = &step->after->changes[index];
        if (!intake_wants_trial(step->after, row, step->head->time_us)) continue;
        uint32_t rank = rank_of(step->after, row);
        if (best != NULL && (rank > least || (rank == least && row->offer.change >= best->offer.change))) continue;
        best = row;
        least = rank;
    }
    return best == NULL ? 0 : best->offer.change;
}

void intake_want_trials(const intake_step *step) {
    for (uint32_t count = 0; count < INTAKE_STEP_FEW; count++) {
        uint32_t change = first_to_try(step);
        if (change == 0) return;
        intake_want_trial(step, change);
    }
}

void intake_wake_later(const intake_step *step) {
    const intake_book *before = intake_read_book(step->view);
    (void)clockwake_after_step(step->out, ev_view_kind(step->view, INTAKE_BIND_CLOCK_WAKE), intake_need(step->after, step->head->time_us),
                               before == NULL ? 0 : before->wake_s);
}
