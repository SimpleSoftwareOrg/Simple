#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_rules/costs_rules.h"

enum { COSTS_WHOLE = 10000 };

typedef struct night_facts {
    int64_t amount;
    uint32_t usual;
    uint16_t vat;
    uint8_t why;
    bool said;
    bool rated;
    bool reaches;
    bool about;
    bool usual_said;
    bool usual_missing;
    bool stopped;
} night_facts;

typedef struct shift_tally {
    uint32_t person[COSTS_PERSONS_CAP];
    uint32_t n_persons;
    uint32_t places;
    uint32_t left_out;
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

static bool same_price(const night_facts *night, const costs_rate_answer *rate, uint8_t why) {
    if (why != night->why) return false;
    if (rate->amount != night->amount) return false;
    return rate->amount == 0 || rate->vat == night->vat;
}

static void note_rate(night_facts *night, const costs_rate_answer *rate) {
    uint8_t why = rate->kind == COSTS_RATE_AMOUNT ? COSTS_WHY_NONE : COSTS_WHY_NO_RATE;
    if (night->rated && !same_price(night, rate, why)) why = COSTS_WHY_TWO_RATES;
    if (night->why != COSTS_WHY_TWO_RATES) night->why = why;
    night->amount = rate->amount;
    night->vat = rate->vat;
    if (rate->estimated) night->about = true;
    night->rated = true;
}

static void note_usual(night_facts *night, bool found, uint32_t number) {
    if (!found) {
        night->usual_missing = true;
        return;
    }
    night->usual_said = true;
    if (number > night->usual) night->usual = number;
}

static bool usual_on_night(const source_run *run, const costs_when *when, uint32_t *number) {
    costs_when night = *when;
    night.weekday = costs_weekday(when->day);
    return costs_usual_for(run->book, run->place->line, &night, number);
}

static void facts_of_series(const source_run *run, const uint8_t series[MONEY_COSTS_ID_BYTES], bool crew_only,
                            night_facts *night) {
    costs_when when = {.day = run->place->day, .weekday = rate_day(run)};
    costs_rate_answer rate;
    uint32_t number = 0;
    bool found;
    for (uint32_t byte = 0; byte < MONEY_COSTS_ID_BYTES; byte++) when.series[byte] = series[byte];
    rate = costs_rate_for(run->book, run->place->line, &when);
    if (rate.kind == COSTS_RATE_END) {
        if (costs_line_ended(run->book, run->place->line, run->place->day)) return;
        rate = (costs_rate_answer){.kind = COSTS_RATE_SILENT};
        night->stopped = true;
    }
    found = usual_on_night(run, &when, &number);
    note_usual(night, found, number);
    night->said = true;
    if (crew_only && found && number == 0) return;
    if (costs_rate_reaches(run->book, run->place->line, &when)) night->reaches = true;
    note_rate(night, &rate);
}

static bool event_meant(const costs_place *place, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    return costs_no_id(place->event) || costs_same_id(place->event, event);
}

static night_facts facts_of_night(const source_run *run, bool crew_only) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    night_facts night = {.why = COSTS_WHY_NONE};
    bool met = false;
    for (uint32_t index = 0; run->line->how != MONEY_COSTS_PER_MONTH && index < run->around->n_events; index++) {
        const costs_event *event = &run->around->events[index];
        if (!event_meant(run->place, event->event)) continue;
        met = true;
        facts_of_series(run, event->series, crew_only, &night);
    }
    if (!met) facts_of_series(run, every, crew_only, &night);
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

static bool paid_by_the_month(const source_run *run, uint32_t person) {
    return run->line->how <= MONEY_COSTS_PER_HOUR && costs_person_salaried(run->book, person, run->place->day);
}

static void tally_hours_and_pay(const costs_shift *shift, shift_tally *tally) {
    if (shift->quarters == 0 || shift->quarters > MONEY_COSTS_NUMBER_MAX) tally->no_hours = true;
    else tally->quarters += shift->quarters;
    if (!shift->has_pay || shift->pay_cents > MONEY_COSTS_CENTS_MAX || shift->pay_cents < 0) tally->unpaid = true;
    else tally->pay += shift->pay_cents;
}

static void tally_shift(const source_run *run, const costs_shift *shift, shift_tally *tally) {
    if (shift->person == 0 || !event_meant(run->place, shift->event)) return;
    if (!costs_position_holds(run->book, run->place->line, shift->position, run->place->day)) return;
    if (paid_by_the_month(run, shift->person)) {
        if (tally->left_out < COSTS_PERSONS_CAP) tally->left_out++;
        return;
    }
    tally_person(tally, shift->person);
    if (tally->places < COSTS_PERSONS_CAP) tally->places++;
    tally_hours_and_pay(shift, tally);
}

static uint64_t number_of(uint8_t how, const shift_tally *tally) {
    if (tally->places == 0) return 0;
    switch (how) {
    case MONEY_COSTS_PER_PERSON_NIGHT: return (uint64_t)tally->n_persons * MONEY_COSTS_QUARTERS;
    case MONEY_COSTS_PER_PERSON_EVENT: return (uint64_t)tally->places * MONEY_COSTS_QUARTERS;
    case MONEY_COSTS_PER_HOUR: return tally->no_hours ? 0 : tally->quarters;
    case MONEY_COSTS_PER_NIGHT: return MONEY_COSTS_QUARTERS;
    default: return 0;
    }
}

static const int64_t costs_round_half = 2;

static int64_t rounded(int64_t value, int64_t divisor) {
    int64_t half = divisor / costs_round_half;
    if (value < 0) return -((half - value) / divisor);
    return (value + half) / divisor;
}

static costs_source with_vat(costs_source source, int64_t sum, uint16_t vat) {
    source.cents = rounded(sum * COSTS_WHOLE, (int64_t)COSTS_WHOLE + vat);
    source.vat_cents = sum - source.cents;
    return source;
}

static costs_source unknown(uint8_t why) {
    return (costs_source){.from = COSTS_FROM_UNKNOWN, .why = why, .counted = false};
}

static costs_source priced(uint8_t from, uint64_t number, const night_facts *night) {
    uint64_t held = number > MONEY_COSTS_NUMBER_MAX ? MONEY_COSTS_NUMBER_MAX : number;
    costs_source source = {.from = from, .number = held, .counted = true};
    return with_vat(source, rounded((int64_t)held * night->amount, MONEY_COSTS_QUARTERS), night->vat);
}

static bool costs_nothing(const night_facts *night) {
    return night->reaches && night->why == COSTS_WHY_NONE && night->amount == 0;
}

static costs_source from_shifts(const night_facts *night, const shift_tally *tally, uint64_t number) {
    costs_source source;
    if (!night->reaches) {
        if (tally->unpaid) return unknown(COSTS_WHY_NO_RATE);
        return (costs_source){.from = COSTS_FROM_SHIFTS, .number = number, .cents = tally->pay, .counted = true};
    }
    if (night->why != COSTS_WHY_NONE) return unknown(night->why);
    source = priced(COSTS_FROM_SHIFTS, number, night);
    source.estimated = night->about;
    if (!tally->unpaid && tally->pay != source.cents + source.vat_cents) source.flags |= COSTS_FLAG_PAY_DIFFERS;
    return source;
}

static costs_source once_at_least(const night_facts *night) {
    uint32_t number = night->usual > MONEY_COSTS_QUARTERS ? night->usual : MONEY_COSTS_QUARTERS;
    costs_source source;
    if (night->stopped) return unknown(COSTS_WHY_NO_RATE);
    if (night->why != COSTS_WHY_NONE) return unknown(night->why);
    if (!night->reaches) return unknown(COSTS_WHY_NOT_KNOWN);
    source = priced(number > MONEY_COSTS_QUARTERS ? COSTS_FROM_USUAL : COSTS_FROM_RATE, number, night);
    source.estimated = true;
    return source;
}

static costs_source from_usual(const source_run *run, const night_facts *night) {
    costs_source source = {.from = COSTS_FROM_USUAL, .estimated = true, .counted = true};
    if (costs_nothing(night)) return source;
    if (night->usual_missing && run->line->how == MONEY_COSTS_PER_NIGHT) return once_at_least(night);
    if (night->usual_missing && run->line->how != MONEY_COSTS_PER_HOUR) return unknown(COSTS_WHY_NOT_KNOWN);
    if (night->usual == 0) return night->usual_missing ? unknown(COSTS_WHY_NOT_KNOWN) : source;
    if (night->stopped) return unknown(COSTS_WHY_NO_RATE);
    if (night->why != COSTS_WHY_NONE) return unknown(night->why);
    source = priced(COSTS_FROM_USUAL, night->usual, night);
    source.estimated = true;
    return source;
}

static costs_source from_door(const source_run *run, const night_facts *night) {
    int64_t door = run->around->door_net_cents;
    costs_source source = {.from = COSTS_FROM_RATE, .estimated = true, .counted = true};
    if (!run->around->door_known) return unknown(COSTS_WHY_NOT_KNOWN);
    if (door > MONEY_COSTS_CENTS_MAX || door < -MONEY_COSTS_CENTS_MAX) return unknown(COSTS_WHY_NOT_KNOWN);
    return with_vat(source, rounded(door * night->amount, COSTS_WHOLE), night->vat);
}

static costs_source from_rate(const source_run *run, const night_facts *night) {
    costs_source source;
    if (!night->reaches) return unknown(COSTS_WHY_NOT_KNOWN);
    if (night->why != COSTS_WHY_NONE) return unknown(night->why);
    if (run->line->how == MONEY_COSTS_SHARE_OF_DOOR) return from_door(run, night);
    source = priced(COSTS_FROM_RATE, MONEY_COSTS_QUARTERS, night);
    source.estimated = run->line->how != MONEY_COSTS_PER_MONTH || night->about;
    return source;
}

static bool needs_a_number(uint8_t how) {
    return how != MONEY_COSTS_PER_NIGHT && how != MONEY_COSTS_PER_MONTH && how != MONEY_COSTS_SHARE_OF_DOOR;
}

static bool takes_a_crew(uint8_t how) {
    return how != MONEY_COSTS_PER_MONTH && how != MONEY_COSTS_SHARE_OF_DOOR;
}

static costs_source unsaid(const source_run *run, const night_facts *night, bool holds, uint32_t places) {
    costs_source nothing = {.from = COSTS_FROM_NOTHING};
    if (!night->reaches && !holds && !night->usual_said) return nothing;
    if (costs_nothing(night)) return (costs_source){.from = COSTS_FROM_RATE, .counted = true};
    if (needs_a_number(run->line->how)) return unknown(COSTS_WHY_NOT_KNOWN);
    if (!night->reaches && places != 0) return unknown(COSTS_WHY_NO_RATE);
    return from_rate(run, night);
}

static bool written_pay_only(const source_run *run, const night_facts *night, const shift_tally *tally) {
    return run->line->how == MONEY_COSTS_PER_HOUR && !night->reaches && tally->places != 0 && !tally->unpaid;
}

static shift_tally tally_of(const source_run *run, bool holds) {
    shift_tally tally = {.n_persons = 0};
    for (uint32_t index = 0; holds && index < run->around->n_shifts; index++)
        tally_shift(run, &run->around->shifts[index], &tally);
    return tally;
}

static bool only_monthly_pay(const shift_tally *tally) {
    return tally->places == 0 && tally->left_out != 0;
}

static costs_source worked_out(const source_run *run) {
    costs_source nothing = {.from = COSTS_FROM_NOTHING};
    night_facts night = facts_of_night(run, false);
    shift_tally tally;
    bool holds;
    uint64_t number;
    if (!night.said) return nothing;
    holds = costs_line_has_position(run->book, run->place->line, run->place->day);
    tally = tally_of(run, holds);
    if (only_monthly_pay(&tally)) return (costs_source){.from = COSTS_FROM_SHIFTS, .counted = true};
    if (night.stopped && tally.places != 0) return unknown(COSTS_WHY_NO_RATE);
    number = number_of(run->line->how, &tally);
    if (number != 0 || written_pay_only(run, &night, &tally)) return from_shifts(&night, &tally, number);
    if (night.usual_said && takes_a_crew(run->line->how)) {
        night = facts_of_night(run, true);
        return from_usual(run, &night);
    }
    return unsaid(run, &night, holds, tally.places);
}

static costs_source gone_source(costs_source source) {
    costs_source nothing = {.from = COSTS_FROM_NOTHING};
    if (source.from != COSTS_FROM_SHIFTS) return nothing;
    source.flags |= COSTS_FLAG_GONE;
    source.counted = false;
    return source;
}

static uint8_t flags_of_said(const source_run *run) {
    night_facts night = facts_of_night(run, false);
    uint8_t flags = 0;
    if (!night.said && !costs_comes_once(run->book, run->place->line)) flags |= COSTS_FLAG_AFTER_END;
    if (run->around->gone) flags |= COSTS_FLAG_GONE;
    return flags;
}

costs_source costs_entry_source(const money_costs_entry_set *said) {
    costs_source source = {.from = COSTS_FROM_ENTRY, .fact = said->fact,
                           .number = said->has_number != 0 ? said->number : 0, .counted = true};
    source = with_vat(source, said->amount_cents, said->vat);
    source.estimated = said->state == MONEY_COSTS_ENTRY_ESTIMATED;
    return source;
}

static bool said_source(const source_run *run, costs_source *source) {
    uint32_t fact = 0;
    const money_costs_bill_row *row = costs_billed_in(run->book, run->around->picked, run->place, &fact);
    const costs_entry *entry;
    if (row != NULL) {
        *source = (costs_source){.from = COSTS_FROM_BILL, .cents = row->cents, .fact = fact, .counted = true};
        source->flags = flags_of_said(run);
        if (costs_credit_loose(run->book, fact)) source->flags |= COSTS_FLAG_CREDIT_LOOSE;
        return true;
    }
    entry = costs_entered_in(run->book, run->around->picked, run->place);
    if (entry == NULL) return false;
    *source = costs_entry_source(&entry->said);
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
    if (costs_comes_once(book, place->line)) return source;
    source = worked_out(&run);
    if (around->gone) return gone_source(source);
    if (source.from != COSTS_FROM_NOTHING && costs_other_part_in(book, around->picked, place)) return unknown(COSTS_WHY_NOT_KNOWN);
    return source;
}
