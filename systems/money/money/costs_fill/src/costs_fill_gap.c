#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/argnum/argnum.h"
#include "systems/money/money/costs_fill/src/costs_fill_part.h"

enum { COSTS_FILL_HUNDREDTHS = 100, COSTS_FILL_PER_QUARTER = COSTS_FILL_HUNDREDTHS / MONEY_COSTS_QUARTERS };

static const char *const people_names[COSTS_GAP_LINES_MAX] = {
    "people_1", "people_2", "people_3", "people_4", "people_5", "people_6", "people_7", "people_8"};

static bool read_people(args_reader *reader, costs_fill_gap_answer *answer) {
    for (uint32_t index = 0; index < COSTS_GAP_LINES_MAX; index++) {
        args_field field = {.name = people_names[index], .wrong = "people_1 to people_8: whole numbers from 0 to 9.",
                            .low = 0, .high = COSTS_FILL_PEOPLE_MAX};
        int64_t val = 0;
        args_rc rc = args_i64(reader, &field, &val);
        if (rc == ARGS_FAILED) return false;
        if (rc != ARGS_GIVEN) continue;
        answer->has_people = true;
        answer->people[index] = (uint32_t)val;
    }
    return true;
}

static bool read_gap_number(costs_fill_call *call, uint32_t *out) {
    int64_t hundredths = 0;
    if (!costs_ask_hundredths(&call->work, "number",
                              (int64_t)(MONEY_COSTS_NUMBER_MAX / MONEY_COSTS_QUARTERS) * COSTS_FILL_HUNDREDTHS,
                              &hundredths))
        return false;
    if (hundredths % COSTS_FILL_PER_QUARTER != 0) {
        args_fail(call->work.input->reader, "number: whole quarters, such as 2.5.");
        return false;
    }
    *out = core_at_most_u32((uint64_t)(hundredths / COSTS_FILL_PER_QUARTER), MONEY_COSTS_NUMBER_MAX);
    return true;
}

static bool read_answer_value(costs_fill_call *call, costs_fill_gap_answer *answer) {
    args_reader *reader = call->work.input->reader;
    args_field usual = {.name = "usual", .wrong = "confirm and usual are true or false."};
    args_field amount = {.name = "amount", .wrong = "amount: euro with at most two decimals, up to 10000000.",
                         .low = -MONEY_COSTS_CENTS_MAX, .high = MONEY_COSTS_CENTS_MAX};
    answer->has_usual = args_value(reader, "usual") != NULL;
    answer->has_number = args_value(reader, "number") != NULL;
    answer->has_amount = args_value(reader, "amount") != NULL;
    if (answer->has_usual && args_bool(reader, &usual, &answer->usual_val) == ARGS_FAILED) return false;
    if (answer->has_amount && argnum_amount_12(reader, &amount, &answer->amount) == ARGS_FAILED) return false;
    if (answer->has_number && !read_gap_number(call, &answer->number)) return false;
    return read_people(reader, answer);
}

bool costs_fill_read_gap(costs_fill_call *call, costs_fill_gap_answer *answer) {
    uint32_t groups;
    if (!costs_ask_string(&call->work, "gap", &answer->key, "gap: required, the key of a gap.")) return false;
    if (!read_answer_value(call, answer)) return false;
    groups = (answer->has_usual ? 1u : 0u) + (answer->has_number ? 1u : 0u) + (answer->has_amount ? 1u : 0u) +
             (answer->has_people ? 1u : 0u);
    if (groups != 1u) {
        args_fail(call->work.input->reader, "give exactly one of usual, number, amount, or people_1 to people_8.");
        return false;
    }
    if (answer->has_usual && !answer->usual_val) {
        args_fail(call->work.input->reader, "usual: give true to take the suggestion.");
        return false;
    }
    return true;
}

static bool add_row(costs_fill_call *call, const costs_fill_row *row) {
    if (call->count >= COSTS_ASK_FILL_MAX) {
        costs_ask_refuse(&call->work, "this gap needs more than 64 rows; enter the nights with fill_costs. Nothing changed.");
        return false;
    }
    call->state->rows[call->count] = *row;
    call->count++;
    return true;
}

static bool expand_line(costs_fill_call *call, const costs_gap *gap, const costs_fill_gap_answer *answer) {
    uint32_t line = gap->line[0];
    uint8_t how = call->work.input->book->line[line - 1].how;
    for (uint32_t off = 0; off < COSTS_MONTH_NIGHTS_CAP; off++) {
        costs_fill_row row = {.line = line, .day = call->first + (int32_t)off, .how = how};
        if ((gap->nights & (1u << off)) == 0u) continue;
        if (answer->has_amount) {
            row.has_amount = true;
            row.said.amount_cents = answer->amount;
        } else {
            row.has_number = true;
            row.said.has_number = 1;
            row.said.number = answer->has_usual ? (uint32_t)gap->each_number : answer->number;
        }
        if (!add_row(call, &row)) return false;
    }
    return true;
}

static bool expand_bill(costs_fill_call *call, const costs_gap *gap, const costs_fill_gap_answer *answer) {
    uint32_t line = gap->line[0];
    costs_fill_row row = {.line = line, .day = call->first, .how = MONEY_COSTS_PER_MONTH, .has_amount = true};
    row.said.amount_cents = answer->has_usual ? gap->each_cents : answer->amount;
    return add_row(call, &row);
}

static bool people_fit_gap(costs_fill_call *call, const costs_gap *gap) {
    for (uint32_t index = gap->n_lines; index < COSTS_GAP_LINES_MAX; index++) {
        if (args_value(call->work.input->reader, people_names[index]) == NULL) continue;
        costs_ask_refuse(&call->work, "a people argument is past the lines of this crew gap. Nothing changed.");
        return false;
    }
    return true;
}

static costs_fill_row crew_row(const costs_book *book, uint32_t line, int32_t day, uint32_t people) {
    costs_fill_row row = {.line = line, .day = day, .how = book->line[line - 1].how};
    if (people == 0u) {
        row.has_amount = true;
    } else {
        row.has_number = true;
        row.said.has_number = 1;
        row.said.number = people * MONEY_COSTS_QUARTERS;
    }
    return row;
}

static bool expand_crew(costs_fill_call *call, const costs_gap *gap, const costs_fill_gap_answer *answer) {
    if (!people_fit_gap(call, gap)) return false;
    for (uint32_t off = 0; off < COSTS_MONTH_NIGHTS_CAP; off++) {
        if ((gap->nights & (1u << off)) == 0u) continue;
        for (uint32_t index = 0; index < gap->n_lines; index++) {
            costs_fill_row row = crew_row(call->work.input->book, gap->line[index], call->first + (int32_t)off,
                                          answer->people[index]);
            if (!add_row(call, &row)) return false;
        }
    }
    return true;
}

static bool answer_fits_gap(costs_fill_call *call, const costs_gap *gap, const costs_fill_gap_answer *answer) {
    if (answer->has_usual && !gap->suggested) {
        costs_ask_refuse(&call->work, "this gap has no usual suggestion. Nothing changed.");
        return false;
    }
    if (answer->has_people && gap->kind != COSTS_GAP_CREW) {
        costs_ask_refuse(&call->work, "people_1 to people_8 are only for a crew gap. Nothing changed.");
        return false;
    }
    if (answer->has_number && gap->kind != COSTS_GAP_LINE) {
        costs_ask_refuse(&call->work, "number is only for a line gap. Nothing changed.");
        return false;
    }
    if (answer->has_amount && gap->kind == COSTS_GAP_CREW) {
        costs_ask_refuse(&call->work, "for a crew gap give people_1 to people_8. Nothing changed.");
        return false;
    }
    return true;
}

bool costs_fill_expand_gap(costs_fill_call *call, const costs_fill_gap_answer *answer) {
    const costs_ask_in *input = call->work.input;
    costs_month_input month_in = {.book = input->book, .venue = input->venue, .sales = input->sales,
                                  .first = call->first, .tonight = input->today};
    costs_fill_gap_room *room = &call->state->work.gap;
    const costs_gap *found;
    costs_gap copy;
    costs_gaps_find(&month_in, &room->scratch, &room->gaps);
    found = costs_gaps_named(&room->gaps, answer->key);
    if (found == NULL) {
        costs_ask_refuse(&call->work, "This is filled in already.");
        return false;
    }
    copy = *found;
    if (!answer_fits_gap(call, &copy, answer)) return false;
    if (copy.kind == COSTS_GAP_CREW) return expand_crew(call, &copy, answer);
    if (copy.kind == COSTS_GAP_BILL) return expand_bill(call, &copy, answer);
    return expand_line(call, &copy, answer);
}
