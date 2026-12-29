#ifndef LIB_MOD_LANDING_HANDS_SRC_HANDS_PART_H
#define LIB_MOD_LANDING_HANDS_SRC_HANDS_PART_H

#include "lib/mod/landing/hands/hands.h"

enum { HANDS_HEX_SHORT = LANDING_ID_BYTES_LEAST * 2, HANDS_HEX_LONG = LANDING_DIGEST_BYTES * 2, HANDS_PARTS_MOST = 5 };

enum {
    HANDS_FITTED_BYTES = sizeof(landing_fitted),
    HANDS_BLOB_PART_BYTES = sizeof(io_blob_part),
    HANDS_START_WANTED_BYTES = sizeof(proc_start_wanted)
};

static const uint32_t hands_was_told_to_hang = UINT32_MAX;
static const uint32_t hands_lost_its_process = UINT32_MAX - 1u;

typedef struct hands_step {
    const ev_view *view;
    const ev_head *head;
    ev_out *out;
    hands_scratch *scratch;
    hands_desk *after;
    const hands_book *book;
} hands_step;

typedef struct hands_end {
    uint64_t run_id;
    uint64_t ran_us;
    uint32_t chunks;
    uint32_t cut;
    int32_t exit_code;
    uint8_t how;
} hands_end;

__attribute__((warn_unused_result)) hands_order *hands_row(hands_desk *desk, uint64_t order);
__attribute__((warn_unused_result)) hands_order *hands_row_of_run(hands_desk *desk, uint64_t run_id);
__attribute__((warn_unused_result)) hands_change *hands_change_row(hands_book *book, uint32_t change);
__attribute__((warn_unused_result)) uint32_t hands_project_of_rows(const hands_book *book, const landing_fit_wanted *event, ev_bytes tail);
__attribute__((warn_unused_result)) const hands_project *hands_settings(const ev_view *view, uint32_t project);
__attribute__((warn_unused_result)) uint32_t hands_fits_on_the_way(const hands_desk *desk);

__attribute__((warn_unused_result)) uint32_t hands_wait_s(uint32_t tries);
__attribute__((warn_unused_result)) bool hands_is_ready(const hands_order *row, int64_t time_us);
__attribute__((warn_unused_result)) bool hands_is_overdue(const hands_order *row, int64_t time_us);
__attribute__((warn_unused_result)) bool hands_begins_to_hang(const hands_order *row, uint32_t at_s);
__attribute__((warn_unused_result)) const hands_order *hands_next(const hands_desk *desk, uint32_t project, int64_t time_us);

__attribute__((warn_unused_result)) core_str_t hands_hex(char name[HANDS_NAME_BYTES], const uint8_t *bytes, uint32_t count);
__attribute__((warn_unused_result)) bool hands_id(core_str_t hex, uint8_t place[LANDING_DIGEST_BYTES]);
__attribute__((warn_unused_result)) bool hands_write_order(hands_scratch *scratch, core_str_t *text);
__attribute__((warn_unused_result)) bool hands_is_set(const uint8_t digest[LANDING_DIGEST_BYTES]);

void hands_fill_fit(hands_order *row, const ev_head *head, const landing_fit_wanted *event, ev_bytes tail);
void hands_fill_move(hands_order *row, const ev_head *head, const landing_opened *event, ev_bytes tail);
void hands_desk_on_fit_wanted(hands_desk *desk, const ev_head *head, const landing_fit_wanted *event, ev_bytes tail);
void hands_desk_belongs(hands_desk *desk, uint64_t order, uint32_t project);
void hands_desk_on_opened(hands_desk *desk, const ev_head *head, const landing_opened *event, ev_bytes tail);
void hands_desk_on_blob_close(hands_desk *desk, const ev_head *head, const io_blob_close *event);
void hands_desk_on_blob_stored(hands_desk *desk, const ev_head *head, const io_blob_stored *event);
void hands_desk_on_start_wanted(hands_desk *desk, const ev_head *head, const proc_start_wanted *event);
void hands_desk_on_output_stored(hands_desk *desk, const ev_head *head, const proc_output_stored *event);
void hands_desk_on_run_over(hands_desk *desk, const ev_head *head, const landing_run_over *event);
void hands_desk_on_fitted(hands_desk *desk, const ev_head *head, const landing_fitted *event);
void hands_desk_on_said(hands_desk *desk, const ev_head *head, const landing_said *event);
void hands_desk_on_clock_tick(hands_desk *desk, const ev_head *head, const clock_tick *event);
void hands_desk_on_started(hands_desk *desk, const ev_head *head, const ev_started *event);

void hands_book_on_offered(hands_book *book, const ev_head *head, const landing_offered *event);
void hands_book_on_agreed(hands_book *book, const ev_head *head, const landing_agreed *event);
void hands_book_on_answered(hands_book *book, const ev_head *head, const landing_answered *event);
void hands_book_on_left(hands_book *book, const ev_head *head, const landing_left *event);
void hands_book_on_asked(hands_book *book, const ev_head *head, const landing_asked *event, ev_bytes tail);
void hands_book_on_fit_wanted(hands_book *book, const ev_head *head, const landing_fit_wanted *event, ev_bytes tail);
void hands_book_on_opened(hands_book *book, const ev_head *head, const landing_opened *event, ev_bytes tail);
void hands_book_on_run_over(hands_book *book, const ev_head *head, const landing_run_over *event);
void hands_book_on_fitted(hands_book *book, const ev_head *head, const landing_fitted *event);
void hands_book_on_said(hands_book *book, const ev_head *head, const landing_said *event);
void hands_book_on_blob_close(hands_book *book, const ev_head *head, const io_blob_close *event);
void hands_book_on_blob_stored(hands_book *book, const ev_head *head, const io_blob_stored *event);
void hands_book_on_start_wanted(hands_book *book, const ev_head *head, const proc_start_wanted *event);
void hands_book_on_output_stored(hands_book *book, const ev_head *head, const proc_output_stored *event);
void hands_book_on_clock_tick(hands_book *book, const ev_head *head, const clock_tick *event);
void hands_book_on_clock_wake(hands_book *book, const ev_head *head, const clock_wake *event);
void hands_book_on_started(hands_book *book, const ev_head *head, const ev_started *event);

__attribute__((warn_unused_result)) const hands_book *hands_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const hands_projects *hands_read_projects(const ev_view *view);
__attribute__((warn_unused_result)) bool hands_emit_run_over(ev_out *out, const landing_run_over *event);
__attribute__((warn_unused_result)) bool hands_emit_said(ev_out *out, const landing_said *event);
__attribute__((warn_unused_result)) bool hands_emit_blob_close(ev_out *out, const io_blob_close *event);
__attribute__((warn_unused_result)) unsigned char *hands_emit_fitted(ev_out *out, const landing_fitted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *hands_emit_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *hands_emit_start_wanted(ev_out *out, const proc_start_wanted *event, uint32_t tail_bytes);

__attribute__((warn_unused_result)) bool hands_begin(hands_step *step, const ev_view *view, const ev_head *head, ev_out *out);
void hands_send_text(const hands_step *step, const hands_order *row, core_str_t text);
void hands_start_next(const hands_step *step, uint32_t project);
void hands_end_run(const hands_step *step, const hands_end *end);
void hands_say_fitted(const hands_step *step, const landing_fitted *event, ev_bytes tail);
void hands_say_said(const hands_step *step, const landing_said *event);
void hands_wake_later(const hands_step *step);

__attribute__((warn_unused_result)) bool hands_write_fit(const hands_step *step, const landing_fit_wanted *event, ev_bytes tail, core_str_t *text);
void hands_fit_not_known(const hands_step *step, const hands_order *row);
void hands_fit_too_late(const hands_step *step, const hands_late *late);
__attribute__((warn_unused_result)) bool hands_tell_fitted(const hands_step *step, const hands_order *row, const landorder_fitted *said);
__attribute__((warn_unused_result)) bool hands_write_move(const hands_step *step, const landing_opened *event, ev_bytes tail, core_str_t *text);
__attribute__((warn_unused_result)) landing_said hands_said_of(const hands_order *row, uint8_t result);
__attribute__((warn_unused_result)) bool hands_tell_moved(const hands_step *step, const hands_order *row, const landing_run_over *event,
                                                          const landorder_moved *moved);

void hands_on_fit_wanted(const ev_view *view, const ev_head *head, const landing_fit_wanted *event, ev_out *out);
void hands_on_opened(const ev_view *view, const ev_head *head, const landing_opened *event, ev_out *out);
void hands_on_blob_stored(const ev_view *view, const ev_head *head, const io_blob_stored *event, ev_out *out);
void hands_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out);
void hands_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out);
void hands_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out);
void hands_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out);
void hands_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out);
void hands_on_run_over(const ev_view *view, const ev_head *head, const landing_run_over *event, ev_out *out);
void hands_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void hands_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

#endif
