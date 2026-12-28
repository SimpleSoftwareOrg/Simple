#include <stdint.h>
#include <string.h>

#include "systems/money/money/view_costs/src/view_costs_part.h"

typedef struct gap_why {
    const char *short_words;
    const char *long_words;
} gap_why;

static gap_why why_words(uint8_t why) {
    if (why == COSTS_WHY_NO_RATE) return (gap_why){"no rate", "there is no rate for this day"};
    if (why == COSTS_WHY_TWO_RATES) return (gap_why){"two rates", "two rates say something else"};
    if (why == COSTS_WHY_NOT_KNOWN) return (gap_why){"not known", "nobody has said how many"};
    return (gap_why){"not known", "more than can be counted here"};
}

static const char *unknown_words(const costs_night_row *row) {
    if (row->why == COSTS_WHY_NOT_KNOWN && row->how == MONEY_COSTS_SHARE_OF_DOOR) return "the door or its VAT is not known";
    return why_words(row->why).long_words;
}

static void put_gap(rows *builder, core_str_t name, const char *about, const char *why) {
    rows_begin(builder, VIEW_COSTS_ROW_GAP);
    rows_text(builder, VIEW_COSTS_KEY_NAME, name);
    view_costs_put_words(builder, VIEW_COSTS_KEY_ABOUT, about);
    view_costs_put_words(builder, VIEW_COSTS_KEY_WHY, why);
}

static void put_unknown_rows(rows *builder, const view_costs_sheet_read *read) {
    const costs_night *night = &read->scratch->reckoned;
    for (uint32_t index = 0; index < night->n_rows; index++) {
        const costs_night_row *row = &night->row[index];
        const costs_line *line = &read->book->line[row->line - 1];
        gap_why why = why_words(row->why);
        if (row->known || row->below) continue;
        put_gap(builder, (core_str_t){line->name, line->name_bytes}, unknown_words(row), why.short_words);
    }
}

static core_str_t stored_name(const money_venue_position *position) {
    const char *end = memchr(position->name, '\0', sizeof position->name);
    return (core_str_t){position->name, end == NULL ? sizeof position->name : (size_t)(end - position->name)};
}

static void put_loose(rows *builder, const view_costs_sheet_read *read) {
    const costs_night *night = &read->scratch->reckoned;
    for (uint32_t index = 0; index < night->n_loose; index++) {
        const money_venue_position *position = money_venue_position_of(read->venue, night->loose[index].position);
        view_costs_line name;
        view_costs_open(&name);
        if (position != NULL) {
            core_buf_put_str(&name.out, stored_name(position));
        } else {
            view_costs_say(&name, "A position without a name");
        }
        view_costs_say(&name, ": ");
        view_costs_count(&name, night->loose[index].persons, "person", "people");
        put_gap(builder, core_buf_str(&name.out), "no cost line names this position", "");
    }
}

static void put_vat(rows *builder, const costs_night_income *income) {
    static const char *const names[COSTS_NIGHT_TILLS] = {"The VAT of the bar is not entered", "The VAT of the door is not entered",
                                                         "The VAT of the other tills is not entered"};
    if (income->state == COSTS_NIGHT_SALES_ABSENT) {
        put_gap(builder, core_str_from_cstr("No income is known for this night"), "", "");
        return;
    }
    for (uint32_t till = 0; till < COSTS_NIGHT_TILLS; till++) {
        if (!income->till[till].net_known) put_gap(builder, core_str_from_cstr(names[till]), "", "");
    }
}

uint64_t view_costs_missing_count(const costs_night *night) {
    return (uint64_t)night->n_unknown + night->n_loose;
}

static bool other_gaps(const costs_night *night) {
    return night->income.state != COSTS_NIGHT_SALES_KNOWN ||
           (night->reasons & (COSTS_NIGHT_LEFT_LIMIT | COSTS_NIGHT_LEFT_OVERFLOW)) != 0;
}

static bool something_missing(const costs_night *night) {
    return view_costs_missing_count(night) > 0 || other_gaps(night);
}

void view_costs_fill_missing(rows *builder, const view_costs_sheet_read *read) {
    const costs_night *night = &read->scratch->reckoned;
    view_costs_line head;
    if (!something_missing(night)) return;
    view_costs_open(&head);
    if (other_gaps(night)) view_costs_say(&head, "Something is missing");
    else view_costs_count(&head, view_costs_missing_count(night), "cost is missing", "costs are missing");
    rows_begin(builder, VIEW_COSTS_ROW_MISSING);
    view_costs_put(builder, VIEW_COSTS_KEY_HEAD, &head);
    put_unknown_rows(builder, read);
    put_loose(builder, read);
    put_vat(builder, &night->income);
    if ((night->reasons & (COSTS_NIGHT_LEFT_LIMIT | COSTS_NIGHT_LEFT_OVERFLOW)) != 0) {
        put_gap(builder, core_str_from_cstr("More than can be counted on one night"), "", "");
    }
}
