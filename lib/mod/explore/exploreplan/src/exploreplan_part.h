#ifndef LIB_MOD_EXPLORE_EXPLOREPLAN_SRC_EXPLOREPLAN_PART_H
#define LIB_MOD_EXPLORE_EXPLOREPLAN_SRC_EXPLOREPLAN_PART_H

#include "lib/mod/explore/exploreplan/exploreplan.h"

enum {
    EXPLOREPLAN_REFUSED_WHAT_TALLY = 1,
    EXPLOREPLAN_REFUSED_WHAT_VERSION_TOLD = 11,
    EXPLOREPLAN_REFUSED_WHAT_RESTED = 17,
    EXPLOREPLAN_NO_INDEX = 0xFFFF
};

typedef struct exploreplan_turn {
    const ev_view *view;
    const ev_head *head;
    ev_out *out;
    exploreplan_book *after;
    uint32_t wake_s;
} exploreplan_turn;

typedef struct exploreplan_off {
    uint64_t told;
    uint8_t why;
} exploreplan_off;

__attribute__((warn_unused_result)) const exploreplan_book *exploreplan_read_book(const ev_view *view);
void exploreplan_emit_refused(ev_out *out, const explore_refused *event);
__attribute__((warn_unused_result)) unsigned char *exploreplan_emit_target_raw(ev_out *out, const explore_target *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool exploreplan_emit_pending(const exploreplan_turn *turn);

__attribute__((warn_unused_result)) bool exploreplan_elapsed_s(int64_t now_us, int64_t start_us, uint64_t span_s);
__attribute__((warn_unused_result)) int64_t exploreplan_left_s(int64_t now_us, int64_t start_us, uint64_t span_s);
__attribute__((warn_unused_result)) explorepick_rank exploreplan_pick_rank(uint8_t rank);
__attribute__((warn_unused_result)) uint8_t exploreplan_row_rank(const exploreplan_row *row);

__attribute__((warn_unused_result)) uint32_t exploreplan_target_index_by_id(const exploreplan_book *book, uint32_t target);
__attribute__((warn_unused_result)) uint32_t exploreplan_target_index_by_ref(const exploreplan_book *book, const exploreplan_target_ref *ref,
                                                                             uint64_t name_no);
__attribute__((warn_unused_result)) uint32_t exploreplan_row_index_by_version(const exploreplan_book *book, uint64_t version);
__attribute__((warn_unused_result)) uint32_t exploreplan_row_index_by_target_version(const exploreplan_book *book, uint32_t target, uint64_t version);
__attribute__((warn_unused_result)) uint32_t exploreplan_row_index_by_app(const exploreplan_book *book, uint32_t target_idx,
                                                                          const uint8_t app_digest[EXPLORE_DIGEST_BYTES]);
__attribute__((warn_unused_result)) uint32_t exploreplan_find_free_row(const exploreplan_book *book);
__attribute__((warn_unused_result)) uint32_t exploreplan_find_evict_row(const exploreplan_book *book);
__attribute__((warn_unused_result)) uint32_t exploreplan_find_free_target(const exploreplan_book *book, uint32_t releasing_tgt);
__attribute__((warn_unused_result)) bool exploreplan_can_leave(const exploreplan_book *book, const exploreplan_row *row);
void exploreplan_add_stop(exploreplan_book *book, const exploreplan_row *row, const exploreplan_off *off);
__attribute__((warn_unused_result)) bool exploreplan_has_stop(const exploreplan_book *book, uint32_t target, uint64_t version);
void exploreplan_remove_stop(exploreplan_book *book, uint32_t target, uint64_t version);
void exploreplan_drop_row(exploreplan_book *book, uint32_t row_idx, const exploreplan_off *off);
void exploreplan_record_of(const exploreplan_book *book, const exploreplan_row *row, explore_target *record);

__attribute__((warn_unused_result)) uint32_t exploreplan_hist_find(const exploreplan_target *target, const uint8_t app_digest[EXPLORE_DIGEST_BYTES]);
void exploreplan_hist_put(exploreplan_target *target, const exploreplan_row *row);
void exploreplan_hist_drop(exploreplan_target *target, uint32_t place);

void exploreplan_mark_row(exploreplan_row *row, uint64_t told, uint8_t why);
void exploreplan_pass_time(exploreplan_book *book, const ev_head *head);
void exploreplan_fold_told(exploreplan_book *book, const ev_head *head,
                           const explore_version_told *event, ev_bytes tail);
__attribute__((warn_unused_result)) uint8_t exploreplan_take_told(exploreplan_book *book, const ev_head *head,
                                                                  const explore_version_told *event, ev_bytes tail);
__attribute__((warn_unused_result)) uint8_t exploreplan_tally_refusal(const exploreplan_book *book, const explore_tally *event);
__attribute__((warn_unused_result)) uint8_t exploreplan_rested_refusal(const exploreplan_book *book, const explore_rested *event);

void exploreplan_book_on_version_told(exploreplan_book *book, const ev_head *head,
                                      const explore_version_told *event, ev_bytes tail);
void exploreplan_book_on_target(exploreplan_book *book, const ev_head *head, const explore_target *event);
void exploreplan_book_on_tally(exploreplan_book *book, const ev_head *head, const explore_tally *event);
void exploreplan_book_on_rested(exploreplan_book *book, const ev_head *head, const explore_rested *event);
void exploreplan_book_on_case_opened(exploreplan_book *book, const ev_head *head, const explore_case_opened *event);
void exploreplan_book_on_case_closed(exploreplan_book *book, const ev_head *head, const explore_case_closed *event);
void exploreplan_book_on_switched(exploreplan_book *book, const ev_head *head, const explore_switched *event);
void exploreplan_book_on_refused(exploreplan_book *book, const ev_head *head, const explore_refused *event);
void exploreplan_book_on_clock_tick(exploreplan_book *book, const ev_head *head, const clock_tick *event);
void exploreplan_book_on_clock_wake(exploreplan_book *book, const ev_head *head, const clock_wake *event);
void exploreplan_book_on_started(exploreplan_book *book, const ev_head *head, const ev_started *event);

void exploreplan_on_version_told(const ev_view *view, const ev_head *head,
                                 const explore_version_told *event, ev_out *out);
void exploreplan_on_tally(const ev_view *view, const ev_head *head, const explore_tally *event, ev_out *out);
void exploreplan_on_rested(const ev_view *view, const ev_head *head, const explore_rested *event, ev_out *out);
void exploreplan_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void exploreplan_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

#endif
