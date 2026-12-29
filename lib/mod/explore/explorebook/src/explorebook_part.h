#ifndef LIB_MOD_EXPLORE_EXPLOREBOOK_SRC_EXPLOREBOOK_PART_H
#define LIB_MOD_EXPLORE_EXPLOREBOOK_SRC_EXPLOREBOOK_PART_H

#include "lib/mod/explore/explorebook/explorebook.h"

enum {
    EXPLOREBOOK_REFUSED_WHAT_JUDGED = 2,
    EXPLOREBOOK_REFUSED_WHAT_FOUND = 3,
    EXPLOREBOOK_REFUSED_WHAT_CHECKED = 4,
    EXPLOREBOOK_REFUSED_WHAT_CASE_CLOSED = 7,
    EXPLOREBOOK_REFUSED_WHAT_LIMIT_SET = 10,
    EXPLOREBOOK_REFUSED_WHAT_FOUND_AGAIN = 12,
    EXPLOREBOOK_REFUSED_WHAT_RULE_NAMED = 13,
    EXPLOREBOOK_REFUSED_WHAT_RULE_SAID = 14,
    EXPLOREBOOK_REFUSED_WHAT_SWITCHED = 15,
    EXPLOREBOOK_NO_INDEX = 0xFFFF
};

typedef struct explorebook_step_ctx {
    const ev_view *view;
    const ev_head *head;
    explorebook_scratch *scratch;
    ev_out *out;
    uint8_t what;
} explorebook_step_ctx;

typedef struct explorebook_refusal_args {
    uint64_t cause;
    uint64_t answer_to;
    uint32_t target;
    uint32_t person;
} explorebook_refusal_args;

typedef struct explorebook_found_pack {
    const explore_found *event;
    ev_bytes tail;
    uint32_t cause_idx;
    uint32_t rule_idx;
} explorebook_found_pack;

__attribute__((warn_unused_result)) const explorebook_book *explorebook_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool explorebook_emit_refused(ev_out *out, const explore_refused *event);
__attribute__((warn_unused_result)) bool explorebook_emit_paused(ev_out *out, const explore_paused *event);
__attribute__((warn_unused_result)) bool explorebook_emit_rule_changed(ev_out *out, const explore_rule_changed *event);
__attribute__((warn_unused_result)) unsigned char *explorebook_emit_case_opened(ev_out *out, const explore_case_opened *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool explorebook_emit_case_seen(ev_out *out, const explore_case_seen *event);
__attribute__((warn_unused_result)) bool explorebook_emit_case_closed(ev_out *out, const explore_case_closed *event);

__attribute__((warn_unused_result)) explorebook_scratch *explorebook_take_scratch(ev_out *out, const explorebook_book *book);
__attribute__((warn_unused_result)) ev_bytes explorebook_view_tail(const ev_view *view);
__attribute__((warn_unused_result)) uint32_t explorebook_effective_limit(const explorebook_book *book);
__attribute__((warn_unused_result)) bool explorebook_is_all_off(const explorebook_book *book);
__attribute__((warn_unused_result)) bool explorebook_is_person(uint8_t caller);
__attribute__((warn_unused_result)) bool explorebook_rule_matches(const explorebook_rule_row *row, const explorebook_rule_ref *ref);
__attribute__((warn_unused_result)) uint32_t explorebook_sat_add_u32(uint32_t base, uint32_t add);
__attribute__((warn_unused_result)) uint64_t explorebook_sat_add_u64(uint64_t base, uint64_t add);
__attribute__((warn_unused_result)) uint8_t explorebook_seen_tier_of(uint32_t count);
__attribute__((warn_unused_result)) bool explorebook_version_newer_than_close(const explorebook_cause_row *cause, uint64_t app_first, uint64_t screens_first);
__attribute__((warn_unused_result)) bool explorebook_day_passed(int64_t now_us, int64_t start_us);
__attribute__((warn_unused_result)) bool explorebook_named_is_newer(const explorebook_rule_row *row, const explorebook_version_row *ver, uint64_t seq);
__attribute__((warn_unused_result)) uint8_t explorebook_wanted_rule_state(const explorebook_rule_row *rule, uint8_t *why, uint64_t *find_seq);
__attribute__((warn_unused_result)) bool explorebook_has_pending_rule(const explorebook_book *book);

__attribute__((warn_unused_result)) uint32_t explorebook_target_index(const explorebook_book *book, uint32_t target);
__attribute__((warn_unused_result)) uint32_t explorebook_version_index(const explorebook_book *book, uint64_t version);
__attribute__((warn_unused_result)) uint32_t explorebook_rule_index(const explorebook_book *book, const explorebook_rule_ref *ref);
__attribute__((warn_unused_result)) uint32_t explorebook_cause_index(const explorebook_book *book, uint64_t cause);
__attribute__((warn_unused_result)) uint32_t explorebook_case_index(const explorebook_book *book, uint64_t case_number);
__attribute__((warn_unused_result)) uint32_t explorebook_wait_index_by_find(const explorebook_book *book, uint64_t find);
__attribute__((warn_unused_result)) uint32_t explorebook_wait_index_by_cause(const explorebook_book *book, uint64_t cause);
__attribute__((warn_unused_result)) uint32_t explorebook_alloc_target(explorebook_book *book, uint32_t target);
__attribute__((warn_unused_result)) uint32_t explorebook_alloc_version(explorebook_book *book, uint64_t version);
__attribute__((warn_unused_result)) uint32_t explorebook_alloc_rule(explorebook_book *book, const explorebook_rule_ref *ref);
__attribute__((warn_unused_result)) uint32_t explorebook_alloc_cause(explorebook_book *book, uint64_t cause, uint64_t seq);
__attribute__((warn_unused_result)) uint32_t explorebook_alloc_case(explorebook_book *book);
__attribute__((warn_unused_result)) uint32_t explorebook_target_slot(const explorebook_book *book, uint32_t target);
__attribute__((warn_unused_result)) uint32_t explorebook_version_slot(const explorebook_book *book, uint64_t version);
__attribute__((warn_unused_result)) uint32_t explorebook_wait_slot(const explorebook_book *book, uint32_t target);
__attribute__((warn_unused_result)) explorebook_list_reason explorebook_listing_of(const explorebook_cause_row *row, const explorebook_version_row *ver);
void explorebook_drop_wait(explorebook_book *book, uint32_t wait_idx);
void explorebook_drop_cause_wait(explorebook_book *book, uint64_t cause);
void explorebook_set_coverage(explorebook_book *book, uint32_t target_idx, uint32_t rule_idx, uint8_t status);
__attribute__((warn_unused_result)) uint8_t explorebook_get_coverage(const explorebook_book *book, uint32_t target_idx, uint32_t rule_idx);

void explorebook_refuse(const explorebook_step_ctx *ctx, uint8_t reason, const explorebook_refusal_args *args);
__attribute__((warn_unused_result)) bool explorebook_send_case_opened(ev_out *out, const explore_case_opened *event, const unsigned char *tail,
                                                                      uint32_t tail_bytes);
void explorebook_sync_rules(const explorebook_step_ctx *ctx);
void explorebook_sync_rule(const explorebook_step_ctx *ctx, uint32_t rule_idx);
void explorebook_note_trial_find(explorebook_book *book, uint32_t rule_idx, uint32_t ver_idx, uint64_t find);
void explorebook_mark_live_finds(explorebook_book *book, uint32_t ver_idx);
void explorebook_restart_trial(explorebook_book *book, uint32_t rule_idx);
void explorebook_copy_find_to_cause(explorebook_cause_row *cause, const explorebook_wait_row *wait);
void explorebook_store_checked(explorebook_cause_row *cause, uint64_t seq, const explore_checked *event);
void explorebook_clear_rule_quiet(explorebook_book *book, uint32_t rule_idx);
void explorebook_try_open_from_cause(const explorebook_step_ctx *ctx, uint32_t cause_idx);
void explorebook_try_case_seen(const explorebook_step_ctx *ctx, uint32_t cause_idx, uint64_t version);

void explorebook_book_on_target(explorebook_book *book, const ev_head *head, const explore_target *event, ev_bytes tail);
void explorebook_book_on_judged(explorebook_book *book, const ev_head *head, const explore_judged *event, ev_bytes tail);
__attribute__((warn_unused_result)) uint8_t explorebook_take_judged(explorebook_book *book, const ev_head *head, const explore_judged *event, ev_bytes tail);
void explorebook_book_on_found(explorebook_book *book, const ev_head *head, const explore_found *event, ev_bytes tail);
__attribute__((warn_unused_result)) uint8_t explorebook_take_found(explorebook_book *book, const ev_head *head, const explore_found *event, ev_bytes tail);
void explorebook_book_on_checked(explorebook_book *book, const ev_head *head, const explore_checked *event);
__attribute__((warn_unused_result)) uint8_t explorebook_take_checked(explorebook_book *book, const ev_head *head, const explore_checked *event);
void explorebook_book_on_case_opened(explorebook_book *book, const ev_head *head, const explore_case_opened *event);
void explorebook_book_on_case_seen(explorebook_book *book, const ev_head *head, const explore_case_seen *event);
void explorebook_book_on_case_closed(explorebook_book *book, const ev_head *head, const explore_case_closed *event);
__attribute__((warn_unused_result)) uint8_t explorebook_take_case_closed(explorebook_book *book, const ev_head *head, const explore_case_closed *event);
void explorebook_book_on_rule_changed(explorebook_book *book, const ev_head *head, const explore_rule_changed *event);
void explorebook_book_on_paused(explorebook_book *book, const ev_head *head, const explore_paused *event);
__attribute__((warn_unused_result)) uint8_t explorebook_limit_refusal(const explore_limit_set *event);
void explorebook_book_on_limit_set(explorebook_book *book, const ev_head *head, const explore_limit_set *event);
void explorebook_book_on_found_again(explorebook_book *book, const ev_head *head, const explore_found_again *event);
__attribute__((warn_unused_result)) uint8_t explorebook_take_found_again(explorebook_book *book, const ev_head *head, const explore_found_again *event);
void explorebook_book_on_rule_named(explorebook_book *book, const ev_head *head, const explore_rule_named *event);
__attribute__((warn_unused_result)) uint8_t explorebook_take_rule_named(explorebook_book *book, const ev_head *head, const explore_rule_named *event);
void explorebook_book_on_refused(explorebook_book *book, const ev_head *head, const explore_refused *event);
void explorebook_book_on_started(explorebook_book *book, const ev_head *head, const ev_started *event);
void explorebook_book_on_clock_tick(explorebook_book *book, const ev_head *head, const clock_tick *event);
void explorebook_book_on_clock_wake(explorebook_book *book, const ev_head *head, const clock_wake *event);

void explorebook_on_target(const ev_view *view, const ev_head *head, const explore_target *event, ev_out *out);
void explorebook_on_judged(const ev_view *view, const ev_head *head, const explore_judged *event, ev_out *out);
void explorebook_on_found(const ev_view *view, const ev_head *head, const explore_found *event, ev_out *out);
void explorebook_on_checked(const ev_view *view, const ev_head *head, const explore_checked *event, ev_out *out);
void explorebook_on_case_opened(const ev_view *view, const ev_head *head, const explore_case_opened *event, ev_out *out);
void explorebook_on_case_closed(const ev_view *view, const ev_head *head, const explore_case_closed *event, ev_out *out);
void explorebook_on_limit_set(const ev_view *view, const ev_head *head, const explore_limit_set *event, ev_out *out);
void explorebook_on_found_again(const ev_view *view, const ev_head *head, const explore_found_again *event, ev_out *out);
void explorebook_on_rule_named(const ev_view *view, const ev_head *head, const explore_rule_named *event, ev_out *out);
void explorebook_on_rule_said(const ev_view *view, const ev_head *head, const explore_rule_said *event, ev_out *out);
void explorebook_on_switched(const ev_view *view, const ev_head *head, const explore_switched *event, ev_out *out);
void explorebook_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void explorebook_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

#endif
