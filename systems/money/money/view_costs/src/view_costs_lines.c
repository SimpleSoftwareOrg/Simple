#include <stdint.h>
#include <string.h>

#include "systems/money/money/view_costs/src/view_costs_part.h"

static const char *const how_words[] = {
    [MONEY_COSTS_PER_PERSON_NIGHT] = "person_night", [MONEY_COSTS_PER_PERSON_EVENT] = "person_event", [MONEY_COSTS_PER_HOUR] = "hour",
    [MONEY_COSTS_PER_NIGHT] = "night",               [MONEY_COSTS_PER_MONTH] = "month",               [MONEY_COSTS_SHARE_OF_DOOR] = "share_of_door"};

static const char *const from_words[] = {
    [COSTS_FROM_BILL] = "bill",   [COSTS_FROM_ENTRY] = "entry", [COSTS_FROM_SHIFTS] = "shifts",
    [COSTS_FROM_USUAL] = "usual", [COSTS_FROM_RATE] = "rate",   [COSTS_NIGHT_FROM_SEVERAL] = "several"};

static const char *const why_words[] = {
    [COSTS_WHY_NOT_KNOWN] = "not_known", [COSTS_WHY_NO_RATE] = "no_rate", [COSTS_WHY_TWO_RATES] = "two_rates",
    [COSTS_NIGHT_WHY_LIMIT] = "too_much", [COSTS_NIGHT_WHY_OVERFLOW] = "too_much"};

typedef struct state_list {
    const char *const *words;
    size_t count;
} state_list;

static void put_state(rows *builder, uint8_t key, uint8_t state, state_list list) {
    if (state >= list.count || list.words[state] == NULL) return;
    rows_text(builder, key, core_str_from_cstr(list.words[state]));
}

static void put_amount(rows *builder, const view_costs_sheet_read *read, const costs_night_row *row) {
    const costs_line *line = &read->book->line[row->line - 1];
    rows_begin(builder, row->below ? VIEW_COSTS_ROW_BELOW : VIEW_COSTS_ROW_LINE);
    rows_text(builder, VIEW_COSTS_KEY_NAME, (core_str_t){line->name, line->name_bytes});
    rows_cents(builder, VIEW_COSTS_KEY_CENTS, row->cents);
    rows_unsigned(builder, VIEW_COSTS_KEY_KNOWN, row->known);
}

static void put_origin(rows *builder, const costs_night_row *row) {
    rows_unsigned(builder, VIEW_COSTS_KEY_ESTIMATED, row->estimated);
    put_state(builder, VIEW_COSTS_KEY_HOW, row->how, (state_list){how_words, sizeof how_words / sizeof how_words[0]});
    put_state(builder, VIEW_COSTS_KEY_FROM, row->from, (state_list){from_words, sizeof from_words / sizeof from_words[0]});
    if (!row->known) put_state(builder, VIEW_COSTS_KEY_WHY, row->why, (state_list){why_words, sizeof why_words / sizeof why_words[0]});
    rows_unsigned(builder, VIEW_COSTS_KEY_QUARTERS, row->number);
    rows_unsigned(builder, VIEW_COSTS_KEY_LEFT_OUT, (row->flags & COSTS_NIGHT_FLAG_LEFT_OUT) != 0);
    rows_unsigned(builder, VIEW_COSTS_KEY_PAY_DIFFERS, (row->flags & COSTS_FLAG_PAY_DIFFERS) != 0);
}

void view_costs_put_lines(rows *builder, const view_costs_sheet_read *read) {
    const costs_night *night = &read->scratch->reckoned;
    for (uint32_t index = 0; index < night->n_rows; index++) {
        const costs_night_row *row = &night->row[index];
        put_amount(builder, read, row);
        if (!row->below) put_origin(builder, row);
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
