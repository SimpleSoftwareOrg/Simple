#ifndef SYSTEMS_FACTORY_CREW_WORK_COSTS_SRC_COSTS_GLUE_H
#define SYSTEMS_FACTORY_CREW_WORK_COSTS_SRC_COSTS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_crew/work/catalog/crew_work_catalog.h"
#include "systems/factory_crew/work/costs/costs.h"

typedef struct costs_turn {
    const costs_book *before;
    costs_book *after;
    const ev_head *head;
    ev_out *out;
} costs_turn;

typedef struct costs_split_note {
    uint32_t count;
    uint32_t window_index;
    bool moved;
    bool is_week;
    uint8_t limit_group;
} costs_split_note;

__attribute__((warn_unused_result)) uint64_t costs_sat_add_u64(uint64_t left, uint64_t right);
__attribute__((warn_unused_result)) uint32_t costs_sat_add_u32(uint32_t left, uint32_t right);
__attribute__((warn_unused_result)) bool costs_is_over_price(uint64_t used_ppm, uint64_t used_ppm_high, uint8_t used_overflow, uint32_t price_ppm);

__attribute__((warn_unused_result)) costs_run *costs_run_slot(costs_book *book, uint64_t run);
__attribute__((warn_unused_result)) costs_goal *costs_goal_slot(costs_book *book, uint64_t goal, uint64_t seq);
__attribute__((warn_unused_result)) costs_goal *costs_goal_get(costs_book *book, uint64_t goal);
__attribute__((warn_unused_result)) costs_goal *costs_goal_of_run(costs_book *book, const costs_run *run);
__attribute__((warn_unused_result)) costs_window *costs_window_slot(costs_book *book, costs_window_key key, uint32_t *index_out);
__attribute__((warn_unused_result)) costs_window *costs_window_find_mut(costs_book *book, costs_window_key key, uint32_t *index_out);
__attribute__((warn_unused_result)) costs_day_slot *costs_day_get(costs_book *book, uint64_t person, uint32_t day);
__attribute__((warn_unused_result)) costs_day_slot *costs_day_find_mut(costs_book *book, uint64_t person, uint32_t day);
__attribute__((warn_unused_result)) costs_talk *costs_talk_slot(costs_book *book, const costs_run *run);
__attribute__((warn_unused_result)) costs_talk *costs_talk_of_run(costs_book *book, const costs_run *run);
__attribute__((warn_unused_result)) bool costs_is_talk(const costs_book *book, uint64_t number);
__attribute__((warn_unused_result)) costs_bill *costs_bill_get(costs_book *book, uint64_t purse, uint32_t year_month);
__attribute__((warn_unused_result)) uint32_t costs_bill_month_lookup(const costs_book *book, uint64_t ask_seq);
__attribute__((warn_unused_result)) bool costs_answer_seen_before(const costs_book *book, uint64_t purse, uint64_t run, uint64_t answer);
void costs_answer_mark_seen(costs_book *book, uint64_t purse, uint64_t run, uint64_t answer);

void costs_figures_to_view(const costs_figures *src, const costs_figures_high *high, costs_figures_view *result);
void costs_row_to_cost_event(const costs_run *run, crew_seat_cost *event);
void costs_apply_tokens(costs_book *book, costs_run *run, const costs_tokens *tokens);
void costs_apply_ended_total(costs_book *book, costs_run *run, uint64_t ended_total);
void costs_apply_price(costs_book *book, costs_run *run, uint64_t list_price);
void costs_apply_money(costs_book *book, costs_run *run, uint64_t money_paid);
void costs_clear_money(costs_book *book, costs_run *run);
void costs_apply_share(costs_book *book, costs_run *run, uint32_t share_ppm);
void costs_note_run_started(costs_book *book, costs_run *run);

void costs_split_run_event(costs_book *book, const crew_limit_seen *event, costs_split_note *note, bool keep_work);
__attribute__((warn_unused_result)) bool costs_run_fills(const costs_run *run, const costs_window *window);
__attribute__((warn_unused_result)) bool costs_split_gives_share(const costs_split_note *note, const costs_run *run);
void costs_clear_work(costs_book *book);

__attribute__((warn_unused_result)) const costs_book *costs_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool costs_emit_seat_cost(ev_out *out, const crew_seat_cost *event);
__attribute__((warn_unused_result)) bool costs_emit_goal_priced(ev_out *out, const crew_goal_priced *event);
__attribute__((warn_unused_result)) bool costs_emit_goal_over(ev_out *out, const crew_goal_over *event);
__attribute__((warn_unused_result)) bool costs_emit_answered(ev_out *out, const crew_answered *event);

void costs_on_asked(const ev_view *view, const ev_head *head, const crew_asked *event, ev_out *out);
void costs_on_seat_ended(const ev_view *view, const ev_head *head, const crew_seat_ended *event, ev_out *out);
void costs_on_limit_seen(const ev_view *view, const ev_head *head, const crew_limit_seen *event, ev_out *out);
void costs_on_purse_used(const ev_view *view, const ev_head *head, const crew_purse_used *event, ev_out *out);

void costs_book_on_asked(costs_book *book, const ev_head *head, const crew_asked *event);
void costs_book_on_seat_given(costs_book *book, const ev_head *head, const crew_seat_given *event,
                              ev_bytes model);
void costs_book_on_seat_ended(costs_book *book, const ev_head *head, const crew_seat_ended *event);
void costs_book_on_cost(costs_book *book, const ev_head *head, const crew_seat_cost *event);
void costs_book_on_limit_seen(costs_book *book, const ev_head *head, const crew_limit_seen *event);
void costs_book_on_purse_used(costs_book *book, const ev_head *head, const crew_purse_used *event);
void costs_book_on_goal_priced(costs_book *book, const ev_head *head, const crew_goal_priced *event);
void costs_book_on_goal_over(costs_book *book, const ev_head *head, const crew_goal_over *event);

#endif
