#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/jdom/jdom.h"

#include "systems/money/money/costs_ask/src/costs_ask_part.h"

enum { COSTS_ASK_CENTS_MAX = 100000000, COSTS_ASK_PERCENT_MAX = 10000 };

typedef struct costs_ask_given {
    money_costs_rate_set said;
    core_str_t reason;
    int64_t amount;
    bool has_amount;
    bool none;
    bool ends;
    uint8_t days;
} costs_ask_given;

static uint8_t how_of(const costs_ask_work *work, uint32_t line) {
    return work->input->book->line[line - 1].how;
}

static void read_paid(costs_ask_work *work, costs_ask_given *given) {
    core_str_t paid = {0};
    if (!costs_ask_string(work, "paid", &paid, NULL)) return;
    if (costs_words_same(paid, core_str_from_cstr("cash"))) given->said.paid = MONEY_COSTS_PAID_CASH;
    else if (costs_words_same(paid, core_str_from_cstr("bank"))) given->said.paid = MONEY_COSTS_PAID_BANK;
    else args_fail(work->input->reader, "paid: cash or bank.");
}

static void read_figures(costs_ask_work *work, costs_ask_given *given) {
    uint8_t how = how_of(work, given->said.line);
    int64_t high = how == MONEY_COSTS_SHARE_OF_DOOR ? COSTS_ASK_PERCENT_MAX : COSTS_ASK_CENTS_MAX;
    int64_t vat = 0;
    given->has_amount = costs_ask_hundredths(work, "amount", high, &given->amount);
    given->none = costs_ask_flag(work, "none");
    given->ends = costs_ask_flag(work, "ends");
    given->said.estimated = costs_ask_flag(work, "about") ? 1 : 0;
    if (costs_ask_hundredths(work, "vat", COSTS_ASK_PERCENT_MAX, &vat)) {
        given->said.vat = core_at_most_u16((uint64_t)vat, COSTS_ASK_PERCENT_MAX);
    } else if (given->has_amount && !args_failing(work->input->reader)) {
        args_fail(work->input->reader, "vat: required with an amount (the percent contained in it, 0 for none).");
    }
}

static bool one_of_three(const costs_ask_given *given) {
    bool two = (given->has_amount && given->none) || (given->has_amount && given->ends) || (given->none && given->ends);
    return !two && (given->has_amount || given->none || given->ends);
}

static void whole_end(costs_ask_work *work, const costs_ask_given *given) {
    args_reader *reader = work->input->reader;
    if (!given->ends || (args_value(reader, "days") == NULL && args_value(reader, "kind") == NULL)) return;
    args_fail(reader, "a line ends for every day and every kind of night; for one kind or one weekday say none true or "
                      "amount 0.");
}

static void read_given(costs_ask_work *work, costs_ask_given *given) {
    costs_ask_date(work, "from", &given->said.since_day);
    read_figures(work, given);
    read_paid(work, given);
    if (!costs_ask_words(work, "reason", MONEY_COSTS_REASON_MAX, &given->reason) && args_failing(work->input->reader)) return;
    costs_ask_days(work, &given->days);
    if (args_failing(work->input->reader)) return;
    if (!one_of_three(given)) {
        args_fail(work->input->reader, "give exactly one of amount, none true or ends true.");
        return;
    }
    whole_end(work, given);
}

static bool month_holds(costs_ask_work *work, const costs_ask_given *given) {
    if (how_of(work, given->said.line) != MONEY_COSTS_PER_MONTH) return true;
    if (!costs_month_start(given->said.since_day)) {
        costs_ask_refuse(work, "a line per month starts and ends on the first of a month. Nothing changed.");
        return false;
    }
    if (given->days != MONEY_COSTS_WEEKDAYS_ALL || !costs_no_id(given->said.series)) {
        costs_ask_refuse(work, "a line per month has no weekdays and no kind of night. Nothing changed.");
        return false;
    }
    return true;
}

static bool may_rate(costs_ask_work *work, const costs_ask_given *given) {
    int32_t later = 0;
    if (costs_comes_once(work->input->book, given->said.line)) {
        costs_ask_refuse(work, "a cost that comes once has no rate. Nothing changed.");
        return false;
    }
    if (!month_holds(work, given)) return false;
    if (given->ends) later = costs_rate_later_than(work->input->book, given->said.line, given->said.series,
                                                   given->said.since_day);
    if (later == 0) return true;
    costs_ask_refuse(work, "a rate from ");
    costs_words_day(work->text, later);
    costs_words_text(work->text, " is stored, later than this end. Nothing changed.");
    return false;
}

static void fill(money_costs_rate_set *said, const costs_ask_given *given) {
    said->state = given->ends ? MONEY_COSTS_RATE_IS_ENDED : MONEY_COSTS_RATE_IS_SET;
    said->amount_days = given->has_amount ? given->days : 0;
    said->none_days = given->none ? given->days : 0;
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        said->amounts[day] = given->has_amount && (given->days & (1u << day)) != 0 ? given->amount : 0;
    }
    if (!given->has_amount) {
        said->vat = 0;
        said->estimated = 0;
    }
}

static uint8_t paid_of(const costs_book *book, uint32_t fact) {
    for (uint32_t index = 0; index < book->n_rates && index < COSTS_RATES_CAP; index++) {
        if (book->rate[index].said.fact == fact) return book->rate[index].said.paid;
    }
    return MONEY_COSTS_PAID_UNSAID;
}

static bool day_as_said(const costs_ask_work *work, const money_costs_rate_set *said, uint32_t day) {
    costs_when when = {.day = said->since_day, .weekday = core_at_most_u8(day, MONEY_COSTS_WEEKDAYS - 1u)};
    costs_rate_answer now;
    memcpy(when.series, said->series, sizeof when.series);
    now = costs_rate_own(work->input->book, said->line, &when);
    if (said->state == MONEY_COSTS_RATE_IS_ENDED) return now.kind == COSTS_RATE_END;
    if ((said->none_days & (1u << day)) != 0) return now.kind == COSTS_RATE_NONE;
    return now.kind == COSTS_RATE_AMOUNT && now.amount == said->amounts[day] && now.vat == said->vat &&
           now.estimated == (said->estimated != 0) && paid_of(work->input->book, now.fact) == said->paid;
}

static bool already(const costs_ask_work *work, const money_costs_rate_set *said, uint8_t days) {
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        if ((days & (1u << day)) != 0 && !day_as_said(work, said, day)) return false;
    }
    return true;
}

static void put_value(costs_ask_work *work, const costs_ask_given *given) {
    if (given->none) {
        costs_words_text(work->text, "no rate");
        return;
    }
    if (how_of(work, given->said.line) == MONEY_COSTS_SHARE_OF_DOOR) {
        costs_words_percent(work->text, core_at_most_u32((uint64_t)given->amount, COSTS_ASK_PERCENT_MAX));
    } else {
        costs_words_cents(work->text, given->amount);
        costs_words_text(work->text, " EUR");
    }
    costs_words_text(work->text, " (VAT ");
    costs_words_percent(work->text, given->said.vat);
    costs_words_text(work->text, given->said.estimated != 0 ? ", about)" : ")");
    costs_words_paid(work->text, given->said.paid);
}

static void describe(costs_ask_work *work, const costs_ask_given *given) {
    costs_words_text(work->text, "\"");
    core_buf_put_str(work->text, costs_words_name(work->input->book, given->said.line));
    costs_words_text(work->text, "\" from ");
    costs_words_day(work->text, given->said.since_day);
    costs_words_text(work->text, ", ");
    costs_words_weekdays(work->text, given->days);
    costs_words_text(work->text, ", ");
    costs_words_kind(work->text, work->input->venue, given->said.series);
    costs_words_text(work->text, ": ");
    if (given->ends) costs_words_text(work->text, "the line ends, no cost and not named");
    else put_value(work, given);
    costs_words_text(work->text, ".");
}

static bool new_for_the_kind(const costs_ask_work *work, const costs_ask_given *given) {
    if (costs_no_id(given->said.series) || given->ends) return false;
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        costs_when when = {.day = given->said.since_day, .weekday = core_at_most_u8(day, MONEY_COSTS_WEEKDAYS - 1u)};
        memcpy(when.series, given->said.series, sizeof when.series);
        if ((given->days & (1u << day)) == 0) continue;
        if (costs_rate_own(work->input->book, given->said.line, &when).kind != COSTS_RATE_SILENT) return false;
    }
    return true;
}

static void put_keeps(costs_ask_work *work, const costs_ask_given *given) {
    costs_words_text(work->text, "\nNo night changes now; ");
    costs_words_kind_name(work->text, work->input->venue, given->said.series);
    costs_words_text(work->text, " keeps ");
    if (given->none) costs_words_text(work->text, "no rate");
    else if (how_of(work, given->said.line) == MONEY_COSTS_SHARE_OF_DOOR)
        costs_words_percent(work->text, core_at_most_u32((uint64_t)given->amount, COSTS_ASK_PERCENT_MAX));
    else costs_words_cents(work->text, given->amount);
    costs_words_text(work->text, " also when the general rate changes.");
}

static void write_rate(costs_ask_work *work, const costs_ask_given *given) {
    money_costs_rate_set *said = &work->plan->rate;
    *said = given->said;
    said->fact = costs_ask_next(work);
    said->person = work->input->person;
    said->reason_bytes = core_at_most_u16(given->reason.len, MONEY_COSTS_REASON_MAX);
    work->plan->tail = given->reason;
    work->plan->kind = MONEY_COSTS_RATE_SET;
    work->plan->count = 1;
}

static void apply(costs_ask_work *work, costs_ask_given *given) {
    uint32_t line = given->said.line;
    costs_ask_old changed;
    fill(&given->said, given);
    if (already(work, &given->said, given->days)) {
        costs_ask_unchanged(work);
        return;
    }
    if (!costs_ask_room(work, work->input->book->n_rates, COSTS_RATES_CAP, 1)) return;
    given->said.fact = costs_ask_next(work);
    describe(work, given);
    changed = costs_ask_rate_changes(work, &given->said);
    costs_ask_put_rate_changes(work, &given->said, &changed);
    if (changed.nights == 0 && new_for_the_kind(work, given)) put_keeps(work, given);
    if (costs_ask_settle(work, work->input->book->line[line - 1].fact)) write_rate(work, given);
}

void costs_ask_rate(costs_ask_work *work) {
    static const char *const names[] = {"line", "from", "amount", "none", "ends", "about", "vat", "paid", "reason",
                                        "days", "kind", "confirm", "seen", "take_back"};
    costs_ask_given given = {0};
    if (!costs_ask_known(work, names, sizeof names / sizeof names[0])) return;
    if (work->back) {
        costs_ask_rate_back(work);
        return;
    }
    given.said.line = costs_ask_line(work, "line");
    if (given.said.line == 0) return;
    read_given(work, &given);
    if (args_failing(work->input->reader) || !costs_ask_series(work, given.said.series)) return;
    if (may_rate(work, &given)) apply(work, &given);
}
