#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/intake/src/intake_part.h"

static void offer(const intake_step *step, const landing_brought *from, const intake_place *place, ev_bytes folders) {
    landing_offered event = {.item = from->item, .run = from->run, .brought = step->head->seq, .word = from->word,
                             .project = from->project, .change = place->change, .version = place->version, .person = from->person,
                             .takes_back = from->takes_back, .folders_bytes = from->folders_bytes, .word_kind = from->word_kind,
                             .folders = from->folders, .class = from->class, .source = from->source,
                             .id_bytes = from->id_bytes, .tree_kind = from->tree_kind};
    memcpy(event.commit, from->commit, sizeof event.commit);
    memcpy(event.tree, from->tree, sizeof event.tree);
    intake_put_tail(step->out, intake_emit_offered(step->out, &event, folders.len), folders);
}

static void replace(intake_step *step, uint32_t change) {
    landing_left event = {.why = LANDING_LEFT_NEW_VERSION};
    const intake_change *row = intake_find(step->after, change);
    if (row != NULL) intake_leave(step, row, &event, (ev_bytes){0});
}

void intake_on_brought(const ev_view *view, const ev_head *head, const landing_brought *event, ev_out *out) {
    intake_step step;
    intake_place place = {.verdict = {.result = LANDING_RESULT_REFUSED, .why = LANDING_REFUSED_NO_CHANGE}};
    ev_bytes folders = intake_tail(view);
    if (!intake_begin(&step, view, head, out)) return;
    if (intake_sound(&landing_brought_entry, event, sizeof *event, folders)) place = intake_judge_brought(step.after, event);
    if (place.verdict.result == LANDING_RESULT_TAKEN) {
        if (place.replaces) replace(&step, place.change);
        offer(&step, event, &place, folders);
    }
    intake_answer(&step, event->answer_to, &place);
}

void intake_on_offered(const ev_view *view, const ev_head *head, const landing_offered *event, ev_out *out) {
    intake_step step;
    if (!intake_begin(&step, view, head, out)) return;
    intake_book_on_offered(step.after, head, event);
    intake_want_trial(&step, event->change);
    intake_wake_later(&step);
}

static intake_place about(intake_verdict verdict, uint32_t change, uint32_t version) {
    if (change == 0 || version == 0) return (intake_place){.verdict = verdict};
    return (intake_place){.change = change, .version = version, .verdict = verdict};
}

void intake_on_agreed(const ev_view *view, const ev_head *head, const landing_agreed *event, ev_out *out) {
    intake_step step;
    if (!intake_begin(&step, view, head, out)) return;
    intake_place place = about(intake_judge_agreed(step.after, head, event), event->change, event->version);
    intake_book_on_agreed(step.after, head, event);
    intake_answer(&step, event->answer_to, &place);
    if (place.verdict.result != LANDING_RESULT_TAKEN) return;
    intake_settle(&step, event->change);
    intake_wake_later(&step);
}

void intake_on_not_agreed(const ev_view *view, const ev_head *head, const landing_not_agreed *event, ev_out *out) {
    intake_step step;
    if (!intake_begin(&step, view, head, out)) return;
    intake_place place = about(intake_judge_not_agreed(step.after, event), event->change, event->version);
    intake_book_on_not_agreed(step.after, head, event);
    intake_answer(&step, event->answer_to, &place);
    if (place.verdict.result == LANDING_RESULT_TAKEN) intake_settle(&step, event->change);
    intake_wake_later(&step);
}

void intake_on_wished(const ev_view *view, const ev_head *head, const landing_wished *event, ev_out *out) {
    intake_step step;
    if (event->what == LANDING_WISH_STOP || event->what == LANDING_WISH_OPEN || !intake_begin(&step, view, head, out)) return;
    intake_place place = about(intake_judge_wished(step.after, event), event->change, event->version);
    intake_book_on_wished(step.after, head, event);
    intake_answer(&step, event->answer_to, &place);
    if (place.verdict.result == LANDING_RESULT_TAKEN) intake_settle(&step, event->change);
    intake_wake_later(&step);
}

static bool sent_by_another(uint8_t why) {
    if (why >= LANDING_LEFT_PROTECTED && why <= LANDING_LEFT_NO_MOVE) return true;
    return why == LANDING_LEFT_RED || why == LANDING_LEFT_RED_TOGETHER || why == LANDING_LEFT_SLOW || why == LANDING_LEFT_UNSTEADY;
}

void intake_on_left(const ev_view *view, const ev_head *head, const landing_left *event, ev_out *out) {
    intake_step step;
    if (!sent_by_another(event->why) || !intake_begin(&step, view, head, out)) return;
    intake_book_on_left(step.after, head, event);
    intake_wake_later(&step);
}

static void send_back(intake_step *step, const intake_change *row, const landing_fitted *event, ev_bytes tail) {
    landing_left left = {.why = LANDING_LEFT_NOT_HERE};
    ev_bytes paths = {.bytes = tail.bytes, .len = event->paths_bytes};
    if (event->result == LANDING_FITTED_NOT_HERE) {
        intake_leave(step, row, &left, (ev_bytes){0});
        return;
    }
    left.why = LANDING_LEFT_NO_FIT;
    left.landing = event->on_landing;
    left.paths_bytes = event->paths_bytes;
    left.more_paths = event->more_paths;
    memcpy(left.tree, intake_latest_of(step->after, row->offer.project)->tree, sizeof left.tree);
    intake_leave(step, row, &left, paths);
}

static bool goes_back(const intake_step *step, const intake_change *row) {
    if (intake_is_open(step->after, row) || row->goes.why != 0) return false;
    return intake_trial_counts(step->after, row) && !intake_fits(row);
}

void intake_on_fitted(const ev_view *view, const ev_head *head, const landing_fitted *event, ev_out *out) {
    intake_step step;
    if (!intake_begin(&step, view, head, out)) return;
    const intake_change *row = intake_row(step.after, event->change, event->version);
    if (row == NULL || event->paths_bytes > intake_tail(view).len) return;
    intake_book_on_fitted(step.after, head, event);
    if (row->trial.result == event->result && goes_back(&step, row)) send_back(&step, row, event, intake_tail(view));
    else intake_settle(&step, event->change);
    intake_wake_later(&step);
}

void intake_on_said(const ev_view *view, const ev_head *head, const landing_said *event, ev_out *out) {
    intake_step step;
    if (!intake_begin(&step, view, head, out)) return;
    uint32_t project = intake_project_of_order(step.after, event->order);
    intake_book_on_said(step.after, head, event);
    if (project == 0 || intake_latest_of(step.after, project)->open != 0) return;
    step.said = event;
    step.left = INTAKE_STEP_MANY;
    step.joined = INTAKE_STEP_FEW;
    step.held = INTAKE_STEP_FEW;
    intake_settle_all(&step, project);
    intake_wake_later(&step);
}

void intake_on_landed(const ev_view *view, const ev_head *head, const landing_landed *event, ev_out *out) {
    intake_step step;
    if (!intake_begin(&step, view, head, out)) return;
    intake_book_on_landed(step.after, head, event);
    step.left = INTAKE_STEP_FEW;
    step.joined = INTAKE_STEP_FEW;
    step.held = INTAKE_STEP_FEW;
    intake_settle_all(&step, event->project);
    intake_want_trials(&step);
    intake_wake_later(&step);
}

void intake_on_moved_outside(const ev_view *view, const ev_head *head, const landing_moved_outside *event, ev_out *out) {
    intake_step step;
    if (!intake_begin(&step, view, head, out)) return;
    intake_book_on_moved_outside(step.after, head, event);
    intake_wake_later(&step);
}

void intake_on_door(const ev_view *view, const ev_head *head, const landing_door *event, ev_out *out) {
    intake_step step;
    if (!intake_begin(&step, view, head, out)) return;
    intake_book_on_door(step.after, head, event);
    intake_wake_later(&step);
}

void intake_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    intake_step step;
    if (!intake_begin(&step, view, head, out)) return;
    intake_book_on_clock_tick(step.after, head, event);
    step.left = INTAKE_STEP_FEW;
    step.joined = INTAKE_STEP_FEW;
    step.held = INTAKE_STEP_FEW;
    intake_settle_all(&step, 0);
    intake_want_trials(&step);
    (void)clockwake_after_tick(out, ev_view_kind(view, INTAKE_BIND_CLOCK_WAKE), intake_need(step.after, head->time_us), event);
}

void intake_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    intake_step step;
    if (!intake_begin(&step, view, head, out)) return;
    intake_book_on_started(step.after, head, event);
    (void)clockwake_after_start(out, ev_view_kind(view, INTAKE_BIND_CLOCK_WAKE), intake_need(step.after, head->time_us));
}
