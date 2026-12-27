#include <stdint.h>

#include "lib/view/words/words.h"
#include "systems/money/money/night_sheet/src/night_sheet_part.h"

static void put_position(rows *builder, const money_venue_venue *venue, uint8_t number) {
    const money_venue_position *position = money_venue_position_of(venue, number);
    size_t length = 0;
    night_sheet_line line;
    while (position != NULL && length < sizeof position->name && position->name[length] != '\0') length++;
    if (length > 0) {
        rows_text_masked(builder, NIGHT_SHEET_KEY_POSITION, (core_str_t){position->name, length}, ROWS_MASK_SPACE);
        return;
    }
    night_sheet_line_open(&line);
    night_sheet_line_words(&line, "Position ");
    night_sheet_line_count(&line, number);
    night_sheet_line_put(builder, NIGHT_SHEET_KEY_POSITION, &line);
}

static void put_person(rows *builder, const money_venue_venue *venue, uint32_t person) {
    core_str_t name = money_venue_person_name(venue, person);
    if (name.len == 0) {
        night_sheet_put_words(builder, NIGHT_SHEET_KEY_PERSON, "(no name)");
        return;
    }
    rows_text_masked(builder, NIGHT_SHEET_KEY_PERSON, name, ROWS_MASK_SPACE);
}

static void put_time(rows *builder, const money_venue_shifts_shift *shift) {
    char clock[WORDS_CLOCK_BYTES];
    night_sheet_line line;
    night_sheet_line_open(&line);
    size_t length = words_clock_text(shift->start_utc, MONEY_VENUE_UTC_OFFSET_S, clock, sizeof clock);
    core_buf_put_str(&line.out, (core_str_t){clock, length});
    night_sheet_line_words(&line, " to ");
    length = words_clock_text(shift->end_utc, MONEY_VENUE_UTC_OFFSET_S, clock, sizeof clock);
    core_buf_put_str(&line.out, (core_str_t){clock, length});
    night_sheet_line_put(builder, NIGHT_SHEET_KEY_TIME, &line);
}

static void put_pay(rows *builder, int32_t pay_cents) {
    night_sheet_line line;
    night_sheet_line_open(&line);
    if (pay_cents < 0) night_sheet_line_words(&line, "not known");
    else night_sheet_line_money(&line, pay_cents);
    night_sheet_line_put(builder, NIGHT_SHEET_KEY_PAY, &line);
}

__attribute__((noinline)) static void take_shift(rows *builder, const money_venue_venue *venue, const money_venue_shifts_shift *shift,
                       night_sheet_tally *tally) {
    if (shift->person == 0) return;
    tally->staffed++;
    if (shift->pay_cents < 0) tally->unknown++;
    else tally->pay_cents = night_sheet_add(tally->pay_cents, shift->pay_cents);
    if (tally->staffed > NIGHT_SHEET_SHIFTS_SHOWN) return;
    rows_begin(builder, NIGHT_SHEET_ROW_SHIFT);
    put_position(builder, venue, shift->position);
    put_person(builder, venue, shift->person);
    put_time(builder, shift);
    put_pay(builder, shift->pay_cents);
}

void night_sheet_take_event(rows *builder, const money_venue_venue *venue, const money_venue_shifts_event *event,
                            night_sheet_tally *tally) {
    money_venue_shifts_shift shifts[NIGHT_SHEET_SHIFTS_PER_EVENT];
    size_t count = money_venue_shifts_view(venue, event, shifts, NIGHT_SHEET_SHIFTS_PER_EVENT);
    for (size_t index = 0; index < count && index < NIGHT_SHEET_SHIFTS_PER_EVENT; index++) {
        take_shift(builder, venue, &shifts[index], tally);
    }
}
