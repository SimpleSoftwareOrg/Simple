#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/money/money/costs_enter/src/costs_enter_part.h"

static void note_rate(costs_enter_rate_search *found, const costs_rate_answer *rate) {
    if (found->met != 0 && (rate->kind != found->rate.kind || rate->amount != found->rate.amount)) found->two = true;
    if (found->met != 0 && rate->vat != found->rate.vat) found->two_vat = true;
    found->rate = *rate;
    found->met++;
}

static void rate_of_series(const costs_enter_call *call, const uint8_t series[MONEY_COSTS_ID_BYTES],
                           costs_enter_rate_search *found) {
    costs_when when = {.day = call->night};
    costs_rate_answer rate;
    when.weekday = call->how == MONEY_COSTS_PER_MONTH ? 0 : costs_weekday(call->night);
    memcpy(when.series, series, sizeof when.series);
    rate = costs_rate_for(call->work.input->book, call->line, &when);
    note_rate(found, &rate);
}

costs_enter_rate_search costs_enter_rate_of_night(costs_enter_call *call) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    costs_night_cursor cursor = {.step = 0};
    costs_enter_rate_search found = {.met = 0};
    while (costs_enter_next_event(call, call->night, &cursor)) {
        const costs_night_event *met = &call->room->met;
        bool meant = costs_no_id(call->said.event) ? !met->cancelled : costs_same_id(met->held.identity, call->said.event);
        if (meant) rate_of_series(call, met->held.series, &found);
    }
    if (found.met == 0) rate_of_series(call, every, &found);
    return found;
}

static const int32_t costs_enter_round_half = 2;

int64_t costs_enter_quarters_at(uint32_t number, int64_t amount) {
    int64_t product = (int64_t)number * amount;
    int64_t half = MONEY_COSTS_QUARTERS / costs_enter_round_half;
    return (product + (product < 0 ? -half : half)) / MONEY_COSTS_QUARTERS;
}

static bool give_the_amount(costs_enter_call *call, const char *words) {
    costs_ask_refuse(&call->work, words);
    costs_words_text(call->work.text, " Give amount. Nothing changed.");
    return false;
}

static bool amount_from_rate(costs_enter_call *call) {
    costs_enter_rate_search found;
    int64_t amount;
    if (call->how == MONEY_COSTS_PER_MONTH || call->how == MONEY_COSTS_SHARE_OF_DOOR)
        return give_the_amount(call, "this line is not counted by number.");
    found = costs_enter_rate_of_night(call);
    if (found.two) return give_the_amount(call, "that night has two rates for this line.");
    if (found.rate.kind != COSTS_RATE_AMOUNT) return give_the_amount(call, "there is no rate for that night.");
    amount = costs_enter_quarters_at(call->said.number, found.rate.amount);
    if (amount > MONEY_COSTS_CENTS_MAX || amount < -MONEY_COSTS_CENTS_MAX)
        return give_the_amount(call, "number times rate is above the limit.");
    call->said.amount_cents = amount;
    return true;
}

static bool amount_shown_at_the_yes(costs_enter_call *call) {
    if (!call->work.confirmed || call->has_amount) return true;
    costs_ask_refuse(&call->work, "confirm needs amount, the sum the look showed. Send amount ");
    costs_enter_amount(call->work.text, call->said.amount_cents);
    costs_words_text(call->work.text, " with confirm and seen. Nothing changed.");
    return false;
}

bool costs_enter_same_figures(const money_costs_entry_set *old, const money_costs_entry_set *said) {
    if (old->amount_cents != said->amount_cents || old->number != said->number || old->has_number != said->has_number)
        return false;
    return old->vat == said->vat && old->paid == said->paid && old->state == said->state;
}

static bool same_as_stored(const costs_enter_call *call) {
    const money_costs_entry_set *old = call->old == NULL ? NULL : &call->old->said;
    const money_costs_entry_set *said = &call->said;
    if (old == NULL || call->moved || call->work.back) return false;
    if (!costs_enter_same_figures(old, said)) return false;
    return core_str_eq(costs_words_stored(call->old->reason, MONEY_COSTS_REASON_MAX), call->reason);
}

bool costs_enter_build(costs_enter_call *call) {
    const costs_book *book = call->work.input->book;
    uint8_t why;
    if (!call->work.back && !call->has_amount && !amount_from_rate(call)) return false;
    if (!call->work.back && !amount_shown_at_the_yes(call)) return false;
    call->said.fact = costs_entry_last(book) + 1u;
    call->said.person = call->work.input->person;
    call->said.reason_bytes = core_at_most_u16(call->reason.len, MONEY_COSTS_REASON_MAX);
    if (same_as_stored(call)) {
        costs_ask_unchanged(&call->work);
        return false;
    }
    why = costs_entry_refused(book, &call->said);
    if (why == COSTS_ENTRY_STANDS) return true;
    costs_enter_refused(call, why);
    return false;
}
