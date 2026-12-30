#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_crew/work/costs/src/costs_glue.h"

typedef struct costs_acc {
    costs_figures *figures;
    costs_figures_high *high;
} costs_acc;

typedef struct costs_wide_slot {
    uint64_t *low;
    uint64_t *high;
    uint16_t *overflow;
    uint16_t bit;
} costs_wide_slot;

static void set_unknown_tokens(costs_tokens *tokens) {
    tokens->fresh = UINT64_MAX;
    tokens->cache_read = UINT64_MAX;
    tokens->cache_write_short = UINT64_MAX;
    tokens->cache_write_long = UINT64_MAX;
    tokens->out = UINT64_MAX;
}

static void wide_add(costs_wide_slot slot, uint64_t addend) {
    if ((*slot.overflow & slot.bit) != 0) return;
    if (*slot.low > UINT64_MAX - addend) {
        if (*slot.high == UINT64_MAX) {
            *slot.overflow |= slot.bit;
            return;
        }
        (*slot.high)++;
    }
    *slot.low += addend;
}

static void wide_sub(costs_wide_slot slot, uint64_t subtrahend) {
    if ((*slot.overflow & slot.bit) != 0) return;
    if (*slot.low < subtrahend) {
        if (*slot.high == 0) {
            *slot.low = 0;
            return;
        }
        (*slot.high)--;
    }
    *slot.low -= subtrahend;
}

static bool token_overflows(const costs_figures_high *high) {
    uint16_t mask = COSTS_OVER_FRESH | COSTS_OVER_CACHE_READ | COSTS_OVER_CACHE_WRITE_SHORT |
                    COSTS_OVER_CACHE_WRITE_LONG | COSTS_OVER_OUT;
    if (high == NULL) return false;
    if ((high->overflow & mask) != 0) return true;
    return high->fresh != 0 || high->cache_read != 0 || high->cache_write_short != 0 ||
           high->cache_write_long != 0 || high->out != 0;
}

static bool field_overflows(const costs_figures_high *high, uint64_t high_word, uint16_t bit) {
    return high != NULL && ((high->overflow & bit) != 0 || high_word != 0);
}

static uint8_t known_if_fits(uint8_t known, uint8_t bit, bool overflows) {
    return overflows ? 0 : (known & bit);
}

static uint8_t view_known_mask(const costs_figures *src, const costs_figures_high *high) {
    uint8_t known = 0;
    uint64_t price_high = high == NULL ? 0 : high->list_price;
    uint64_t money_high = high == NULL ? 0 : high->money_paid;
    uint64_t share_high = high == NULL ? 0 : high->share_ppm;
    known |= known_if_fits(src->known, CREW_COST_KNOWN_TOKENS, token_overflows(high));
    known |= known_if_fits(src->known, CREW_COST_KNOWN_PRICE, field_overflows(high, price_high, COSTS_OVER_PRICE));
    known |= known_if_fits(src->known, CREW_COST_KNOWN_MONEY, field_overflows(high, money_high, COSTS_OVER_MONEY));
    known |= known_if_fits(src->known, CREW_COST_KNOWN_SHARE, field_overflows(high, share_high, COSTS_OVER_SHARE));
    return known;
}

static bool ended_is_known(const costs_figures *src, const costs_figures_high *high) {
    uint64_t ended_high = high == NULL ? 0 : high->ended_total;
    return src->ended_tokens_known != 0 && !field_overflows(high, ended_high, COSTS_OVER_ENDED);
}

void costs_figures_to_view(const costs_figures *src, const costs_figures_high *high, costs_figures_view *result) {
    uint8_t known = view_known_mask(src, high);
    bool ended_known = ended_is_known(src, high);
    *result = (costs_figures_view){
        .tokens = src->tokens,
        .list_price = (known & CREW_COST_KNOWN_PRICE) != 0 ? src->list_price : UINT64_MAX,
        .money_paid = (known & CREW_COST_KNOWN_MONEY) != 0 ? src->money_paid : UINT64_MAX,
        .share_ppm = (known & CREW_COST_KNOWN_SHARE) != 0 ? src->share_ppm : UINT64_MAX,
        .runs = src->runs,
        .unknown_price_runs = src->unknown_price_runs,
        .unknown_money_runs = src->unknown_money_runs,
        .unknown_share_runs = src->unknown_share_runs,
        .known = known,
        .ended_tokens_known = ended_known ? 1 : 0,
    };
    if ((known & CREW_COST_KNOWN_TOKENS) == 0) set_unknown_tokens(&result->tokens);
    if (!ended_known) result->tokens.ended_total = UINT64_MAX;
}

static uint64_t clamp_event_amount(uint64_t value) {
    return value > (uint64_t)INT64_MAX ? (uint64_t)INT64_MAX : value;
}

static uint8_t cost_known_mask(const costs_run *run) {
    uint8_t known = run->figures.known;
    if (run->money_overflow != 0) known &= (CREW_COST_KNOWN_ALL ^ CREW_COST_KNOWN_MONEY);
    return known;
}

static void fill_cost_tokens(const costs_tokens *tokens, bool has_tokens, crew_seat_cost *event) {
    if (!has_tokens) return;
    event->fresh_tokens = clamp_event_amount(tokens->fresh);
    event->cache_read_tokens = clamp_event_amount(tokens->cache_read);
    event->cache_write_short_tokens = clamp_event_amount(tokens->cache_write_short);
    event->cache_write_long_tokens = clamp_event_amount(tokens->cache_write_long);
    event->out_tokens = clamp_event_amount(tokens->out);
}

void costs_row_to_cost_event(const costs_run *run, crew_seat_cost *event) {
    uint8_t out_known = cost_known_mask(run);
    bool has_price = (out_known & CREW_COST_KNOWN_PRICE) != 0;
    bool has_money = (out_known & CREW_COST_KNOWN_MONEY) != 0;
    bool has_share = (out_known & CREW_COST_KNOWN_SHARE) != 0;
    uint32_t share_ppm = core_at_most_u32(run->figures.share_ppm, UINT32_MAX);
    *event = (crew_seat_cost){.run = run->run, .item = run->item, .goal = run->goal, .account = run->account,
                              .list_price = has_price ? clamp_event_amount(run->figures.list_price) : 0,
                              .money_paid = has_money ? clamp_event_amount(run->figures.money_paid) : 0,
                              .share_ppm = has_share ? share_ppm : 0, .known = out_known};
    fill_cost_tokens(&run->figures.tokens, (out_known & CREW_COST_KNOWN_TOKENS) != 0, event);
}

static void note_started_in_figures(costs_figures *figures) {
    figures->runs = costs_sat_add_u32(figures->runs, 1);
    figures->unknown_price_runs = costs_sat_add_u32(figures->unknown_price_runs, 1);
    figures->unknown_money_runs = costs_sat_add_u32(figures->unknown_money_runs, 1);
    figures->unknown_share_runs = costs_sat_add_u32(figures->unknown_share_runs, 1);
}

void costs_note_run_started(costs_book *book, costs_run *run) {
    costs_day_slot *day_slot = NULL;
    costs_talk *talk = NULL;
    costs_goal *goal = NULL;
    if (run->is_talk != 0) {
        day_slot = costs_day_get(book, run->person, run->day);
        talk = costs_talk_slot(book, run);
        if (day_slot != NULL) note_started_in_figures(&day_slot->figures);
        note_started_in_figures(&talk->figures);
        return;
    }
    goal = costs_goal_slot(book, run->goal, run->run);
    if (goal == NULL) {
        book->dropped_goals = costs_sat_add_u32(book->dropped_goals, 1);
        return;
    }
    goal->unknown_price_runs = costs_sat_add_u32(goal->unknown_price_runs, 1);
}

static void sub_tokens(costs_acc acc, const costs_tokens *old_tokens) {
    costs_wide_slot fresh = {&acc.figures->tokens.fresh, &acc.high->fresh, &acc.high->overflow, COSTS_OVER_FRESH};
    costs_wide_slot read = {&acc.figures->tokens.cache_read, &acc.high->cache_read, &acc.high->overflow,
                            COSTS_OVER_CACHE_READ};
    costs_wide_slot write_short = {&acc.figures->tokens.cache_write_short, &acc.high->cache_write_short,
                                   &acc.high->overflow, COSTS_OVER_CACHE_WRITE_SHORT};
    costs_wide_slot write_long = {&acc.figures->tokens.cache_write_long, &acc.high->cache_write_long,
                                  &acc.high->overflow, COSTS_OVER_CACHE_WRITE_LONG};
    costs_wide_slot out = {&acc.figures->tokens.out, &acc.high->out, &acc.high->overflow, COSTS_OVER_OUT};
    wide_sub(fresh, old_tokens->fresh);
    wide_sub(read, old_tokens->cache_read);
    wide_sub(write_short, old_tokens->cache_write_short);
    wide_sub(write_long, old_tokens->cache_write_long);
    wide_sub(out, old_tokens->out);
}

static void add_tokens(costs_acc acc, const costs_tokens *new_tokens) {
    costs_wide_slot fresh = {&acc.figures->tokens.fresh, &acc.high->fresh, &acc.high->overflow, COSTS_OVER_FRESH};
    costs_wide_slot read = {&acc.figures->tokens.cache_read, &acc.high->cache_read, &acc.high->overflow,
                            COSTS_OVER_CACHE_READ};
    costs_wide_slot write_short = {&acc.figures->tokens.cache_write_short, &acc.high->cache_write_short,
                                   &acc.high->overflow, COSTS_OVER_CACHE_WRITE_SHORT};
    costs_wide_slot write_long = {&acc.figures->tokens.cache_write_long, &acc.high->cache_write_long,
                                  &acc.high->overflow, COSTS_OVER_CACHE_WRITE_LONG};
    costs_wide_slot out = {&acc.figures->tokens.out, &acc.high->out, &acc.high->overflow, COSTS_OVER_OUT};
    wide_add(fresh, new_tokens->fresh);
    wide_add(read, new_tokens->cache_read);
    wide_add(write_short, new_tokens->cache_write_short);
    wide_add(write_long, new_tokens->cache_write_long);
    wide_add(out, new_tokens->out);
}

static void update_tokens_in_figures(costs_acc acc, const costs_tokens *old_tokens, bool was_known,
                                     const costs_tokens *new_tokens) {
    if (was_known) sub_tokens(acc, old_tokens);
    add_tokens(acc, new_tokens);
    acc.figures->known |= CREW_COST_KNOWN_TOKENS;
}

void costs_apply_tokens(costs_book *book, costs_run *run, const costs_tokens *tokens) {
    costs_tokens old_tokens = run->figures.tokens;
    bool was_known = (run->figures.known & CREW_COST_KNOWN_TOKENS) != 0;
    costs_day_slot *day_slot = NULL;
    costs_talk *talk = NULL;
    run->figures.tokens.fresh = tokens->fresh;
    run->figures.tokens.cache_read = tokens->cache_read;
    run->figures.tokens.cache_write_short = tokens->cache_write_short;
    run->figures.tokens.cache_write_long = tokens->cache_write_long;
    run->figures.tokens.out = tokens->out;
    run->figures.known |= CREW_COST_KNOWN_TOKENS;
    if (run->is_talk == 0) return;
    day_slot = costs_day_find_mut(book, run->person, run->day);
    talk = costs_talk_of_run(book, run);
    if (day_slot != NULL) update_tokens_in_figures((costs_acc){&day_slot->figures, &day_slot->high}, &old_tokens, was_known, tokens);
    if (talk != NULL) update_tokens_in_figures((costs_acc){&talk->figures, &talk->high}, &old_tokens, was_known, tokens);
}

static void update_ended_total(costs_acc acc, uint64_t old_total, bool was_known, uint64_t ended_total) {
    costs_wide_slot slot = {&acc.figures->tokens.ended_total, &acc.high->ended_total, &acc.high->overflow,
                            COSTS_OVER_ENDED};
    if (was_known) wide_sub(slot, old_total);
    wide_add(slot, ended_total);
    acc.figures->ended_tokens_known = 1;
}

void costs_apply_ended_total(costs_book *book, costs_run *run, uint64_t ended_total) {
    uint64_t old_total = run->figures.tokens.ended_total;
    bool was_known = run->figures.ended_tokens_known != 0;
    costs_day_slot *day_slot = NULL;
    costs_talk *talk = NULL;
    run->figures.tokens.ended_total = ended_total;
    run->figures.ended_tokens_known = 1;
    if (run->is_talk == 0) return;
    day_slot = costs_day_find_mut(book, run->person, run->day);
    talk = costs_talk_of_run(book, run);
    if (day_slot != NULL) update_ended_total((costs_acc){&day_slot->figures, &day_slot->high}, old_total, was_known, ended_total);
    if (talk != NULL) update_ended_total((costs_acc){&talk->figures, &talk->high}, old_total, was_known, ended_total);
}

static void update_price_in_figures(costs_acc acc, uint64_t old_price, bool was_known, uint64_t list_price) {
    costs_wide_slot slot = {&acc.figures->list_price, &acc.high->list_price, &acc.high->overflow, COSTS_OVER_PRICE};
    if (was_known) {
        wide_sub(slot, old_price);
    } else if (acc.figures->unknown_price_runs > 0) {
        acc.figures->unknown_price_runs--;
    }
    wide_add(slot, list_price);
    acc.figures->known |= CREW_COST_KNOWN_PRICE;
}

void costs_apply_price(costs_book *book, costs_run *run, uint64_t list_price) {
    uint64_t old_price = run->figures.list_price;
    bool was_known = (run->figures.known & CREW_COST_KNOWN_PRICE) != 0;
    costs_goal *goal = NULL;
    costs_day_slot *day_slot = NULL;
    costs_talk *talk = NULL;
    run->figures.list_price = list_price;
    run->figures.known |= CREW_COST_KNOWN_PRICE;
    if (run->is_talk == 0) {
        goal = costs_goal_of_run(book, run);
        if (!was_known && goal != NULL && goal->unknown_price_runs > 0) goal->unknown_price_runs--;
        return;
    }
    day_slot = costs_day_find_mut(book, run->person, run->day);
    talk = costs_talk_of_run(book, run);
    if (day_slot != NULL) update_price_in_figures((costs_acc){&day_slot->figures, &day_slot->high}, old_price, was_known, list_price);
    if (talk != NULL) update_price_in_figures((costs_acc){&talk->figures, &talk->high}, old_price, was_known, list_price);
}

static void update_money_in_figures(costs_acc acc, uint64_t old_money, bool was_known, uint64_t money_paid) {
    costs_wide_slot slot = {&acc.figures->money_paid, &acc.high->money_paid, &acc.high->overflow, COSTS_OVER_MONEY};
    if (was_known) {
        wide_sub(slot, old_money);
    } else if (acc.figures->unknown_money_runs > 0) {
        acc.figures->unknown_money_runs--;
    }
    wide_add(slot, money_paid);
    acc.figures->known |= CREW_COST_KNOWN_MONEY;
}

void costs_apply_money(costs_book *book, costs_run *run, uint64_t money_paid) {
    uint64_t old_money = run->figures.money_paid;
    bool was_known = (run->figures.known & CREW_COST_KNOWN_MONEY) != 0;
    costs_day_slot *day_slot = NULL;
    costs_talk *talk = NULL;
    run->figures.money_paid = money_paid;
    run->figures.known |= CREW_COST_KNOWN_MONEY;
    if (run->is_talk == 0) return;
    day_slot = costs_day_find_mut(book, run->person, run->day);
    talk = costs_talk_of_run(book, run);
    if (day_slot != NULL) update_money_in_figures((costs_acc){&day_slot->figures, &day_slot->high}, old_money, was_known, money_paid);
    if (talk != NULL) update_money_in_figures((costs_acc){&talk->figures, &talk->high}, old_money, was_known, money_paid);
}

static void clear_money_in_figures(costs_acc acc, uint64_t old_money) {
    uint8_t keep = CREW_COST_KNOWN_ALL ^ CREW_COST_KNOWN_MONEY;
    costs_wide_slot slot = {&acc.figures->money_paid, &acc.high->money_paid, &acc.high->overflow, COSTS_OVER_MONEY};
    wide_sub(slot, old_money);
    acc.figures->unknown_money_runs = costs_sat_add_u32(acc.figures->unknown_money_runs, 1);
    if (acc.figures->unknown_money_runs >= acc.figures->runs) acc.figures->known &= keep;
}

void costs_clear_money(costs_book *book, costs_run *run) {
    uint64_t old_money = run->figures.money_paid;
    bool was_known = (run->figures.known & CREW_COST_KNOWN_MONEY) != 0;
    uint8_t keep = CREW_COST_KNOWN_ALL ^ CREW_COST_KNOWN_MONEY;
    costs_day_slot *day_slot = NULL;
    costs_talk *talk = NULL;
    run->figures.money_paid = 0;
    run->figures.known &= keep;
    run->money_overflow = 1;
    if (!was_known || run->is_talk == 0) return;
    day_slot = costs_day_find_mut(book, run->person, run->day);
    talk = costs_talk_of_run(book, run);
    if (day_slot != NULL) clear_money_in_figures((costs_acc){&day_slot->figures, &day_slot->high}, old_money);
    if (talk != NULL) clear_money_in_figures((costs_acc){&talk->figures, &talk->high}, old_money);
}

static void update_goal_share(costs_book *book, const costs_run *run, uint64_t old_share, bool was_known) {
    costs_goal *goal = costs_goal_of_run(book, run);
    uint16_t overflow = 0;
    costs_wide_slot slot;
    if (goal == NULL) return;
    overflow = goal->used_overflow;
    slot = (costs_wide_slot){&goal->used_ppm, &goal->used_ppm_high, &overflow, 1};
    if (was_known) wide_sub(slot, old_share);
    wide_add(slot, run->figures.share_ppm);
    goal->used_overflow = overflow != 0 ? 1 : 0;
}

static void update_share_in_figures(costs_acc acc, uint64_t old_share, bool was_known, uint32_t share_ppm) {
    costs_wide_slot slot = {&acc.figures->share_ppm, &acc.high->share_ppm, &acc.high->overflow, COSTS_OVER_SHARE};
    if (was_known) {
        wide_sub(slot, old_share);
    } else if (acc.figures->unknown_share_runs > 0) {
        acc.figures->unknown_share_runs--;
    }
    wide_add(slot, share_ppm);
    acc.figures->known |= CREW_COST_KNOWN_SHARE;
}

void costs_apply_share(costs_book *book, costs_run *run, uint32_t share_ppm) {
    uint64_t old_share = run->figures.share_ppm;
    bool was_known = (run->figures.known & CREW_COST_KNOWN_SHARE) != 0;
    costs_day_slot *day_slot = NULL;
    costs_talk *talk = NULL;
    run->figures.share_ppm = share_ppm;
    run->figures.known |= CREW_COST_KNOWN_SHARE;
    run->share_missing = 0;
    if (run->is_talk == 0) {
        update_goal_share(book, run, old_share, was_known);
        return;
    }
    day_slot = costs_day_find_mut(book, run->person, run->day);
    talk = costs_talk_of_run(book, run);
    if (day_slot != NULL) update_share_in_figures((costs_acc){&day_slot->figures, &day_slot->high}, old_share, was_known, share_ppm);
    if (talk != NULL) update_share_in_figures((costs_acc){&talk->figures, &talk->high}, old_share, was_known, share_ppm);
}
