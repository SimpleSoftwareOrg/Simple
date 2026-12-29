#ifndef LIB_MOD_LANDING_INTAKE_SRC_INTAKE_PART_H
#define LIB_MOD_LANDING_INTAKE_SRC_INTAKE_PART_H

#include "lib/mod/landing/intake/intake.h"

enum { INTAKE_STEP_FEW = 4, INTAKE_STEP_MANY = 16 };

enum {
    INTAKE_OFFERED_BYTES = sizeof(landing_offered),
    INTAKE_LEFT_BYTES = sizeof(landing_left),
    INTAKE_FIT_WANTED_BYTES = sizeof(landing_fit_wanted)
};

typedef struct intake_named {
    const uint8_t *commit;
    uint32_t change;
    uint32_t version;
    uint32_t id_bytes;
} intake_named;

typedef struct intake_verdict {
    uint8_t result;
    uint8_t why;
} intake_verdict;

typedef struct intake_place {
    uint32_t change;
    uint32_t version;
    intake_verdict verdict;
    bool replaces;
} intake_place;

typedef struct intake_step {
    const ev_view *view;
    const ev_head *head;
    ev_out *out;
    intake_book *after;
    const landing_said *said;
    uint32_t left;
    uint32_t joined;
    uint32_t held;
} intake_step;

__attribute__((warn_unused_result)) intake_change *intake_row(intake_book *book, uint32_t change, uint32_t version);
__attribute__((warn_unused_result)) const intake_change *intake_next(const intake_book *book, uint32_t change);
__attribute__((warn_unused_result)) intake_latest *intake_project_row(intake_book *book, uint32_t project);
__attribute__((warn_unused_result)) bool intake_has_room_for(const intake_book *book, uint32_t project);
__attribute__((warn_unused_result)) uint32_t intake_project_of_order(const intake_book *book, uint64_t order);
void intake_remember(intake_book *book, const intake_change *row, intake_end end, uint64_t stamp);
__attribute__((warn_unused_result)) ev_bytes intake_tail(const ev_view *view);
__attribute__((warn_unused_result)) bool intake_sound(const ev_entry *entry, const void *event, uint32_t bytes, ev_bytes tail);
__attribute__((warn_unused_result)) bool intake_same_who(const intake_who *one, const intake_who *other);

__attribute__((warn_unused_result)) bool intake_is_among(const intake_book *book, const intake_change *row, uint32_t first);
__attribute__((warn_unused_result)) uint8_t intake_wanted_hold(const intake_book *book, const intake_change *row);
__attribute__((warn_unused_result)) bool intake_wants_trial(const intake_book *book, const intake_change *row, int64_t time_us);
__attribute__((warn_unused_result)) bool intake_owes(const intake_book *book, const intake_change *row);
__attribute__((warn_unused_result)) uint32_t intake_wait_s(uint32_t failures);
__attribute__((warn_unused_result)) bool intake_asks_itself(const intake_book *book, const intake_change *row);

__attribute__((warn_unused_result)) intake_place intake_judge_brought(const intake_book *book, const landing_brought *event);
__attribute__((warn_unused_result)) intake_verdict intake_judge_agreed(const intake_book *book, const ev_head *head, const landing_agreed *event);
__attribute__((warn_unused_result)) intake_verdict intake_judge_not_agreed(const intake_book *book, const landing_not_agreed *event);
__attribute__((warn_unused_result)) intake_verdict intake_judge_wished(const intake_book *book, const landing_wished *event);
__attribute__((warn_unused_result)) bool intake_take_yes(const intake_book *book, const intake_change *row, const intake_word *word, intake_yes *yes);
__attribute__((warn_unused_result)) intake_word intake_word_of(const ev_head *head, const landing_agreed *event);
__attribute__((warn_unused_result)) bool intake_is_author(const intake_book *book, const intake_offer *offer, const intake_who *who);
__attribute__((warn_unused_result)) bool intake_is_known(const intake_book *book, uint32_t change);

void intake_book_on_offered(intake_book *book, const ev_head *head, const landing_offered *event);
void intake_book_on_agreed(intake_book *book, const ev_head *head, const landing_agreed *event);
void intake_book_on_not_agreed(intake_book *book, const ev_head *head, const landing_not_agreed *event);
void intake_book_on_wished(intake_book *book, const ev_head *head, const landing_wished *event);
void intake_book_on_answered(intake_book *book, const ev_head *head, const landing_answered *event);
void intake_book_on_joined(intake_book *book, const ev_head *head, const landing_joined *event);
void intake_book_on_held(intake_book *book, const ev_head *head, const landing_held *event);
void intake_book_on_left(intake_book *book, const ev_head *head, const landing_left *event);
void intake_book_on_fit_wanted(intake_book *book, const ev_head *head, const landing_fit_wanted *event, ev_bytes tail);
void intake_book_on_fitted(intake_book *book, const ev_head *head, const landing_fitted *event);
void intake_book_on_opened(intake_book *book, const ev_head *head, const landing_opened *event, ev_bytes tail);
void intake_book_on_said(intake_book *book, const ev_head *head, const landing_said *event);
void intake_book_on_landed(intake_book *book, const ev_head *head, const landing_landed *event);
void intake_book_on_moved_outside(intake_book *book, const ev_head *head, const landing_moved_outside *event);
void intake_book_on_door(intake_book *book, const ev_head *head, const landing_door *event);
void intake_book_on_clock_tick(intake_book *book, const ev_head *head, const clock_tick *event);
void intake_book_on_clock_wake(intake_book *book, const ev_head *head, const clock_wake *event);
void intake_book_on_started(intake_book *book, const ev_head *head, const ev_started *event);

__attribute__((warn_unused_result)) const intake_book *intake_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool intake_emit_answered(ev_out *out, const landing_answered *event);
__attribute__((warn_unused_result)) bool intake_emit_joined(ev_out *out, const landing_joined *event);
__attribute__((warn_unused_result)) bool intake_emit_held(ev_out *out, const landing_held *event);
__attribute__((warn_unused_result)) unsigned char *intake_emit_offered(ev_out *out, const landing_offered *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *intake_emit_left(ev_out *out, const landing_left *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *intake_emit_fit_wanted(ev_out *out, const landing_fit_wanted *event, uint32_t tail_bytes);

__attribute__((warn_unused_result)) bool intake_begin(intake_step *step, const ev_view *view, const ev_head *head, ev_out *out);
void intake_put_tail(ev_out *out, unsigned char *place, ev_bytes tail);
void intake_answer(intake_step *step, uint64_t answer_to, const intake_place *place);
void intake_leave(intake_step *step, const intake_change *row, landing_left *event, ev_bytes paths);
void intake_settle(intake_step *step, uint32_t change);
void intake_settle_all(intake_step *step, uint32_t project);
void intake_want_trial(const intake_step *step, uint32_t change);
void intake_want_trials(const intake_step *step);
void intake_wake_later(const intake_step *step);

void intake_on_brought(const ev_view *view, const ev_head *head, const landing_brought *event, ev_out *out);
void intake_on_offered(const ev_view *view, const ev_head *head, const landing_offered *event, ev_out *out);
void intake_on_agreed(const ev_view *view, const ev_head *head, const landing_agreed *event, ev_out *out);
void intake_on_not_agreed(const ev_view *view, const ev_head *head, const landing_not_agreed *event, ev_out *out);
void intake_on_wished(const ev_view *view, const ev_head *head, const landing_wished *event, ev_out *out);
void intake_on_left(const ev_view *view, const ev_head *head, const landing_left *event, ev_out *out);
void intake_on_fitted(const ev_view *view, const ev_head *head, const landing_fitted *event, ev_out *out);
void intake_on_said(const ev_view *view, const ev_head *head, const landing_said *event, ev_out *out);
void intake_on_landed(const ev_view *view, const ev_head *head, const landing_landed *event, ev_out *out);
void intake_on_moved_outside(const ev_view *view, const ev_head *head, const landing_moved_outside *event, ev_out *out);
void intake_on_door(const ev_view *view, const ev_head *head, const landing_door *event, ev_out *out);
void intake_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void intake_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

#endif
