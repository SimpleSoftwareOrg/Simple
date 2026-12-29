#ifndef LIB_MOD_LANDING_ORDER_SRC_ORDER_PART_H
#define LIB_MOD_LANDING_ORDER_SRC_ORDER_PART_H

#include "lib/mod/landing/order/order.h"

enum { ORDER_STEP_MANY = 2, ORDER_DOOR_BITS = 32 };

enum {
    ORDER_LEFT_BYTES = sizeof(landing_left),
    ORDER_FIT_WANTED_BYTES = sizeof(landing_fit_wanted),
    ORDER_CHECK_NAMED_BYTES = sizeof(landing_check_named),
    ORDER_ASKED_BYTES = sizeof(landing_asked),
    ORDER_TOLD_BYTES = sizeof(landing_told),
    ORDER_OPENED_BYTES = sizeof(landing_opened)
};

typedef struct order_step {
    const ev_view *view;
    const ev_head *head;
    ev_out *out;
    order_scratch *scratch;
    order_book *after;
    order_seen seen;
} order_step;

__attribute__((warn_unused_result)) order_line *order_line_row(order_book *book, uint32_t project);
__attribute__((warn_unused_result)) order_line *order_line_of_build(order_book *book, uint32_t build);
__attribute__((warn_unused_result)) order_line *order_line_of_wanted(order_book *book, uint64_t wanted);
__attribute__((warn_unused_result)) order_change *order_change_row(order_book *book, uint32_t change);
__attribute__((warn_unused_result)) uint32_t order_check_of(const order_book *book, uint64_t key, uint32_t project);

__attribute__((warn_unused_result)) bool order_has_build_out(const order_try *now);
__attribute__((warn_unused_result)) bool order_is_guarded(const order_change *row);
__attribute__((warn_unused_result)) bool order_is_moving(const order_try *now);
__attribute__((warn_unused_result)) bool order_is_shut(const order_line *line, uint8_t reason);
__attribute__((warn_unused_result)) uint8_t order_door_to_turn(const order_seen *seen, const order_line *line);
__attribute__((warn_unused_result)) bool order_is_spent(const order_try *now);
__attribute__((warn_unused_result)) bool order_holds(const order_book *book, const order_line *line);
__attribute__((warn_unused_result)) bool order_is_fresh(const order_change *row, const order_line *line);
__attribute__((warn_unused_result)) bool order_reason_is_of_the_change(uint8_t reason);
__attribute__((warn_unused_result)) uint32_t order_wait_s(uint32_t failures);
__attribute__((warn_unused_result)) const order_project *order_settings(const order_projects *projects, uint32_t project);
__attribute__((warn_unused_result)) const hands_project *order_home(const hands_projects *homes, uint32_t project);

void order_book_on_offered(order_book *book, const ev_head *head, const landing_offered *event);
void order_book_on_joined(order_book *book, const ev_head *head, const landing_joined *event);
void order_book_on_held(order_book *book, const ev_head *head, const landing_held *event);
void order_book_on_left(order_book *book, const ev_head *head, const landing_left *event);
void order_book_on_fit_wanted(order_book *book, const ev_head *head, const landing_fit_wanted *event, ev_bytes tail);
void order_book_on_fitted(order_book *book, const ev_head *head, const landing_fitted *event);
void order_book_on_check_named(order_book *book, const ev_head *head, const landing_check_named *event);
void order_book_on_asked(order_book *book, const ev_head *head, const landing_asked *event, ev_bytes tail);
void order_book_on_listed(order_book *book, const ev_head *head, const landing_listed *event);
void order_book_on_told(order_book *book, const ev_head *head, const landing_told *event);
void order_book_on_dropped(order_book *book, const ev_head *head, const landing_dropped *event);
void order_book_on_opened(order_book *book, const ev_head *head, const landing_opened *event, ev_bytes tail);
void order_book_on_said(order_book *book, const ev_head *head, const landing_said *event);
void order_book_on_landed(order_book *book, const ev_head *head, const landing_landed *event);
void order_book_on_moved_outside(order_book *book, const ev_head *head, const landing_moved_outside *event);
void order_book_on_door(order_book *book, const ev_head *head, const landing_door *event);
void order_book_on_clock_tick(order_book *book, const ev_head *head, const clock_tick *event);
void order_book_on_clock_wake(order_book *book, const ev_head *head, const clock_wake *event);
void order_book_on_started(order_book *book, const ev_head *head, const ev_started *event);

__attribute__((warn_unused_result)) const order_book *order_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const order_projects *order_read_projects(const ev_view *view);
__attribute__((warn_unused_result)) const intake_book *order_read_intake(const ev_view *view);
__attribute__((warn_unused_result)) const hands_projects *order_read_homes(const ev_view *view);
__attribute__((warn_unused_result)) bool order_emit_answered(ev_out *out, const landing_answered *event);
__attribute__((warn_unused_result)) bool order_emit_listed(ev_out *out, const landing_listed *event);
__attribute__((warn_unused_result)) bool order_emit_dropped(ev_out *out, const landing_dropped *event);
__attribute__((warn_unused_result)) bool order_emit_landed(ev_out *out, const landing_landed *event);
__attribute__((warn_unused_result)) bool order_emit_door(ev_out *out, const landing_door *event);
__attribute__((warn_unused_result)) unsigned char *order_emit_left(ev_out *out, const landing_left *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *order_emit_fit_wanted(ev_out *out, const landing_fit_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *order_emit_check_named(ev_out *out, const landing_check_named *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *order_emit_asked(ev_out *out, const landing_asked *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *order_emit_told(ev_out *out, const landing_told *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *order_emit_opened(ev_out *out, const landing_opened *event, uint32_t tail_bytes);

__attribute__((warn_unused_result)) bool order_begin(order_step *step, const ev_view *view, const ev_head *head, ev_out *out);
__attribute__((warn_unused_result)) order_seen order_look(const ev_view *view, int64_t time_us);
__attribute__((warn_unused_result)) bool order_put_tail(ev_out *out, unsigned char *place, ev_bytes tail);
void order_wake_later(const order_step *step);
__attribute__((warn_unused_result)) bool order_digest_set(const uint8_t digest[LANDING_DIGEST_BYTES]);

__attribute__((warn_unused_result)) bool order_drop(const order_step *step, const order_line *line);
__attribute__((warn_unused_result)) bool order_want_commit(const order_step *step, const order_line *line);
__attribute__((warn_unused_result)) bool order_open(const order_step *step, const order_line *line);
__attribute__((warn_unused_result)) bool order_leave(const order_step *step, const order_change *row, landing_left *event, core_str_t name);
__attribute__((warn_unused_result)) bool order_say_door(const order_step *step, const landing_door *event);
__attribute__((warn_unused_result)) bool order_shut(const order_step *step, uint32_t project, uint8_t reason);
__attribute__((warn_unused_result)) bool order_end_door(const order_step *step, const order_line *line, uint8_t reason);

__attribute__((warn_unused_result)) bool order_ask_lists(const order_step *step, const order_line *line);
__attribute__((warn_unused_result)) bool order_ask_build(const order_step *step, const order_line *line, core_str_t text);
__attribute__((warn_unused_result)) bool order_ask_hosted(const order_step *step, const order_line *line);
__attribute__((warn_unused_result)) bool order_write_question(const order_step *step, const order_line *line, const landing_listed *listed, core_str_t *text);
__attribute__((warn_unused_result)) bool order_make_build(const order_step *step, const order_line *line, core_str_t text);

__attribute__((warn_unused_result)) bool order_tell_silence(const order_step *step, const order_line *line);
void order_take_answer(const order_step *step, const order_line *line, const landing_answer_came *event);
__attribute__((warn_unused_result)) bool order_count_gone(order_scratch *scratch, core_str_t tree, core_str_t ahead);
__attribute__((warn_unused_result)) uint32_t order_count_names(core_str_t list);
void order_name_reds(const order_step *step, const order_line *line, order_reds *reds);

void order_on_wished(const ev_view *view, const ev_head *head, const landing_wished *event, ev_out *out);
void order_on_offered(const ev_view *view, const ev_head *head, const landing_offered *event, ev_out *out);
void order_on_joined(const ev_view *view, const ev_head *head, const landing_joined *event, ev_out *out);
void order_on_held(const ev_view *view, const ev_head *head, const landing_held *event, ev_out *out);
void order_on_left(const ev_view *view, const ev_head *head, const landing_left *event, ev_out *out);
void order_on_fit_wanted(const ev_view *view, const ev_head *head, const landing_fit_wanted *event, ev_out *out);
void order_on_fitted(const ev_view *view, const ev_head *head, const landing_fitted *event, ev_out *out);
void order_on_answer_came(const ev_view *view, const ev_head *head, const landing_answer_came *event, ev_out *out);
void order_on_said(const ev_view *view, const ev_head *head, const landing_said *event, ev_out *out);
void order_on_landed(const ev_view *view, const ev_head *head, const landing_landed *event, ev_out *out);
void order_on_moved_outside(const ev_view *view, const ev_head *head, const landing_moved_outside *event, ev_out *out);
void order_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void order_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

#endif
