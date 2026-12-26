#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/work/costs/src/costs_glue.h"

void costs_book_on_asked(costs_book *book, const ev_head *head, const crew_asked *event) {
    costs_bill_ask *slot = NULL;
    if (event->what != CREW_ASK_BILL) return;
    slot = &book->bill_asks[book->bill_ask_next % COSTS_BILL_ASKS];
    book->bill_ask_next++;
    *slot = (costs_bill_ask){.seq = head->seq, .until_us = event->until_us};
}

static uint8_t limit_group_of(uint8_t program, ev_bytes model) {
    static const char gemini[] = "gemini";
    uint32_t bytes = sizeof gemini - 1;
    if (program != CREW_ANTIGRAVITY) return CREW_LIMIT_WHOLE_ACCOUNT;
    if (model.len < bytes || memcmp(model.bytes, gemini, bytes) != 0) return CREW_LIMIT_GOOGLE_OTHERS;
    return CREW_LIMIT_GOOGLE_GEMINI;
}

void costs_book_on_seat_given(costs_book *book, const ev_head *head, const crew_seat_given *event,
                              ev_bytes model) {
    costs_run *run = costs_run_slot(book, head->seq);
    run->item = event->item;
    run->goal = event->goal;
    run->account = event->account;
    run->person = event->person;
    run->purse = event->purse;
    run->day = costs_day_from_us(head->time_us);
    run->job = event->job;
    run->is_talk = event->job == CREW_JOB_ANSWERER ? 1 : 0;
    run->limit_group = limit_group_of(event->program, model);
    costs_note_run_started(book, run);
}

static uint32_t count_pending_for(const costs_book *book, uint32_t window_index) {
    uint64_t bit = UINT64_C(1) << window_index;
    uint32_t count = 0;
    for (uint32_t index = 0; index < COSTS_RUNS; index++) {
        if (book->runs[index].run != 0 && (book->runs[index].pending_mask & bit) != 0) count++;
    }
    return count;
}

void costs_book_on_seat_ended(costs_book *book, const ev_head *head, const crew_seat_ended *event) {
    const costs_run *found = costs_find_run(book, event->run);
    costs_run *run = NULL;
    (void)head;
    if (found == NULL) return;
    run = &book->runs[found - book->runs];
    if (run->ended != 0) return;
    run->ended = 1;
    costs_apply_ended_total(book, run, event->tokens);
    for (uint32_t index = 0; index < COSTS_WINDOWS; index++) {
        if (!costs_run_fills(run, &book->windows[index])) continue;
        if (count_pending_for(book, index) >= COSTS_BATCH_MOST) {
            book->overflow_pending = costs_sat_add_u32(book->overflow_pending, 1);
        }
        run->pending_mask |= UINT64_C(1) << index;
    }
}

static void apply_cost_tokens(costs_book *book, costs_run *run, const crew_seat_cost *event) {
    costs_tokens tokens = {.fresh = event->fresh_tokens, .cache_read = event->cache_read_tokens,
                           .cache_write_short = event->cache_write_short_tokens,
                           .cache_write_long = event->cache_write_long_tokens, .out = event->out_tokens};
    costs_apply_tokens(book, run, &tokens);
}

void costs_book_on_cost(costs_book *book, const ev_head *head, const crew_seat_cost *event) {
    const costs_run *found = costs_find_run(book, event->run);
    costs_run *run = NULL;
    (void)head;
    if (found == NULL) return;
    run = &book->runs[found - book->runs];
    if ((event->known & CREW_COST_KNOWN_TOKENS) != 0) apply_cost_tokens(book, run, event);
    if ((event->known & CREW_COST_KNOWN_PRICE) != 0) costs_apply_price(book, run, event->list_price);
    if ((event->known & CREW_COST_KNOWN_MONEY) != 0 && run->money_whole == 0 && run->money_overflow == 0) {
        costs_apply_money(book, run, event->money_paid);
    }
    if ((event->known & CREW_COST_KNOWN_SHARE) != 0) costs_apply_share(book, run, event->share_ppm);
}

void costs_book_on_limit_seen(costs_book *book, const ev_head *head, const crew_limit_seen *event) {
    costs_split_note note;
    (void)head;
    costs_split_run_event(book, event, &note, false);
}

static bool valid_purse_used(const crew_purse_used *event) {
    if (event->answer == CREW_ANSWER_WHOLE_RUN) return event->run != 0 && event->basis == CREW_AMOUNT_TOLD;
    if (event->basis == CREW_AMOUNT_BILL) return event->run == 0;
    return event->run != 0;
}

static void fold_bill(costs_book *book, const crew_purse_used *event) {
    uint32_t month = 0;
    costs_bill *bill = NULL;
    if (costs_answer_seen_before(book, event->purse, 0, event->answer)) return;
    costs_answer_mark_seen(book, event->purse, 0, event->answer);
    month = costs_bill_month_lookup(book, event->answer);
    bill = costs_bill_get(book, event->purse, month);
    if (bill == NULL) return;
    if (event->amount > (uint64_t)INT64_MAX - bill->amount) {
        bill->overflow = 1;
        book->bad_amounts = costs_sat_add_u32(book->bad_amounts, 1);
        return;
    }
    bill->amount += event->amount;
    bill->count = costs_sat_add_u32(bill->count, 1);
}

static void add_answer_amount(costs_book *book, costs_run *run, const crew_purse_used *event) {
    if (run->money_whole != 0 || run->money_overflow != 0) return;
    if (costs_answer_seen_before(book, event->purse, event->run, event->answer)) return;
    costs_answer_mark_seen(book, event->purse, event->run, event->answer);
    if (event->amount > (uint64_t)INT64_MAX - run->figures.money_paid) {
        costs_clear_money(book, run);
        book->bad_amounts = costs_sat_add_u32(book->bad_amounts, 1);
        return;
    }
    costs_apply_money(book, run, run->figures.money_paid + event->amount);
}

static void fold_whole_run_amount(costs_book *book, costs_run *run, const crew_purse_used *event) {
    if (run->money_whole != 0) return;
    if (costs_answer_seen_before(book, event->purse, event->run, event->answer)) return;
    costs_answer_mark_seen(book, event->purse, event->run, event->answer);
    run->money_whole = 1;
    run->money_overflow = 0;
    costs_apply_money(book, run, event->amount);
}

static void fold_run_amount(costs_book *book, const crew_purse_used *event) {
    const costs_run *found = costs_find_run(book, event->run);
    costs_run *run = NULL;
    if (found == NULL) return;
    run = &book->runs[found - book->runs];
    if (event->answer == CREW_ANSWER_WHOLE_RUN) {
        fold_whole_run_amount(book, run, event);
        return;
    }
    add_answer_amount(book, run, event);
}

void costs_book_on_purse_used(costs_book *book, const ev_head *head, const crew_purse_used *event) {
    (void)head;
    if (!valid_purse_used(event)) {
        book->bad_amounts = costs_sat_add_u32(book->bad_amounts, 1);
        return;
    }
    if (event->basis == CREW_AMOUNT_BILL) {
        fold_bill(book, event);
        return;
    }
    fold_run_amount(book, event);
}

void costs_book_on_goal_priced(costs_book *book, const ev_head *head, const crew_goal_priced *event) {
    costs_goal *goal = costs_goal_slot(book, event->goal, head->seq);
    if (goal == NULL) {
        book->dropped_goals = costs_sat_add_u32(book->dropped_goals, 1);
        return;
    }
    goal->person = event->person;
    goal->price_ppm = event->price_ppm;
    goal->priced = event->price_ppm != 0 ? 1 : 0;
    if (event->price_ppm == 0 ||
        !costs_is_over_price(goal->used_ppm, goal->used_ppm_high, goal->used_overflow, event->price_ppm)) {
        goal->over = 0;
    }
}

void costs_book_on_goal_over(costs_book *book, const ev_head *head, const crew_goal_over *event) {
    costs_goal *goal = costs_goal_get(book, event->goal);
    (void)head;
    if (goal == NULL) return;
    goal->over = 1;
}
