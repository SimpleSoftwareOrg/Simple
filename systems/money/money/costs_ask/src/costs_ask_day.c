#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argday/argday.h"
#include "systems/money/money/costs_ask/src/costs_ask_part.h"
#include "systems/money/money/costs_night/costs_night.h"

static bool has_event(const money_venue_venue *venue, int32_t day, bool *cancelled) {
    costs_night_cursor cursor = {.step = 0};
    costs_night_event met;
    while (costs_night_next_event(venue, day, &cursor, &met)) {
        *cancelled = met.cancelled;
        if (!met.cancelled) return true;
    }
    return *cancelled;
}

static bool gross_of(const money_sales_shared_night *sales, int64_t *gross) {
    int64_t total = 0;
    if (__builtin_add_overflow(sales->bar_cents, sales->door_cents, &total)) return false;
    return !__builtin_add_overflow(total, sales->other_reg_cents, gross);
}

static void describe_till(costs_ask_work *work, const money_sales_shared_night *sales) {
    int64_t gross = 0;
    costs_words_text(work->text, ": only the till. ");
    if (gross_of(sales, &gross)) {
        costs_words_cents(work->text, gross);
        costs_words_text(work->text, " EUR of income counts");
    } else {
        costs_words_text(work->text, "The income counts");
    }
    costs_words_text(work->text, ", no staff and no costs are asked. Costs that are entered already stay.");
}

static void describe_day(costs_ask_work *work, const money_costs_day_set *said,
                         const money_sales_shared_night *sales) {
    costs_words_long_day(work->text, said->day);
    if (said->state == MONEY_COSTS_DAY_IS_TILL) describe_till(work, sales);
    else costs_words_text(work->text, ": a night. Its staff and costs are asked.");
}

static bool event_refused(costs_ask_work *work, int32_t day) {
    bool cancelled = false;
    if (!has_event(work->input->venue, day, &cancelled)) return false;
    costs_ask_refuse(work, cancelled ? "the event of this day was cancelled, so no staff and no costs are asked. Nothing changed."
                                     : "this day has an event in the calendar. Nothing changed.");
    return true;
}

static bool day_refused(costs_ask_work *work, int32_t day, const money_sales_shared_night **sales) {
    if (day > work->input->today) {
        costs_ask_refuse(work, "this day is later than today. Nothing changed.");
        return true;
    }
    if (day < MONEY_COSTS_DAYS_FIRST) {
        costs_ask_refuse(work, "only days from 2020-01-01 on can be marked. Nothing changed.");
        return true;
    }
    if (event_refused(work, day)) return true;
    *sales = money_sales_shared_night_of(work->input->sales, day);
    if (*sales == NULL || (*sales)->source == MONEY_SOURCE_NONE) {
        costs_ask_refuse(work, "this day has no sales. Nothing changed.");
        return true;
    }
    return false;
}

static void write_day(costs_ask_work *work, money_costs_day_set said) {
    said.fact = costs_ask_next(work);
    said.person = work->input->person;
    work->plan->day = said;
    work->plan->kind = MONEY_COSTS_DAY_SET;
    work->plan->count = 1;
}

static void finish_day(costs_ask_work *work, money_costs_day_set said, uint32_t current) {
    size_t said_bytes = core_buf_len(work->text);
    if (costs_ask_settle(work, current)) {
        write_day(work, said);
        return;
    }
    if (work->plan->outcome != MONEY_OUTCOME_READ) return;
    work->plan->look.stands = true;
    work->plan->look.seen = current;
    work->plan->look.said_bytes = said_bytes;
}

static void apply_day(costs_ask_work *work, money_costs_day_set said) {
    const money_sales_shared_night *sales = NULL;
    uint8_t current = costs_day_said(work->input->book, said.day);
    uint32_t used = current == 0 ? work->input->book->n_days : 0;
    if (day_refused(work, said.day, &sales)) return;
    if (current == said.state) {
        costs_ask_unchanged(work);
        return;
    }
    if (!costs_ask_room(work, used, COSTS_DAYS_CAP, 1)) return;
    describe_day(work, &said, sales);
    finish_day(work, said, work->input->book->last_fact);
}

void costs_ask_day(costs_ask_work *work) {
    static const char *const names[] = {"date", "only_till", "confirm", "seen"};
    args_field day_field = {.name = "date", .missing = "date: required.",
                            .wrong = "date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."};
    args_field till_field = {.name = "only_till", .missing = "only_till: required, true or false.",
                             .wrong = "only_till: true or false."};
    money_costs_day_set said = {0};
    bool only_till = false;
    if (!costs_ask_known(work, names, sizeof names / sizeof names[0])) return;
    if (argday_day_2000(work->input->reader, &day_field, &said.day) != ARGS_GIVEN) return;
    if (args_bool(work->input->reader, &till_field, &only_till) != ARGS_GIVEN) return;
    said.state = only_till ? MONEY_COSTS_DAY_IS_TILL : MONEY_COSTS_DAY_IS_NIGHT;
    if (!args_failing(work->input->reader)) apply_day(work, said);
}
