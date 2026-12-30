#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/money/money/costs_ask/src/costs_ask_part.h"

typedef struct costs_ask_meant {
    uint32_t line;
    int32_t since;
    uint8_t series[MONEY_COSTS_ID_BYTES];
    uint8_t days;
    bool days_given;
} costs_ask_meant;

static bool only_the_fact(costs_ask_work *work, const char *const *names, uint8_t count) {
    for (uint8_t index = 0; index < count; index++) {
        if (args_value(work->input->reader, names[index]) == NULL) continue;
        args_fail(work->input->reader, "take_back: name only what was said (line, from, kind, days), no new values.");
        return false;
    }
    return true;
}

static bool read_meant(costs_ask_work *work, costs_ask_meant *meant) {
    meant->line = costs_ask_line(work, "line");
    if (meant->line == 0) return false;
    meant->days_given = args_value(work->input->reader, "days") != NULL;
    costs_ask_date(work, "from", &meant->since);
    costs_ask_days(work, &meant->days);
    return !args_failing(work->input->reader) && costs_ask_series(work, meant->series);
}

static void refuse_none(costs_ask_work *work) {
    costs_ask_refuse(work, "nothing stored from this day fits, so nothing can be taken back. Nothing changed.");
}

static void start_many(costs_ask_work *work) {
    costs_ask_refuse(work, "more than one stored fact fits:");
}

static void end_many(costs_ask_work *work, const char *how) {
    costs_words_text(work->text, "\nGive ");
    costs_words_text(work->text, how);
    costs_words_text(work->text, " to pick one. Nothing changed.");
}

static uint8_t rate_mask(const money_costs_rate_set *rate) {
    if (rate->state == MONEY_COSTS_RATE_IS_ENDED) return MONEY_COSTS_WEEKDAYS_ALL;
    return ((rate->amount_days | rate->none_days) & MONEY_COSTS_WEEKDAYS_ALL);
}

static bool same_place(const money_costs_rate_set *rate, const costs_ask_meant *meant) {
    return rate->line == meant->line && rate->since_day == meant->since && costs_same_id(rate->series, meant->series);
}

static bool rate_hidden(const costs_book *book, const costs_ask_meant *meant, const money_costs_rate_set *rate) {
    uint8_t mask = rate_mask(rate);
    for (uint32_t index = 0; index < book->n_rates && index < COSTS_RATES_CAP; index++) {
        const money_costs_rate_set *newer = &book->rate[index].said;
        if (newer->fact <= rate->fact || !same_place(newer, meant) || (rate_mask(newer) & mask) != mask) continue;
        if (costs_rate_stands(book, newer)) return true;
    }
    return false;
}

static bool rate_fits(const costs_ask_work *work, const costs_ask_meant *meant, const money_costs_rate_set *rate) {
    const costs_book *book = work->input->book;
    if (!same_place(rate, meant) || !costs_rate_stands(book, rate)) return false;
    if (meant->days_given && rate_mask(rate) != meant->days) return false;
    return !rate_hidden(book, meant, rate);
}

static uint32_t rates_that_fit(const costs_ask_work *work, const costs_ask_meant *meant, const money_costs_rate_set **found) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < work->input->book->n_rates && index < COSTS_RATES_CAP; index++) {
        if (!rate_fits(work, meant, &work->input->book->rate[index].said)) continue;
        *found = &work->input->book->rate[index].said;
        count++;
    }
    return count;
}

static void list_rates(costs_ask_work *work, const costs_ask_meant *meant) {
    start_many(work);
    for (uint32_t index = 0; index < work->input->book->n_rates && index < COSTS_RATES_CAP; index++) {
        const money_costs_rate_set *rate = &work->input->book->rate[index].said;
        if (!rate_fits(work, meant, rate)) continue;
        costs_words_text(work->text, "\n");
        costs_words_rate_fact(work->text, work->input->book->line[meant->line - 1].how, rate);
        if (rate->state == MONEY_COSTS_RATE_IS_ENDED) costs_words_text(work->text, ", for all days");
    }
    end_many(work, "days");
}

static void put_head(costs_ask_work *work, uint32_t line, int32_t since, const uint8_t *series) {
    costs_words_text(work->text, "Take back what was said for \"");
    core_buf_put_str(work->text, costs_words_name(work->input->book, line));
    costs_words_text(work->text, "\" from ");
    costs_words_day(work->text, since);
    costs_words_text(work->text, ", ");
    costs_words_kind(work->text, work->input->venue, series);
    costs_words_text(work->text, ": ");
}

static void take_rate(costs_ask_work *work, const money_costs_rate_set *held, core_str_t reason) {
    money_costs_rate_set *said = &work->plan->rate;
    costs_words_from from = {.book = work->input->book, .venue = work->input->venue, .day = held->since_day};
    costs_ask_old changed;
    *said = *held;
    said->state = MONEY_COSTS_RATE_IS_WITHDRAWN;
    said->replaces = held->fact;
    said->fact = costs_ask_next(work);
    said->person = work->input->person;
    said->reason_bytes = core_at_most_u16(reason.len, MONEY_COSTS_REASON_MAX);
    put_head(work, held->line, held->since_day, held->series);
    costs_words_rate_fact(work->text, work->input->book->line[held->line - 1].how, held);
    changed = costs_ask_rate_changes(work, said);
    costs_ask_put_rate_changes(work, said, &changed);
    costs_words_rate_afterwards(work->text, &from, said);
    if (!costs_ask_settle(work, work->input->book->line[held->line - 1].fact)) return;
    work->plan->tail = reason;
    work->plan->kind = MONEY_COSTS_RATE_SET;
    work->plan->count = 1;
}

void costs_ask_rate_back(costs_ask_work *work) {
    static const char *const values[] = {"amount", "none", "ends", "about", "vat", "paid"};
    const money_costs_rate_set *held = NULL;
    costs_ask_meant meant = {0};
    core_str_t reason = {0};
    uint32_t count = 0;
    if (!only_the_fact(work, values, sizeof values / sizeof values[0]) || !read_meant(work, &meant)) return;
    if (!costs_ask_words(work, "reason", MONEY_COSTS_REASON_MAX, &reason) && args_failing(work->input->reader)) return;
    count = rates_that_fit(work, &meant, &held);
    if (count == 0) refuse_none(work);
    else if (count > 1) list_rates(work, &meant);
    else if (costs_ask_room(work, work->input->book->n_rates, COSTS_RATES_CAP, 1)) take_rate(work, held, reason);
}

static bool same_crew_place(const money_costs_usual_set *usual, const costs_ask_meant *meant) {
    return usual->line == meant->line && usual->since_day == meant->since && costs_same_id(usual->series, meant->series);
}

static bool usual_hidden(const costs_book *book, const costs_ask_meant *meant, const money_costs_usual_set *usual) {
    for (uint32_t index = 0; index < book->n_usual && index < COSTS_USUAL_CAP; index++) {
        const money_costs_usual_set *newer = &book->usual[index];
        if (newer->fact <= usual->fact || !same_crew_place(newer, meant)) continue;
        if ((newer->days & usual->days) == usual->days && costs_usual_stands(book, newer)) return true;
    }
    return false;
}

static bool usual_fits(const costs_ask_work *work, const costs_ask_meant *meant, const money_costs_usual_set *usual) {
    const costs_book *book = work->input->book;
    if (!same_crew_place(usual, meant) || !costs_usual_stands(book, usual)) return false;
    if (meant->days_given && usual->days != meant->days) return false;
    return !usual_hidden(book, meant, usual);
}

static uint32_t crews_that_fit(const costs_ask_work *work, const costs_ask_meant *meant, const money_costs_usual_set **found) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < work->input->book->n_usual && index < COSTS_USUAL_CAP; index++) {
        if (!usual_fits(work, meant, &work->input->book->usual[index])) continue;
        *found = &work->input->book->usual[index];
        count++;
    }
    return count;
}

static void list_crews(costs_ask_work *work, const costs_ask_meant *meant) {
    start_many(work);
    for (uint32_t index = 0; index < work->input->book->n_usual && index < COSTS_USUAL_CAP; index++) {
        const money_costs_usual_set *usual = &work->input->book->usual[index];
        if (!usual_fits(work, meant, usual)) continue;
        costs_words_text(work->text, "\n");
        costs_words_usual_fact(work->text, usual);
    }
    end_many(work, "days");
}

static void take_crew(costs_ask_work *work, const money_costs_usual_set *held) {
    money_costs_usual_set *said = &work->plan->usual[0];
    costs_words_from from = {.book = work->input->book, .venue = work->input->venue, .day = held->since_day};
    *said = *held;
    said->state = MONEY_COSTS_USUAL_IS_WITHDRAWN;
    said->replaces = held->fact;
    said->fact = costs_ask_next(work);
    said->person = work->input->person;
    put_head(work, held->line, held->since_day, held->series);
    costs_words_text(work->text, "usual crew ");
    costs_words_usual_fact(work->text, held);
    costs_ask_usual_effect(work, said);
    costs_words_usual_afterwards(work->text, &from, said);
    if (!costs_ask_settle(work, work->input->book->line[held->line - 1].fact)) return;
    work->plan->kind = MONEY_COSTS_USUAL_SET;
    work->plan->count = 1;
}

void costs_ask_usual_back(costs_ask_work *work) {
    static const char *const values[] = {"lines"};
    const money_costs_usual_set *held = NULL;
    costs_ask_meant meant = {0};
    uint32_t count = 0;
    if (!only_the_fact(work, values, 1) || !read_meant(work, &meant)) return;
    count = crews_that_fit(work, &meant, &held);
    if (count == 0) refuse_none(work);
    else if (count > 1) list_crews(work, &meant);
    else if (costs_ask_room(work, work->input->book->n_usual, COSTS_USUAL_CAP, 1)) take_crew(work, held);
}

static bool vat_hidden(const costs_book *book, const money_costs_income_vat_set *said, uint8_t bit) {
    for (uint32_t index = 0; index < book->n_income && index < COSTS_INCOME_CAP; index++) {
        const money_costs_income_vat_set *newer = &book->income[index];
        if (newer->fact <= said->fact || newer->since_day != said->since_day || (newer->said & bit) == 0) continue;
        if (costs_income_stands(book, newer, bit)) return true;
    }
    return false;
}

static uint8_t vat_bits(const costs_book *book, const money_costs_income_vat_set *said, uint8_t wanted) {
    static const uint8_t parts[] = {MONEY_COSTS_INCOME_BAR, MONEY_COSTS_INCOME_DOOR, MONEY_COSTS_INCOME_OTHER};
    uint8_t found = 0;
    for (uint32_t part = 0; part < sizeof parts; part++) {
        uint8_t bit = parts[part];
        if ((said->said & wanted & bit) == 0 || !costs_income_stands(book, said, bit)) continue;
        if (!vat_hidden(book, said, bit)) found = ((found | bit) & UINT8_MAX);
    }
    return found;
}

typedef struct costs_ask_vat_meant {
    int32_t since;
    uint8_t wanted;
} costs_ask_vat_meant;

static uint32_t vats_that_fit(const costs_ask_work *work, const costs_ask_vat_meant *meant,
                              const money_costs_income_vat_set **found) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < work->input->book->n_income && index < COSTS_INCOME_CAP; index++) {
        const money_costs_income_vat_set *said = &work->input->book->income[index];
        if (said->since_day != meant->since || vat_bits(work->input->book, said, meant->wanted) == 0) continue;
        *found = said;
        count++;
    }
    return count;
}

static void list_vats(costs_ask_work *work, const costs_ask_vat_meant *meant) {
    start_many(work);
    for (uint32_t index = 0; index < work->input->book->n_income && index < COSTS_INCOME_CAP; index++) {
        const money_costs_income_vat_set *said = &work->input->book->income[index];
        if (said->since_day != meant->since || vat_bits(work->input->book, said, meant->wanted) == 0) continue;
        costs_words_text(work->text, "\n");
        costs_words_vat_fact(work->text, said);
    }
    end_many(work, "bar_vat, door_vat or other");
}

static void withdraw_parts(const costs_ask_work *work, money_costs_income_vat_set *said, uint8_t bits) {
    said->replaces = said->fact;
    said->state = MONEY_COSTS_INCOME_VAT_IS_WITHDRAWN;
    said->said = bits;
    if ((bits & MONEY_COSTS_INCOME_BAR) == 0) said->bar_vat = 0;
    if ((bits & MONEY_COSTS_INCOME_DOOR) == 0) said->door_vat = 0;
    if ((bits & MONEY_COSTS_INCOME_OTHER) == 0) said->other_vat = 0;
    said->fact = costs_ask_next(work);
    said->person = work->input->person;
}

static void take_vat(costs_ask_work *work, const money_costs_income_vat_set *held, uint8_t bits) {
    money_costs_income_vat_set *said = &work->plan->income;
    money_costs_income_vat_set shown = *held;
    costs_words_from from = {.book = work->input->book, .venue = work->input->venue, .day = held->since_day};
    *said = *held;
    withdraw_parts(work, said, bits);
    costs_words_text(work->text, "Take back the VAT of the income said from ");
    costs_words_day(work->text, held->since_day);
    costs_words_text(work->text, ":");
    shown.said = bits;
    costs_words_vat_fact(work->text, &shown);
    costs_ask_vat_effect(work, said);
    costs_words_vat_afterwards(work->text, &from, said);
    if (!costs_ask_settle(work, costs_ask_newest_income(work->input->book))) return;
    work->plan->kind = MONEY_COSTS_INCOME_VAT_SET;
    work->plan->count = 1;
}

static uint8_t wanted_parts(const costs_ask_work *work) {
    uint8_t wanted = 0;
    if (args_value(work->input->reader, "bar_vat") != NULL) wanted |= MONEY_COSTS_INCOME_BAR;
    if (args_value(work->input->reader, "door_vat") != NULL) wanted |= MONEY_COSTS_INCOME_DOOR;
    if (args_value(work->input->reader, "other") != NULL) wanted |= MONEY_COSTS_INCOME_OTHER;
    return wanted != 0 ? wanted : MONEY_COSTS_INCOME_ALL;
}

void costs_ask_vat_back(costs_ask_work *work) {
    const money_costs_income_vat_set *held = NULL;
    costs_ask_vat_meant meant = {.wanted = wanted_parts(work)};
    uint32_t count = 0;
    costs_ask_date(work, "from", &meant.since);
    if (args_failing(work->input->reader)) return;
    count = vats_that_fit(work, &meant, &held);
    if (count == 0) refuse_none(work);
    else if (count > 1) list_vats(work, &meant);
    else if (costs_ask_room(work, work->input->book->n_income, COSTS_INCOME_CAP, 1))
        take_vat(work, held, vat_bits(work->input->book, held, meant.wanted));
}
