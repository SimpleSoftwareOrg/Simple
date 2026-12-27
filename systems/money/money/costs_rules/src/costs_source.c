#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_rules/costs_rules.h"

typedef struct night_rate {
    int64_t amount;
    uint32_t usual;
    uint8_t why;
    bool said;
    bool running;
    bool reaches;
} night_rate;

typedef struct shift_tally {
    uint32_t person[COSTS_PERSONS_CAP];
    uint32_t n_persons;
    uint32_t places;
    uint64_t quarters;
    int64_t pay;
    bool unpaid;
    bool no_hours;
} shift_tally;

typedef struct source_run {
    const costs_book *book;
    const costs_place *place;
    const costs_around *around;
    const costs_line *line;
} source_run;

static uint8_t rate_day(const source_run *run) {
    return run->line->how == MONEY_COSTS_PER_MONTH ? 0 : costs_weekday(run->place->day);
}

static void note_rate(night_rate *night, uint8_t why, int64_t amount) {
    if (night->said && (why != night->why || amount != night->amount)) why = COSTS_WHY_TWO_RATES;
    if (night->why != COSTS_WHY_TWO_RATES) night->why = why;
    night->amount = amount;
    night->said = true;
    night->running = true;
}

static void rate_of_one(const source_run *run, const uint8_t series[MONEY_COSTS_ID_BYTES], night_rate *night) {
    costs_when when = {.day = run->place->day, .weekday = rate_day(run)};
    costs_rate_answer rate;
    uint32_t usual;
    uint8_t why = COSTS_WHY_NONE;
    for (uint32_t byte = 0; byte < MONEY_COSTS_ID_BYTES; byte++) when.series[byte] = series[byte];
    rate = costs_rate_for(run->book, run->place->line, &when);
    if (rate.kind == COSTS_RATE_END) return;
    usual = costs_usual_for(run->book, run->place->line, series, run->place->day);
    if (usual > night->usual) night->usual = usual;
    if (costs_rate_reaches(run->book, run->place->line, series, run->place->day)) night->reaches = true;
    if (rate.kind != COSTS_RATE_AMOUNT) why = COSTS_WHY_NO_RATE;
    note_rate(night, why, rate.amount);
}

static bool event_meant(const costs_place *place, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    return costs_no_id(place->event) || costs_same_id(place->event, event);
}

static night_rate rate_of_night(const source_run *run) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    night_rate night = {0, 0, COSTS_WHY_NONE, false, false, false};
    bool met = false;
    for (uint32_t index = 0; index < run->around->n_events; index++) {
        const costs_event *event = &run->around->events[index];
        if (!event_meant(run->place, event->event)) continue;
        met = true;
        rate_of_one(run, event->series, &night);
    }
    if (!met) rate_of_one(run, every, &night);
    return night;
}

static void tally_person(shift_tally *tally, uint32_t person) {
    for (uint32_t index = 0; index < tally->n_persons; index++) {
        if (tally->person[index] == person) return;
    }
    if (tally->n_persons >= COSTS_PERSONS_CAP) return;
    tally->person[tally->n_persons] = person;
    tally->n_persons++;
}

static void tally_shift(const source_run *run, const costs_shift *shift, shift_tally *tally) {
    if (shift->person == 0 || !event_meant(run->place, shift->event)) return;
    if (!costs_position_holds(run->book, run->place->line, shift->position, run->place->day)) return;
    tally_person(tally, shift->person);
    if (tally->places < COSTS_PERSONS_CAP) tally->places++;
    if (shift->quarters == 0 || shift->quarters > MONEY_COSTS_NUMBER_MAX) tally->no_hours = true;
    else tally->quarters += shift->quarters;
    if (!shift->has_pay || shift->pay_cents > MONEY_COSTS_CENTS_MAX || shift->pay_cents < 0) tally->unpaid = true;
    else tally->pay += shift->pay_cents;
}

static uint64_t number_of(uint8_t how, const shift_tally *tally) {
    if (tally->places == 0) return 0;
    switch (how) {
    case MONEY_COSTS_PER_PERSON_NIGHT: return (uint64_t)tally->n_persons * MONEY_COSTS_QUARTERS;
    case MONEY_COSTS_PER_PERSON_EVENT: return (uint64_t)tally->places * MONEY_COSTS_QUARTERS;
    case MONEY_COSTS_PER_HOUR: return tally->quarters;
    case MONEY_COSTS_PER_NIGHT: return MONEY_COSTS_QUARTERS;
    default: return 0;
    }
}

static costs_source unknown(uint8_t why) {
    return (costs_source){.from = COSTS_FROM_UNKNOWN, .why = why, .counted = false};
}

static costs_source priced(uint8_t from, uint64_t number, int64_t amount) {
    uint32_t held = MONEY_COSTS_NUMBER_MAX;
    if (number <= MONEY_COSTS_NUMBER_MAX) held = (uint32_t)number;
    return (costs_source){.from = from, .number = held, .cents = (int64_t)held * amount / MONEY_COSTS_QUARTERS, .counted = true};
}

static costs_source from_shifts(const source_run *run, const night_rate *night, const shift_tally *tally, uint64_t number) {
    costs_source source;
    if (run->line->how == MONEY_COSTS_PER_HOUR && tally->no_hours) return unknown(COSTS_WHY_NOT_KNOWN);
    if (!night->reaches) {
        if (tally->unpaid) return unknown(COSTS_WHY_NO_RATE);
        source = priced(COSTS_FROM_SHIFTS, number, 0);
        source.cents = tally->pay;
        return source;
    }
    if (night->why != COSTS_WHY_NONE) return unknown(night->why);
    source = priced(COSTS_FROM_SHIFTS, number, night->amount);
    if (!tally->unpaid && tally->pay != source.cents) source.flags |= COSTS_FLAG_PAY_DIFFERS;
    return source;
}

static costs_source from_usual(const night_rate *night) {
    costs_source source;
    if (night->why != COSTS_WHY_NONE) return unknown(night->why);
    source = priced(COSTS_FROM_USUAL, night->usual, night->amount);
    source.estimated = true;
    return source;
}

static costs_source gone_source(costs_source source) {
    costs_source nothing = {.from = COSTS_FROM_NOTHING};
    if (source.from != COSTS_FROM_SHIFTS) return nothing;
    source.flags |= COSTS_FLAG_GONE;
    source.counted = false;
    return source;
}

static costs_source worked_out(const source_run *run) {
    costs_source nothing = {.from = COSTS_FROM_NOTHING};
    night_rate night = rate_of_night(run);
    shift_tally tally = {.n_persons = 0};
    bool holds;
    uint64_t number;
    if (!night.running) return nothing;
    holds = costs_line_has_position(run->book, run->place->line, run->place->day);
    for (uint32_t index = 0; holds && index < run->around->n_shifts; index++)
        tally_shift(run, &run->around->shifts[index], &tally);
    number = number_of(run->line->how, &tally);
    if (number != 0) return from_shifts(run, &night, &tally, number);
    if (night.usual != 0 && run->line->how != MONEY_COSTS_SHARE_OF_DOOR) return from_usual(&night);
    if (night.reaches || night.usual != 0 || holds) return unknown(COSTS_WHY_NOT_KNOWN);
    return nothing;
}

static uint8_t flags_of_said(const source_run *run) {
    night_rate night = rate_of_night(run);
    uint8_t flags = 0;
    if (!night.running) flags |= COSTS_FLAG_AFTER_END;
    if (run->around->gone) flags |= COSTS_FLAG_GONE;
    return flags;
}

static bool said_source(const source_run *run, costs_source *source) {
    uint32_t fact = 0;
    const money_costs_bill_row *row = costs_billed(run->book, run->place, &fact);
    const costs_entry *entry;
    if (row != NULL) {
        *source = (costs_source){.from = COSTS_FROM_BILL, .cents = row->cents, .fact = fact, .counted = true};
        source->flags = flags_of_said(run);
        return true;
    }
    entry = costs_entered(run->book, run->place);
    if (entry == NULL) return false;
    *source = (costs_source){.from = COSTS_FROM_ENTRY, .cents = entry->said.amount_cents, .fact = entry->said.fact,
                             .number = entry->said.has_number != 0 ? entry->said.number : 0};
    source->estimated = entry->said.state == MONEY_COSTS_ENTRY_ESTIMATED;
    source->counted = !source->estimated || !run->around->gone;
    source->flags = flags_of_said(run);
    return true;
}

costs_source costs_source_of(const costs_book *book, const costs_place *place, const costs_around *around) {
    costs_source source = {.from = COSTS_FROM_NOTHING};
    source_run run = {.book = book, .place = place, .around = around};
    if (place->line == 0 || place->line > book->n_lines || place->line > COSTS_LINES_CAP) return source;
    run.line = &book->line[place->line - 1];
    if (said_source(&run, &source) || place->part != 0) return source;
    source = worked_out(&run);
    if (around->gone) return gone_source(source);
    if (source.from != COSTS_FROM_NOTHING && costs_other_part(book, place)) return unknown(COSTS_WHY_NOT_KNOWN);
    return source;
}
