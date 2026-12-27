#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/night_sheet/src/night_sheet_part.h"

__attribute__((noinline)) static void walk_night(rows *builder, const night_sheet_read *read, night_sheet_tally *tally) {
    money_venue_shifts_event events[NIGHT_SHEET_EVENTS_PER_NIGHT];
    money_venue_span span = {.from_utc = eutime_night_start_utc(read->night, MONEY_VENUE_UTC_OFFSET_S),
                             .to_utc = eutime_night_start_utc(read->night + 1, MONEY_VENUE_UTC_OFFSET_S)};
    size_t found = money_venue_shifts_events_between(read->venue, &span, events, NIGHT_SHEET_EVENTS_PER_NIGHT);
    for (size_t event = 0; event < found && event < NIGHT_SHEET_EVENTS_PER_NIGHT; event++) {
        night_sheet_take_event(builder, read->venue, &events[event], tally);
    }
}

static void put_remains(rows *builder, const night_sheet_read *read, const night_sheet_tally *tally) {
    const money_sales_shared_night *record = night_sheet_record(read->sales, read->night);
    if (record == NULL || !money_sales_shared_night_final(read->sales, read->night)) return;
    if (tally->staffed == 0 || tally->unknown != 0) return;
    night_sheet_put_named(builder, NIGHT_SHEET_ROW_REMAINS, "Remains after pay",
                          night_sheet_subtract(night_sheet_income_of(record), tally->pay_cents));
    night_sheet_put_words(builder, NIGHT_SHEET_KEY_TEXT, "Before goods, rent and VAT.");
}

static void put_counted_note(rows *builder, const night_sheet_line *line) {
    rows_begin(builder, NIGHT_SHEET_ROW_NOTE);
    night_sheet_line_put(builder, NIGHT_SHEET_KEY_TEXT, line);
}

static void put_cut_note(rows *builder, uint32_t staffed) {
    night_sheet_line line;
    if (staffed <= NIGHT_SHEET_SHIFTS_SHOWN) return;
    uint32_t more = staffed - NIGHT_SHEET_SHIFTS_SHOWN;
    night_sheet_line_open(&line);
    night_sheet_line_count(&line, more);
    night_sheet_line_words(&line, more == 1 ? " more shift is not shown." : " more shifts are not shown.");
    put_counted_note(builder, &line);
}

static void put_notes(rows *builder, const night_sheet_tally *tally) {
    night_sheet_line line;
    put_cut_note(builder, tally->staffed);
    if (tally->staffed == 0) {
        night_sheet_put_note(builder, "No shifts are entered for this night, so the pay is not known.");
    }
    if (tally->unknown == 0) return;
    night_sheet_line_open(&line);
    night_sheet_line_count(&line, tally->unknown);
    night_sheet_line_words(&line, " of ");
    night_sheet_line_count(&line, tally->staffed);
    night_sheet_line_words(&line, tally->staffed == 1 ? " shift" : " shifts");
    night_sheet_line_words(&line, tally->unknown == 1 ? " has no pay." : " have no pay.");
    put_counted_note(builder, &line);
}

static void fill_shifts(rows *builder, const void *subject) {
    const night_sheet_read *read = subject;
    night_sheet_tally tally = {0};
    night_sheet_put_row(builder, read);
    walk_night(builder, read, &tally);
    if (tally.staffed > 0) {
        night_sheet_put_named(builder, NIGHT_SHEET_ROW_TOTAL,
                              tally.unknown == 0 ? "Pay of the shifts" : "Known so far", tally.pay_cents);
    }
    put_remains(builder, read, &tally);
    put_notes(builder, &tally);
}

bool night_sheet_shifts_collect(const night_sheet_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows_reply reply = {.fill = fill_shifts, .subject = read};
    if (bytes != NULL) *bytes = 0;
    if (read == NULL || read->sales == NULL || read->venue == NULL || !night_sheet_night_known(read->night)) return false;
    return rows_collect(&reply, place, capacity, bytes);
}
