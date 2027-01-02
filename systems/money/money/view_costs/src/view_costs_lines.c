#include <stdint.h>
#include <string.h>

#include "systems/money/money/view_costs/src/view_costs_part.h"

static const char *const how_words[] = {
    [MONEY_COSTS_PER_PERSON_NIGHT] = "person_night", [MONEY_COSTS_PER_PERSON_EVENT] = "person_event", [MONEY_COSTS_PER_HOUR] = "hour",
    [MONEY_COSTS_PER_NIGHT] = "night",               [MONEY_COSTS_PER_MONTH] = "month",               [MONEY_COSTS_SHARE_OF_DOOR] = "share_of_door"};

static const char *const source_words[] = {
    [COSTS_FROM_BILL] = "bill",   [COSTS_FROM_ENTRY] = "entry", [COSTS_FROM_SHIFTS] = "shifts",
    [COSTS_FROM_USUAL] = "usual", [COSTS_FROM_RATE] = "rate",   [COSTS_NIGHT_FROM_SEVERAL] = "several"};

static const char *why_word(uint8_t why) {
    if (why == COSTS_WHY_NOT_KNOWN) return "entry";
    if (why == COSTS_WHY_NO_RATE) return "rate";
    return why == COSTS_WHY_TWO_RATES ? "two_rates" : "part";
}

static void put_word(rows *builder, uint8_t key, const char *word) {
    if (word != NULL) rows_text(builder, key, core_str_from_cstr(word));
}

static void begin_named(rows *builder, const view_costs_sheet_read *read, const costs_night_row *row, uint8_t shape) {
    const costs_line *line = &read->book->line[row->line - 1];
    rows_begin(builder, shape);
    rows_text(builder, VIEW_COSTS_KEY_NAME, (core_str_t){line->name, line->name_bytes});
}

static void put_amount(rows *builder, const costs_night_row *row) {
    rows_cents(builder, VIEW_COSTS_KEY_CENTS, row->cents);
    rows_unsigned(builder, VIEW_COSTS_KEY_KNOWN, row->known);
    rows_unsigned(builder, VIEW_COSTS_KEY_ESTIMATED, row->estimated);
}

static bool nothing_counts(const costs_night_row *row) {
    return row->cents == 0 && row->number == 0;
}

static bool left_out(const costs_night_row *row) {
    return (row->flags & COSTS_NIGHT_FLAG_LEFT_OUT) != 0;
}

static bool day_is_only_till(const view_costs_sheet_read *read) {
    return read->scratch->gathered.n_events == 0 &&
           costs_day_said(read->book, read->night) == MONEY_COSTS_DAY_IS_TILL;
}

static const char *word_of_nothing(const costs_night_row *row, bool only_till) {
    if (left_out(row) && nothing_counts(row)) return only_till ? "only_till" : "cancelled";
    if (row->cents != 0 || row->estimated || row->how == MONEY_COSTS_SHARE_OF_DOOR) return NULL;
    if (row->from == COSTS_FROM_RATE) return "free";
    return row->from == COSTS_FROM_SHIFTS && row->number == 0 ? "salary" : NULL;
}

static const char *source_word(const costs_night_row *row, bool only_till) {
    const char *nothing = word_of_nothing(row, only_till);
    if (nothing != NULL) return nothing;
    if (row->how == MONEY_COSTS_SHARE_OF_DOOR && row->from == COSTS_FROM_RATE) return "share";
    return row->from < sizeof source_words / sizeof source_words[0] ? source_words[row->from] : NULL;
}

static bool counts_people(const costs_night_row *row) {
    if (row->number == 0 || (row->how != MONEY_COSTS_PER_PERSON_NIGHT && row->how != MONEY_COSTS_PER_PERSON_EVENT &&
                             row->how != MONEY_COSTS_PER_HOUR)) return false;
    return row->from == COSTS_FROM_SHIFTS || row->from == COSTS_FROM_USUAL || row->from == COSTS_FROM_ENTRY;
}

static void put_how(rows *builder, const costs_night_row *row) {
    put_word(builder, VIEW_COSTS_KEY_HOW, row->how < sizeof how_words / sizeof how_words[0] ? how_words[row->how] : NULL);
}

static void put_left_out(rows *builder, const costs_night_row *row) {
    rows_unsigned(builder, VIEW_COSTS_KEY_LEFT_OUT, left_out(row));
}

static void put_only_till(rows *builder, const view_costs_sheet_read *read) {
    rows_unsigned(builder, VIEW_COSTS_KEY_ONLY_TILL, day_is_only_till(read));
}

static void put_origin(rows *builder, const costs_night_row *row, bool only_till) {
    put_how(builder, row);
    put_word(builder, VIEW_COSTS_KEY_SOURCE, source_word(row, only_till));
    if (!row->known) put_word(builder, VIEW_COSTS_KEY_WHY, why_word(row->why));
    if (counts_people(row)) rows_unsigned(builder, VIEW_COSTS_KEY_QUARTERS, row->number);
    put_left_out(builder, row);
    rows_unsigned(builder, VIEW_COSTS_KEY_PAY_DIFFERS, (row->flags & COSTS_FLAG_PAY_DIFFERS) != 0);
    rows_unsigned(builder, VIEW_COSTS_KEY_ONLY_TILL, only_till);
}

static void put_whole(rows *builder, const view_costs_sheet_read *read, const costs_night_row *row) {
    begin_named(builder, read, row, row->below ? VIEW_COSTS_ROW_BELOW : VIEW_COSTS_ROW_LINE);
    put_amount(builder, row);
    if (row->below) {
        put_left_out(builder, row);
        put_only_till(builder, read);
        return;
    }
    put_origin(builder, row, day_is_only_till(read));
}

static void put_short(rows *builder, const view_costs_sheet_read *read, const costs_night_row *row) {
    begin_named(builder, read, row, row->below ? VIEW_COSTS_ROW_MORE_BELOW : VIEW_COSTS_ROW_MORE);
    put_amount(builder, row);
    if (row->below) {
        put_left_out(builder, row);
        put_only_till(builder, read);
    }
}

static void put_gap(rows *builder, const view_costs_sheet_read *read, const costs_night_row *row) {
    begin_named(builder, read, row, VIEW_COSTS_ROW_GAP);
    put_how(builder, row);
    put_word(builder, VIEW_COSTS_KEY_WHY, why_word(row->why));
}

void view_costs_put_lines(rows *builder, const view_costs_sheet_read *read) {
    const costs_night *night = &read->scratch->reckoned;
    const view_costs_choice *choice = &read->scratch->choice;
    for (uint32_t index = 0; index < night->n_rows; index++) {
        const costs_night_row *row = &night->row[index];
        if (choice->gap[index]) put_gap(builder, read, row);
        if (choice->whole[index]) put_whole(builder, read, row);
        else if (view_costs_is_short(read, index)) put_short(builder, read, row);
    }
}

static void put_position(rows *builder, const money_venue_position *position) {
    if (position == NULL) return;
    const char *end = memchr(position->name, '\0', sizeof position->name);
    size_t length = end == NULL ? sizeof position->name : (size_t)(end - position->name);
    rows_text(builder, VIEW_COSTS_KEY_NAME, (core_str_t){position->name, length});
}

void view_costs_put_loose(rows *builder, const view_costs_sheet_read *read) {
    const costs_night *night = &read->scratch->reckoned;
    for (uint32_t index = 0; index < night->n_loose; index++) {
        rows_begin(builder, VIEW_COSTS_ROW_LOOSE);
        put_position(builder, money_venue_position_of(read->venue, night->loose[index].position));
        rows_unsigned(builder, VIEW_COSTS_KEY_PERSONS, night->loose[index].persons);
    }
}
