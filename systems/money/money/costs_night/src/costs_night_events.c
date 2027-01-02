#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/costs_night/src/costs_night_part.h"

enum { COSTS_NIGHT_CANCELLED = 3 };
enum { COSTS_NIGHT_STEP_LIVE = 0, COSTS_NIGHT_STEP_LEFT, COSTS_NIGHT_STEP_CANCELLED, COSTS_NIGHT_STEP_DONE };

static bool next_in_calendar(const money_venue_venue *venue, int32_t day, costs_night_cursor *cursor, costs_night_event *out) {
    while (cursor->place < MONEY_VENUE_EVENTS_CAP) {
        const money_venue_event *known = money_venue_event_at(venue, cursor->place);
        cursor->place++;
        if (known == NULL || money_venue_event_night(known) != day) continue;
        if ((known->core.status == COSTS_NIGHT_CANCELLED) != out->cancelled) continue;
        if (money_venue_shifts_event_of(venue, known->core.event_id, &out->held)) return true;
    }
    return false;
}

static bool next_left_the_calendar(const money_venue_venue *venue, int32_t day, costs_night_cursor *cursor, costs_night_event *out) {
    money_venue_span span = {.from_utc = eutime_night_start_utc(day, MONEY_VENUE_UTC_OFFSET_S),
                             .to_utc = eutime_night_start_utc(day + 1, MONEY_VENUE_UTC_OFFSET_S)};
    return money_venue_shifts_left_next(venue, &span, &cursor->place, &out->held);
}

bool costs_night_next_event(const money_venue_venue *venue, int32_t day, costs_night_cursor *cursor, costs_night_event *out) {
    if (!costs_night_day_fits(day)) return false;
    while (cursor->step < COSTS_NIGHT_STEP_DONE) {
        out->cancelled = cursor->step == COSTS_NIGHT_STEP_CANCELLED;
        if (cursor->step == COSTS_NIGHT_STEP_LEFT ? next_left_the_calendar(venue, day, cursor, out)
                                                  : next_in_calendar(venue, day, cursor, out)) {
            return true;
        }
        cursor->step++;
        cursor->place = 0;
    }
    return false;
}

bool costs_night_took_place(const costs_night_input *input, const costs_night_scratch *gathered) {
    const money_sales_shared_night *sales;
    if (gathered->n_live != 0) return true;
    if (gathered->n_events != 0) return false;
    if (costs_day_said(input->book, input->day) == MONEY_COSTS_DAY_IS_TILL) return false;
    sales = money_sales_shared_night_of(input->sales, input->day);
    return sales != NULL && sales->source != MONEY_SOURCE_NONE;
}

static bool day_has_shift(const costs_night_input *input, const costs_night_scratch *gathered) {
    uint32_t count = gathered->n_shifts < COSTS_NIGHT_SHIFTS_CAP ? gathered->n_shifts : COSTS_NIGHT_SHIFTS_CAP;
    for (uint32_t index = 0; index < count; index++) {
        if (gathered->shifts[index].person == 0) continue;
        if (!costs_person_salaried(input->book, gathered->shifts[index].person, input->day)) return true;
    }
    return false;
}

static bool bill_hits_day(const costs_bill *bill, int32_t day) {
    if (bill->withdrawn_by != 0) return false;
    for (uint32_t row = 0; row < bill->said.count && row < MONEY_COSTS_ROWS_MAX; row++) {
        if (bill->rows[row].day == day) return true;
    }
    return false;
}

static bool line_has_day(const costs_book *book, const costs_picked *picked, uint32_t line, int32_t day) {
    for (uint32_t index = picked->entry_from[line]; index < picked->entry_from[line + 1u]; index++) {
        const money_costs_entry_set *entry = &book->entry[picked->entry[index]].said;
        if (entry->day == day && entry->state != MONEY_COSTS_ENTRY_TAKEN_BACK) return true;
    }
    for (uint32_t index = picked->bill_from[line]; index < picked->bill_from[line + 1u]; index++) {
        if (bill_hits_day(&book->bill[picked->bill[index]], day)) return true;
    }
    return false;
}

static bool line_tells_a_night(const costs_line *line) {
    if (line->how == MONEY_COSTS_PER_MONTH) return false;
    return line->result != MONEY_COSTS_IS_INVESTMENT && line->result != MONEY_COSTS_IS_ONCE;
}

static bool picked_has_day(const costs_book *book, const costs_picked *picked, int32_t day) {
    for (uint32_t line = 1; line <= book->n_lines && line <= COSTS_LINES_CAP; line++) {
        if (!line_tells_a_night(&book->line[line - 1u])) continue;
        if (line_has_day(book, picked, line, day)) return true;
    }
    return false;
}

static bool has_all_parts(const costs_night_input *input, const costs_night_scratch *gathered) {
    return input != NULL && gathered != NULL && input->book != NULL && input->sales != NULL && input->picked != NULL;
}

bool costs_night_day_open(const costs_night_input *input, const costs_night_scratch *gathered) {
    const money_sales_shared_night *sales;
    if (!has_all_parts(input, gathered)) return false;
    if (!costs_night_day_fits(input->day) || gathered->n_events != 0) return false;
    if (day_has_shift(input, gathered) || costs_day_said(input->book, input->day) != 0) return false;
    sales = money_sales_shared_night_of(input->sales, input->day);
    if (sales == NULL || sales->source == MONEY_SOURCE_NONE) return false;
    return !picked_has_day(input->book, input->picked, input->day);
}
