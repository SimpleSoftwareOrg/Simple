#include <stdint.h>

#include "systems/money/money/view_costs/src/view_costs_part.h"

static void say_number(view_costs_line *how, const costs_night_row *row) {
    if (row->how == MONEY_COSTS_PER_HOUR) view_costs_quarters(how, row->number, "hour", "hours");
    else view_costs_quarters(how, row->number, "person", "people");
}

static bool counts_people(const costs_night_row *row) {
    return row->how == MONEY_COSTS_PER_PERSON_NIGHT || row->how == MONEY_COSTS_PER_PERSON_EVENT ||
           row->how == MONEY_COSTS_PER_HOUR;
}

static bool says_number(const costs_night_row *row) {
    if (!counts_people(row) || row->number == 0) return false;
    return row->from == COSTS_FROM_SHIFTS || row->from == COSTS_FROM_USUAL || row->from == COSTS_FROM_ENTRY;
}

static const char *source_words(uint8_t from) {
    if (from == COSTS_FROM_SHIFTS) return "from the shift list";
    if (from == COSTS_FROM_USUAL) return "as usual";
    if (from == COSTS_FROM_ENTRY) return "entered by an owner";
    if (from == COSTS_FROM_BILL) return "by bill";
    if (from == COSTS_FROM_RATE) return "rate for each night";
    return from == COSTS_NIGHT_FROM_SEVERAL ? "from several sources" : "";
}

static bool nothing_counts(const costs_night_row *row) {
    return row->cents == 0 && row->number == 0;
}

static const char *instead_of_source(const costs_night_row *row) {
    if (row->below) return "not in the result";
    if (!row->known) return "not all of it is known";
    return (row->flags & COSTS_NIGHT_FLAG_LEFT_OUT) != 0 && nothing_counts(row) ? "left out: nothing took place that day" : NULL;
}

static const char *zero_words(const costs_night_row *row) {
    if (row->cents != 0 || row->estimated || row->how == MONEY_COSTS_SHARE_OF_DOOR) return NULL;
    if (row->from == COSTS_FROM_SHIFTS && row->number == 0) return "on a monthly pay";
    return row->from == COSTS_FROM_RATE ? "costs nothing by its rate" : NULL;
}

static void say_source(view_costs_line *how, const costs_night_row *row) {
    const char *zero = zero_words(row);
    if (zero != NULL) {
        view_costs_say(how, zero);
        return;
    }
    if (row->estimated) view_costs_say(how, "estimate: ");
    if (row->how == MONEY_COSTS_SHARE_OF_DOOR && row->from == COSTS_FROM_RATE) {
        view_costs_say(how, "share of the door");
        return;
    }
    if (says_number(row)) {
        say_number(how, row);
        view_costs_say(how, ", ");
    }
    view_costs_say(how, source_words(row->from));
}

static void put_how(rows *builder, const costs_night_row *row) {
    const char *instead = instead_of_source(row);
    view_costs_line how;
    view_costs_open(&how);
    if (instead != NULL) {
        view_costs_put_words(builder, VIEW_COSTS_KEY_HOW, instead);
        return;
    }
    say_source(&how, row);
    if ((row->flags & COSTS_NIGHT_FLAG_LEFT_OUT) != 0) view_costs_say(&how, ", an estimate for a cancelled event is left out");
    if ((row->flags & COSTS_FLAG_PAY_DIFFERS) != 0) view_costs_say(&how, ", the pay at the shift is another; the rate counts");
    view_costs_put(builder, VIEW_COSTS_KEY_HOW, &how);
}

static void put_line(rows *builder, const view_costs_sheet_read *read, const costs_night_row *row) {
    const costs_line *line = &read->book->line[row->line - 1];
    rows_begin(builder, VIEW_COSTS_ROW_LINE);
    rows_text(builder, VIEW_COSTS_KEY_NAME, (core_str_t){line->name, line->name_bytes});
    put_how(builder, row);
    if (row->below && !row->known && row->cents == 0) view_costs_put_words(builder, VIEW_COSTS_KEY_AMOUNT, "not known");
    else view_costs_put_money(builder, VIEW_COSTS_KEY_AMOUNT, "", row->cents);
}

static bool listed(const costs_night_row *row) {
    return row->below || row->known || row->cents != 0;
}

static const char *total_words(const costs_night *night) {
    if (!night->cost_known || night->n_unknown > 0 || night->n_loose > 0) return "Known so far";
    return night->n_estimated > 0 ? "Together, about" : "Together";
}

void view_costs_fill_lines(rows *builder, const view_costs_sheet_read *read) {
    const costs_night *night = &read->scratch->reckoned;
    for (uint32_t pass = 0; pass < 2; pass++) {
        for (uint32_t index = 0; index < night->n_rows; index++) {
            const costs_night_row *row = &night->row[index];
            if (row->below == (pass != 0) && listed(row)) put_line(builder, read, row);
        }
    }
    rows_begin(builder, VIEW_COSTS_ROW_TOTAL);
    view_costs_put_words(builder, VIEW_COSTS_KEY_NAME, total_words(night));
    view_costs_put_money(builder, VIEW_COSTS_KEY_AMOUNT, "", night->cost_cents);
}
