#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/argnum/argnum.h"
#include "systems/money/money/costs_fill/src/costs_fill_part.h"

enum { COSTS_FILL_HUNDREDTHS = 100, COSTS_FILL_PER_QUARTER = COSTS_FILL_HUNDREDTHS / MONEY_COSTS_QUARTERS };

static bool read_item_number(costs_ask_work *work, uint32_t *out) {
    int64_t hundredths = 0;
    if (!costs_ask_hundredths(work, "number",
                              (int64_t)(MONEY_COSTS_NUMBER_MAX / MONEY_COSTS_QUARTERS) * COSTS_FILL_HUNDREDTHS,
                              &hundredths))
        return false;
    if (hundredths % COSTS_FILL_PER_QUARTER != 0) {
        args_fail(work->input->reader, "number: whole quarters, such as 2.5.");
        return false;
    }
    *out = core_at_most_u32((uint64_t)(hundredths / COSTS_FILL_PER_QUARTER), MONEY_COSTS_NUMBER_MAX);
    return true;
}

static bool place_taken(const costs_fill_gap_answer *answer, uint32_t count, uint8_t place) {
    for (uint32_t before = 0; before < count; before++) {
        if (answer->items[before].place == place) return true;
    }
    return false;
}

static bool read_item_figure(costs_ask_work *work, costs_fill_gap_item *item) {
    args_field amount = {.name = "amount", .wrong = "amount: euro with at most two decimals, up to 10000000.",
                         .low = -MONEY_COSTS_CENTS_MAX, .high = MONEY_COSTS_CENTS_MAX};
    item->has_number = args_value(work->input->reader, "number") != NULL;
    item->has_amount = args_value(work->input->reader, "amount") != NULL;
    if (item->has_number == item->has_amount) {
        args_fail(work->input->reader, "answers: give exactly one of number or amount.");
        return false;
    }
    if (item->has_amount) return argnum_amount_12(work->input->reader, &amount, &item->amount) == ARGS_GIVEN;
    return read_item_number(work, &item->number);
}

static bool read_item_vat(costs_ask_work *work, costs_fill_gap_item *item) {
    int64_t vat = 0;
    if (args_value(work->input->reader, "vat") == NULL) return true;
    if (!costs_ask_hundredths(work, "vat", MONEY_COSTS_VAT_MAX, &vat)) return false;
    item->vat = core_at_most_u16((uint64_t)vat, MONEY_COSTS_VAT_MAX);
    item->has_vat = true;
    return true;
}

static bool read_item_fields(costs_ask_work *work, costs_fill_gap_item *item, bool duplicate_check,
                             const costs_fill_gap_answer *answer) {
    static const char *const names[] = {"place", "number", "amount", "vat"};
    args_field place = {.name = "place", .missing = "place: required, a whole number from 1 to 48.",
                        .wrong = "place: a whole number from 1 to 48.", .low = 1, .high = COSTS_LINES_CAP};
    int64_t place_val = 0;
    if (!costs_ask_known(work, names, sizeof names / sizeof names[0])) return false;
    if (args_i64(work->input->reader, &place, &place_val) != ARGS_GIVEN) return false;
    if (place_val < 0 || !core_narrow_u8((uint64_t)place_val, &item->place)) {
        args_fail(work->input->reader, place.wrong);
        return false;
    }
    if (duplicate_check && place_taken(answer, answer->item_count, item->place)) {
        args_fail(work->input->reader, "place stands twice in answers.");
        return false;
    }
    return read_item_figure(work, item) && read_item_vat(work, item);
}

static bool read_item(costs_fill_call *call, costs_fill_gap_answer *answer, const json_value_t *element) {
    args_reader *inner = &call->state->inner_reader;
    costs_ask_in *own = &call->state->inner_input;
    costs_ask_work sub = call->work;
    costs_fill_gap_item *item = &answer->items[answer->item_count];
    bool parsed = false;
    *item = (costs_fill_gap_item){0};
    *inner = *call->work.input->reader;
    inner->root = element;
    *own = *call->work.input;
    own->reader = inner;
    sub.input = own;
    if (json_type(element) != JSON_OBJECT) args_fail(inner, "answers: each row needs place and number or amount.");
    else parsed = read_item_fields(&sub, item, answer->item_count > 0u, answer);
    if (!parsed) {
        call->work.input->reader->failed = inner->failed;
        costs_fill_prefix_error(call, answer->item_count, (core_str_t){0}, false);
    }
    return parsed;
}

static bool read_answers(costs_fill_call *call, costs_fill_gap_answer *answer) {
    const json_value_t *list = args_value(call->work.input->reader, "answers");
    size_t len = json_type(list) == JSON_ARRAY ? json_len(list) : 0u;
    if (len == 0u && json_type(list) == JSON_ARRAY && core_str_starts_with(answer->key, core_str_from_cstr("night-"))) {
        costs_ask_refuse(&call->work, "Nothing is entered. Nothing changed.");
        return false;
    }
    if (len == 0u || len > COSTS_GAP_LINES_MAX) {
        args_fail(call->work.input->reader, "answers: a list of 1 to 8 rows.");
        return false;
    }
    for (size_t index = 0; index < len; index++) {
        if (!read_item(call, answer, json_at(list, index))) return false;
        if (answer->items[answer->item_count].has_vat) call->has_any_row_vat = true;
        answer->item_count++;
    }
    return true;
}

bool costs_fill_read_gap(costs_fill_call *call, costs_fill_gap_answer *answer) {
    args_reader *reader = call->work.input->reader;
    args_field usual = {.name = "usual", .wrong = "confirm and usual are true or false."};
    if (!costs_ask_string(&call->work, "gap", &answer->key, "gap: required, the key of a gap.")) return false;
    answer->has_usual = args_value(reader, "usual") != NULL;
    answer->has_answers = args_value(reader, "answers") != NULL;
    if (answer->has_usual && args_bool(reader, &usual, &answer->usual_val) == ARGS_FAILED) return false;
    if (answer->has_answers && !read_answers(call, answer)) return false;
    if (answer->has_usual == answer->has_answers) {
        args_fail(reader, "give exactly one of usual or answers.");
        return false;
    }
    if (answer->has_usual && !answer->usual_val) {
        args_fail(reader, "usual: give true to take the suggestion.");
        return false;
    }
    return true;
}

static bool same_day_rows(const costs_fill_call *call, int32_t day) {
    if (call->count == 0u) return false;
    for (uint32_t index = 0u; index < call->count; index++) {
        if (call->state->rows[index].day != day) return false;
    }
    return true;
}

static bool add_row(costs_fill_call *call, const costs_fill_row *row) {
    static const char one_night[] =
        "this gap needs more than 24 entries on this night; use set_cost for each event of this night. Nothing changed.";
    static const char many_rows[] = "this gap needs more than 24 rows; enter the nights with fill_costs. Nothing changed.";
    if (call->count >= COSTS_ASK_FILL_MAX) {
        costs_ask_refuse(&call->work, same_day_rows(call, row->day) ? one_night : many_rows);
        return false;
    }
    call->state->rows[call->count] = *row;
    call->count++;
    return true;
}

static bool event_needs_entry(const costs_ask_in *input, costs_month_scratch *scratch,
                              const costs_fill_row *base, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    costs_night_input one = {.book = input->book, .venue = input->venue, .sales = input->sales,
                             .picked = &scratch->picked, .day = base->day, .only_event = event};
    return costs_gaps_event_missing(&one, scratch, base->line);
}

static bool add_missing_events(costs_fill_call *call, const costs_fill_row *base, costs_month_scratch *scratch) {
    costs_night_cursor cursor = {.step = 0};
    costs_night_event met;
    uint32_t added = 0;
    while (costs_night_next_event(call->work.input->venue, base->day, &cursor, &met)) {
        costs_fill_row row = *base;
        if (met.cancelled || !event_needs_entry(call->work.input, scratch, base, met.held.identity)) continue;
        memcpy(row.said.event, met.held.identity, MONEY_COSTS_ID_BYTES);
        row.has_event = true;
        if (!add_row(call, &row)) return false;
        added++;
    }
    return added != 0u ? true : add_row(call, base);
}

static bool add_event_rows(costs_fill_call *call, const costs_fill_row *base) {
    core_arena_t *arena = call->work.input->reader->arena;
    size_t mark = core_arena_mark(arena);
    costs_month_scratch *scratch = core_arena_alloc(arena, sizeof *scratch, _Alignof(costs_month_scratch));
    bool added = false;
    if (scratch == NULL) {
        costs_ask_refuse(&call->work, "this cannot be worked out now. Nothing changed.");
        return false;
    }
    costs_pick(call->work.input->book, base->day, base->day, &scratch->picked);
    added = add_missing_events(call, base, scratch);
    if (!core_arena_reset_to(arena, mark)) {
        costs_ask_refuse(&call->work, "this cannot be worked out now. Nothing changed.");
        return false;
    }
    return added;
}

bool costs_fill_add_line_rows(costs_fill_call *call, const costs_fill_row *base) {
    if (base->how != MONEY_COSTS_PER_PERSON_EVENT) return add_row(call, base);
    return add_event_rows(call, base);
}

static void fill_line_row(costs_fill_row *row, const costs_gap *gap, const costs_fill_gap_item *item, uint32_t usual_number) {
    if (item != NULL && item->has_vat) {
        row->has_vat = true;
        row->vat = item->vat;
    }
    if (item != NULL && item->has_amount) {
        row->has_amount = true;
        row->said.amount_cents = item->amount;
        return;
    }
    row->has_number = true;
    row->said.has_number = 1;
    row->said.number = item != NULL ? item->number : usual_number;
    row->from_gap_usual = item == NULL;
    if (item == NULL) {
        row->said.amount_cents = gap->each_cents;
        row->gap_since_day = gap->since_day;
    }
}

static bool expand_line(costs_fill_call *call, const costs_gap *gap, const costs_fill_gap_answer *answer) {
    uint32_t line = gap->line[0];
    uint8_t how = call->work.input->book->line[line - 1u].how;
    const costs_fill_gap_item *item = answer->has_answers ? &answer->items[0] : NULL;
    uint32_t usual_number = 0u;
    if (item == NULL && !core_narrow_u32(gap->each_number, &usual_number)) {
        costs_ask_refuse(&call->work, "this gap has no usual suggestion. Nothing changed.");
        return false;
    }
    for (uint32_t off = 0; off < COSTS_MONTH_NIGHTS_CAP; off++) {
        costs_fill_row row = {.line = line, .day = call->first + (int32_t)off, .how = how};
        if ((gap->nights & (1u << off)) == 0u) continue;
        fill_line_row(&row, gap, item, usual_number);
        if (!costs_fill_add_line_rows(call, &row)) return false;
    }
    return true;
}

static bool expand_bill(costs_fill_call *call, const costs_gap *gap, const costs_fill_gap_answer *answer) {
    uint32_t line = gap->line[0];
    costs_fill_row row = {.line = line, .day = call->first, .how = MONEY_COSTS_PER_MONTH, .has_amount = true};
    row.said.amount_cents = answer->has_usual ? gap->each_cents : answer->items[0].amount;
    if (answer->has_answers && answer->items[0].has_vat) {
        row.has_vat = true;
        row.vat = answer->items[0].vat;
    }
    return add_row(call, &row);
}

static costs_fill_row crew_row(const costs_book *book, uint32_t line, int32_t day, uint32_t quarters) {
    costs_fill_row row = {.line = line, .day = day, .how = book->line[line - 1u].how};
    if (quarters == 0u) {
        row.has_amount = true;
    } else {
        row.has_number = true;
        row.said.has_number = 1;
        row.said.number = quarters;
    }
    return row;
}

static void collect_crew_answers(const costs_fill_gap_answer *answer, uint32_t numbers[COSTS_GAP_LINES_MAX],
                                 uint16_t vats[COSTS_GAP_LINES_MAX], bool has_vats[COSTS_GAP_LINES_MAX]) {
    for (uint32_t index = 0; index < answer->item_count; index++) {
        const costs_fill_gap_item *item = &answer->items[index];
        numbers[item->place - 1u] = item->number;
        has_vats[item->place - 1u] = item->has_vat;
        vats[item->place - 1u] = item->vat;
    }
}

static bool expand_crew(costs_fill_call *call, const costs_gap *gap, const costs_fill_gap_answer *answer) {
    uint32_t numbers[COSTS_GAP_LINES_MAX] = {0};
    uint16_t vats[COSTS_GAP_LINES_MAX] = {0};
    bool has_vats[COSTS_GAP_LINES_MAX] = {false};
    collect_crew_answers(answer, numbers, vats, has_vats);
    for (uint32_t off = 0; off < COSTS_MONTH_NIGHTS_CAP; off++) {
        if ((gap->nights & (1u << off)) == 0u) continue;
        for (uint32_t index = 0; index < gap->n_lines; index++) {
            costs_fill_row row = crew_row(call->work.input->book, gap->line[index], call->first + (int32_t)off, numbers[index]);
            row.has_vat = has_vats[index];
            row.vat = vats[index];
            if (!costs_fill_add_line_rows(call, &row)) return false;
        }
    }
    return true;
}

bool costs_fill_number_fits(costs_fill_call *call, uint32_t index, uint32_t line, const costs_fill_gap_item *item) {
    bool hourly = call->work.input->book->line[line - 1u].how == MONEY_COSTS_PER_HOUR;
    if (hourly) {
        if (item->number <= COSTS_FILL_HOURS_QUARTERS_MAX) return true;
        costs_fill_refuse_row(call, index, line, "hours must be from 0 to 216 in quarters.");
        return false;
    }
    if (item->number % MONEY_COSTS_QUARTERS == 0u && item->number / MONEY_COSTS_QUARTERS <= COSTS_FILL_PEOPLE_MAX) {
        return true;
    }
    costs_fill_refuse_row(call, index, line, "people must be a whole number from 0 to 9.");
    return false;
}

static bool crew_item_fits(costs_fill_call *call, uint32_t index, uint32_t line, const costs_fill_gap_item *item) {
    bool hourly = call->work.input->book->line[line - 1u].how == MONEY_COSTS_PER_HOUR;
    if (!item->has_number) {
        costs_fill_refuse_row(call, index, line,
                              hourly ? "for a crew gap give number (hours, 0 to 216 in quarters)."
                                     : "for a crew gap give number (people, 0 to 9).");
        return false;
    }
    return costs_fill_number_fits(call, index, line, item);
}

static bool crew_answers_fit(costs_fill_call *call, const costs_gap *gap, const costs_fill_gap_answer *answer) {
    for (uint32_t index = 0; index < answer->item_count; index++) {
        const costs_fill_gap_item *item = &answer->items[index];
        uint32_t line;
        if (item->place > gap->n_lines) {
            costs_fill_refuse_row(call, index, 0u, "a place is past the lines of this crew gap.");
            return false;
        }
        line = gap->line[item->place - 1u];
        if (!crew_item_fits(call, index, line, item)) return false;
    }
    return true;
}

static bool single_place_one(costs_fill_call *call, const costs_fill_gap_answer *answer, const char *words) {
    if (answer->item_count == 1u && answer->items[0].place == 1u) return true;
    costs_ask_refuse(&call->work, words);
    return false;
}

static bool usual_values_fit(const costs_gap *gap) {
    if (!gap->suggested) return false;
    if (gap->kind == COSTS_GAP_BILL) {
        return gap->each_cents >= -MONEY_COSTS_CENTS_MAX && gap->each_cents <= MONEY_COSTS_CENTS_MAX;
    }
    if (gap->each_number == 0u || gap->each_number > MONEY_COSTS_NUMBER_MAX) return false;
    return gap->each_cents >= -MONEY_COSTS_CENTS_MAX && gap->each_cents <= MONEY_COSTS_CENTS_MAX;
}

static bool answer_fits_gap(costs_fill_call *call, const costs_gap *gap, const costs_fill_gap_answer *answer) {
    if (answer->has_usual) {
        if (usual_values_fit(gap)) return true;
        costs_ask_refuse(&call->work, "this gap has no usual suggestion. Nothing changed.");
        return false;
    }
    if (gap->kind == COSTS_GAP_CREW) return crew_answers_fit(call, gap, answer);
    if (gap->kind == COSTS_GAP_LINE) {
        return single_place_one(call, answer, "for a line gap give one row with place 1. Nothing changed.");
    }
    if (!single_place_one(call, answer, "for a bill gap give one row with place 1. Nothing changed.")) return false;
    if (answer->items[0].has_amount) return true;
    costs_ask_refuse(&call->work, "for a bill gap give amount. Nothing changed.");
    return false;
}

typedef enum costs_gap_lookup {
    COSTS_GAP_FOUND,
    COSTS_GAP_MISSING,
    COSTS_GAP_NO_ROOM
} costs_gap_lookup;

static costs_gap_lookup find_gap_now(costs_fill_call *call, core_str_t key, costs_gap *copy, uint32_t *left_out) {
    const costs_ask_in *input = call->work.input;
    core_arena_t *arena = input->reader->arena;
    size_t mark = core_arena_mark(arena);
    costs_month_input month_in = {.book = input->book, .venue = input->venue, .sales = input->sales,
                                  .first = call->first, .tonight = input->today};
    costs_fill_gap_room *room = core_arena_alloc(arena, sizeof *room, _Alignof(costs_fill_gap_room));
    const costs_gap *found;
    if (room == NULL) return COSTS_GAP_NO_ROOM;
    if (core_str_starts_with(key, core_str_from_cstr("night-")) || core_str_starts_with(key, core_str_from_cstr("bill-"))) {
        costs_gaps_find_nights(&month_in, &room->scratch, &room->gaps);
    } else {
        costs_gaps_find(&month_in, &room->scratch, &room->gaps);
    }
    *left_out = room->gaps.left_out;
    found = costs_gaps_named(&room->gaps, key);
    if (found != NULL) *copy = *found;
    if (!core_arena_reset_to(arena, mark)) return COSTS_GAP_NO_ROOM;
    return found != NULL ? COSTS_GAP_FOUND : COSTS_GAP_MISSING;
}

static bool refuse_gap_lookup(costs_fill_call *call, costs_gap_lookup lookup, uint32_t left_out) {
    if (lookup == COSTS_GAP_NO_ROOM) {
        costs_ask_refuse(&call->work, "this cannot be worked out now. Nothing changed.");
        return false;
    }
    costs_ask_refuse(&call->work, left_out != 0u
                                      ? "There are more questions than fit on one page. Answer the first ones, then look again."
                                      : "This is filled in already.");
    return false;
}

bool costs_fill_expand_gap(costs_fill_call *call, const costs_fill_gap_answer *answer) {
    uint32_t left_out = 0u;
    costs_gap copy = {0};
    costs_gap_lookup lookup = find_gap_now(call, answer->key, &copy, &left_out);
    if (lookup != COSTS_GAP_FOUND) return refuse_gap_lookup(call, lookup, left_out);
    call->is_gap = true;
    call->gap_is_line = copy.kind == COSTS_GAP_LINE;
    call->gap_is_night = copy.kind == COSTS_GAP_NIGHT;
    if (copy.kind == COSTS_GAP_NIGHT) return costs_fill_expand_night(call, &copy, answer);
    if (!answer_fits_gap(call, &copy, answer)) return false;
    call->gap_vat_known = copy.vat_known;
    if (copy.kind == COSTS_GAP_CREW) return expand_crew(call, &copy, answer);
    if (copy.kind == COSTS_GAP_BILL) return expand_bill(call, &copy, answer);
    return expand_line(call, &copy, answer);
}
