#ifndef SYSTEMS_RESILIENCE_WATCH_OUTSIDE_SRC_OUTSIDE_PART_H
#define SYSTEMS_RESILIENCE_WATCH_OUTSIDE_SRC_OUTSIDE_PART_H

#include "systems/resilience/watch/outside/outside.h"

enum {
    OUTSIDE_SLOT_LATE = 0,
    OUTSIDE_SLOT_FAILED = 1,
    OUTSIDE_SLOT_RESTORE_LATE = 2,
    OUTSIDE_SLOT_RESTORE_DIFFERS = 3,
    OUTSIDE_SLOT_SMALLER = 4,
    OUTSIDE_SLOT_HISTORY_SHORT = 5
};

typedef struct outside_budget {
    uint32_t warn_left;
    uint32_t over_left;
} outside_budget;

typedef struct outside_want {
    int64_t since_us;
    bool active;
} outside_want;

__attribute__((warn_unused_result)) const outside_book *outside_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool outside_emit_warned(ev_out *out, const resilience_warned *event);
__attribute__((warn_unused_result)) bool outside_emit_over(ev_out *out, const resilience_over *event);

void outside_on_outside_seen(const ev_view *view, const ev_head *head, const resilience_outside_seen *event, ev_out *out);
void outside_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void outside_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void outside_book_on_outside_seen(outside_book *book, const ev_head *head, const resilience_outside_seen *event);
void outside_book_on_warned(outside_book *book, const ev_head *head, const resilience_warned *event);
void outside_book_on_over(outside_book *book, const ev_head *head, const resilience_over *event);
void outside_book_on_started(outside_book *book, const ev_head *head, const ev_started *event);
void outside_book_on_clock_tick(outside_book *book, const ev_head *head, const clock_tick *event);
void outside_book_on_clock_wake(outside_book *book, const ev_head *head, const clock_wake *event);

typedef struct outside_emit_ctx {
    outside_book *book;
    const ev_head *head;
    ev_out *out;
    outside_budget *budget;
} outside_emit_ctx;

__attribute__((warn_unused_result)) outside_row *outside_find_mut(outside_book *book, const char set[RESILIENCE_SET_BYTES]);
__attribute__((warn_unused_result)) outside_row *outside_alloc_row(outside_book *book, const char set[RESILIENCE_SET_BYTES]);
__attribute__((warn_unused_result)) bool outside_elapsed_at_least(int64_t now_us, int64_t ref_us, uint32_t limit_s);
__attribute__((warn_unused_result)) uint32_t outside_seconds_until(int64_t now_us, int64_t ref_us, uint32_t limit_s);
__attribute__((warn_unused_result)) bool outside_smaller_than_nine_tenths(uint64_t bytes, uint64_t peak);
void outside_peak_put(outside_row *row, uint64_t bytes, int64_t taken_us);
void outside_peak_prune(outside_row *row, int64_t now_us);
__attribute__((warn_unused_result)) uint64_t outside_peak_max(const outside_row *row, int64_t now_us);
__attribute__((warn_unused_result)) uint8_t outside_slot_to_what(uint32_t slot);
__attribute__((warn_unused_result)) int32_t outside_what_to_slot(uint8_t what);
__attribute__((warn_unused_result)) outside_want outside_want_slot(const outside_book *book, const outside_row *row, uint32_t slot, int64_t now_us);
void outside_sync_row(outside_emit_ctx *ctx, outside_row *row);
void outside_sync_all(outside_emit_ctx *ctx);

#endif
