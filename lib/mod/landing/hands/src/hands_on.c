#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/hands/src/hands_part.h"

typedef bool (*hands_way)(const hands_step *step, const hands_order *row, uint32_t at_s);

static ev_bytes tail_of(const ev_view *view) {
    ev_bytes tail = {0};
    tail.bytes = ev_view_tail(view, &tail.len);
    return tail;
}

void hands_on_fit_wanted(const ev_view *view, const ev_head *head, const landing_fit_wanted *event, ev_out *out) {
    hands_step step;
    core_str_t text;
    ev_bytes tail = tail_of(view);
    if (!hands_begin(&step, view, head, out)) return;
    hands_desk_on_fit_wanted(step.after, head, event, tail);
    hands_desk_belongs(step.after, head->seq, hands_project_of_rows(step.book, event, tail));
    if (hands_write_fit(&step, event, tail, &text)) hands_send_text(&step, hands_find(step.after, head->seq), text);
    hands_wake_later(&step);
}

static void say_move(const hands_step *step, const hands_order *row, uint8_t result) {
    landing_said said = hands_said_of(row, result);
    hands_say_said(step, &said);
}

void hands_on_opened(const ev_view *view, const ev_head *head, const landing_opened *event, ev_out *out) {
    hands_step step;
    core_str_t text;
    ev_bytes tail = tail_of(view);
    if (!hands_begin(&step, view, head, out)) return;
    hands_desk_on_opened(step.after, head, event, tail);
    const hands_order *row = hands_find(step.after, head->seq);
    if (row == NULL) {
        hands_fill_move(&step.scratch->told, head, event, tail);
        say_move(&step, &step.scratch->told, LANDING_SAID_NOT_DONE);
        return;
    }
    if (hands_write_move(&step, event, tail, &text)) hands_send_text(&step, row, text);
    hands_wake_later(&step);
}

void hands_on_blob_stored(const ev_view *view, const ev_head *head, const io_blob_stored *event, ev_out *out) {
    hands_step step;
    const hands_book *book = hands_read_book(view);
    if (book == NULL || hands_find(&book->desk, event->stream) == NULL || !hands_begin(&step, view, head, out)) return;
    hands_desk_on_blob_stored(step.after, head, event);
    hands_start_next(&step, hands_find(step.after, event->stream)->project);
    hands_wake_later(&step);
}

static void end_run(const ev_view *view, const ev_head *head, const hands_end *end, ev_out *out) {
    hands_step step;
    if (!hands_begin(&step, view, head, out)) return;
    hands_end_run(&step, end);
}

void hands_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out) {
    hands_end end = {.run_id = event->run_id, .ran_us = event->wall_time_us, .chunks = event->stdout_chunks,
                     .cut = event->output_truncated & (PROC_CUT_STDOUT | PROC_LOST_STDOUT), .exit_code = event->exit_code,
                     .how = event->term_kind == PROC_TERM_EXITED ? LANDING_RUN_ENDED : LANDING_RUN_SIGNAL};
    end_run(view, head, &end, out);
}

void hands_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out) {
    hands_end end = {.run_id = event->run_id, .ran_us = event->wall_time_us, .chunks = event->stdout_chunks, .how = LANDING_RUN_SIGNAL};
    end_run(view, head, &end, out);
}

void hands_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out) {
    hands_end end = {.run_id = event->run_id, .ran_us = event->wall_time_us, .chunks = event->stdout_chunks, .how = LANDING_RUN_TIME_OVER};
    end_run(view, head, &end, out);
}

void hands_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out) {
    hands_end end = {.run_id = event->run_id, .cut = 1, .how = LANDING_RUN_NOT_KNOWN};
    end_run(view, head, &end, out);
}

void hands_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out) {
    hands_end end = {.run_id = event->run_id, .how = LANDING_RUN_NOT_STARTED};
    end_run(view, head, &end, out);
}

static bool is_whole(const hands_step *step, const landing_run_over *event, const hands_order *row) {
    landorder *order = &step->scratch->order;
    landorder_form form = row->form == HANDS_FIT ? LANDORDER_FORM_FITTED : LANDORDER_FORM_MOVED;
    char name[HANDS_NAME_BYTES];
    uint32_t bytes = 0;
    if (event->how != LANDING_RUN_ENDED || event->cut != 0 || event->output_bytes == 0) return false;
    const unsigned char *output = ev_view_blob(step->view, event->output, &bytes);
    if (output == NULL || bytes != event->output_bytes) return false;
    if (landorder_read(order, form, (core_str_t){(const char *)output, bytes}).fault != LANDORDER_FINE) return false;
    core_str_t said = form == LANDORDER_FORM_FITTED ? order->content.fitted.order : order->content.moved.order;
    return core_str_eq(said, hands_hex(name, event->order_digest, LANDING_DIGEST_BYTES));
}

static void tell(const hands_step *step, const landing_run_over *event, const hands_order *row) {
    const landorder *order = &step->scratch->order;
    bool whole = is_whole(step, event, row);
    if (row->form == HANDS_FIT) {
        if (!whole || !hands_tell_fitted(step, row, &order->content.fitted)) hands_fit_not_known(step, row);
        return;
    }
    if (whole && hands_tell_moved(step, row, event, &order->content.moved)) return;
    bool never_ran = event->how == LANDING_RUN_NOT_STARTED && row->tries == 1;
    landing_said said = hands_said_of(row, never_ran ? LANDING_SAID_NOT_DONE : LANDING_SAID_NOT_KNOWN);
    said.output_bytes = event->output_bytes;
    memcpy(said.output, event->output, sizeof said.output);
    hands_say_said(step, &said);
}

void hands_on_run_over(const ev_view *view, const ev_head *head, const landing_run_over *event, ev_out *out) {
    hands_step step;
    if (!hands_begin(&step, view, head, out)) return;
    hands_desk_on_run_over(step.after, head, event);
    const hands_order *row = hands_find(step.after, event->order);
    if (row == NULL || row->state != HANDS_HAS_ENDED || row->tries != event->try) return;
    uint32_t project = row->project;
    tell(&step, event, row);
    hands_start_next(&step, project);
    hands_wake_later(&step);
}

static void give_up(const hands_step *step, const hands_order *row) {
    if (row->form == HANDS_FIT) {
        hands_fit_not_known(step, row);
        return;
    }
    bool never_ran = row->tries == 1 && row->state != HANDS_HAS_ENDED;
    say_move(step, row, never_ran ? LANDING_SAID_NOT_DONE : LANDING_SAID_NOT_KNOWN);
}

static void say_it_hangs(const hands_step *step, const hands_order *row) {
    landing_run_over event = {.order = row->order, .try = row->tries, .how = LANDING_RUN_HANGS};
    memcpy(event.order_digest, row->digest, sizeof event.order_digest);
    if (hands_emit_run_over(step->out, &event)) hands_desk_on_run_over(step->after, step->head, &event);
}

static bool end_it(const hands_step *step, const hands_order *row, uint32_t at_s) {
    if (row->state == HANDS_RUNS && row->seen_at_s == hands_lost_its_process) {
        hands_end end = {.run_id = row->run_id, .cut = 1, .how = LANDING_RUN_NOT_KNOWN};
        hands_end_run(step, &end);
        return true;
    }
    if (hands_begins_to_hang(row, at_s)) {
        say_it_hangs(step, row);
        return true;
    }
    if (!hands_is_overdue(row, step->head->time_us)) return false;
    give_up(step, row);
    return true;
}

static bool give_up_without_settings(const hands_step *step, const hands_order *row, uint32_t at_s) {
    (void)at_s;
    if (!hands_is_ready(row, step->head->time_us) || hands_settings(step->view, row->project) != NULL) return false;
    give_up(step, row);
    return true;
}

static uint32_t end_rows(const hands_step *step, hands_way way, uint32_t at_s, uint32_t before) {
    uint32_t ended = before;
    for (uint32_t index = 0; index < HANDS_ORDERS && ended < HANDS_ENDS_MOST; index++) {
        if (way(step, &step->after->orders[index], at_s)) ended++;
    }
    return ended;
}

static void end_some(const hands_step *step, uint32_t at_s) {
    uint32_t ended = end_rows(step, end_it, at_s, 0);
    for (uint32_t index = 0; ended < HANDS_ENDS_MOST && step->book->desk.late[index].order != 0; index++) {
        hands_fit_too_late(step, &step->book->desk.late[index]);
        ended++;
    }
    (void)end_rows(step, give_up_without_settings, at_s, ended);
}

void hands_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    hands_step step;
    if (!hands_begin(&step, view, head, out)) return;
    hands_desk_on_clock_tick(step.after, head, event);
    end_some(&step, event->at_s);
    for (uint32_t count = 0; count < HANDS_STARTS_MOST; count++) hands_start_next(&step, 0);
    (void)clockwake_after_tick(out, ev_view_kind(view, HANDS_BIND_CLOCK_WAKE), hands_need(step.after, head->time_us), event);
}

void hands_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    hands_step step;
    if (!hands_begin(&step, view, head, out)) return;
    hands_desk_on_started(step.after, head, event);
    (void)clockwake_after_start(out, ev_view_kind(view, HANDS_BIND_CLOCK_WAKE), hands_need(step.after, head->time_us));
}
