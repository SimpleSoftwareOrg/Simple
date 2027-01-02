#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argnum/argnum.h"
#include "systems/money/money/costs_fill/src/costs_fill_part.h"

enum { COSTS_FILL_HUNDREDTHS = 100, COSTS_FILL_PER_QUARTER = COSTS_FILL_HUNDREDTHS / MONEY_COSTS_QUARTERS };

static bool same_row_place(const costs_fill_row *left, const costs_fill_row *right) {
    if (left->line != right->line || left->day != right->day) return false;
    if (!left->has_event || !right->has_event) return true;
    return costs_same_id(left->said.event, right->said.event);
}

static bool duplicate_row(const costs_fill_call *call, uint32_t index, const costs_fill_row *row) {
    for (uint32_t before = 0; before < index; before++) {
        if (same_row_place(&call->state->rows[before], row)) return true;
    }
    return false;
}

static bool read_row_date(costs_fill_call *call, uint32_t index, costs_enter_call *sub, int32_t *day) {
    args_field date = {.name = "date", .missing = "date: required, the night as YYYY-MM-DD.",
                       .wrong = "a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."};
    if (sub->how == MONEY_COSTS_PER_MONTH) {
        if (args_value(sub->work.input->reader, "date") != NULL) {
            costs_fill_refuse_row(call, index, sub->line, "is per month; leave date out.");
            return false;
        }
        *day = call->first;
        return true;
    }
    if (argday_day_2000(sub->work.input->reader, &date, day) != ARGS_GIVEN) return false;
    if (*day < call->first || *day > call->last) {
        costs_fill_refuse_row(call, index, sub->line, "date is outside the requested month.");
        return false;
    }
    return true;
}

static bool read_row_number(costs_enter_call *sub, costs_fill_row *row) {
    int64_t high = (int64_t)(MONEY_COSTS_NUMBER_MAX / MONEY_COSTS_QUARTERS) * COSTS_FILL_HUNDREDTHS;
    int64_t hundredths = 0;
    if (!costs_ask_hundredths(&sub->work, "number", high, &hundredths)) return false;
    if (hundredths % COSTS_FILL_PER_QUARTER != 0) {
        args_fail(sub->work.input->reader, "number: whole quarters, such as 2.5.");
        return false;
    }
    row->said.number = core_at_most_u32((uint64_t)(hundredths / COSTS_FILL_PER_QUARTER), MONEY_COSTS_NUMBER_MAX);
    row->said.has_number = 1;
    return true;
}

static bool read_row_value(costs_fill_call *call, uint32_t index, costs_enter_call *sub, costs_fill_row *row) {
    args_field amount = {.name = "amount", .wrong = "amount: euro with at most two decimals, up to 10000000.",
                         .low = -MONEY_COSTS_CENTS_MAX, .high = MONEY_COSTS_CENTS_MAX};
    row->has_amount = args_value(sub->work.input->reader, "amount") != NULL;
    row->has_number = args_value(sub->work.input->reader, "number") != NULL;
    if (row->has_amount == row->has_number) {
        costs_fill_refuse_row(call, index, sub->line, "give exactly one of amount or number.");
        return false;
    }
    if (row->has_amount) return argnum_amount_12(sub->work.input->reader, &amount, &row->said.amount_cents) == ARGS_GIVEN;
    return read_row_number(sub, row);
}

static void begin_row(costs_fill_call *call, const json_value_t *element) {
    args_reader *inner = &call->state->inner_reader;
    costs_ask_in *own = &call->state->inner_input;
    costs_enter_call *sub = &call->state->scratch_call;
    *inner = *call->work.input->reader;
    inner->root = element;
    *own = *call->work.input;
    own->reader = inner;
    *sub = (costs_enter_call){.work = call->work, .room = call->state->enter};
    sub->work.input = own;
}

static core_str_t row_label(const costs_fill_call *call, const json_value_t *element, bool *raw_name) {
    const costs_enter_call *sub = &call->state->scratch_call;
    const json_value_t *raw;
    core_str_t label = {0};
    *raw_name = false;
    if (sub->line != 0u) return costs_words_name(call->work.input->book, sub->line);
    if (json_type(element) != JSON_OBJECT) return label;
    raw = json_obj_get(element, core_str_from_cstr("line"));
    if (json_get_str(raw, &label)) *raw_name = true;
    return label;
}

static bool parse_row_fields(costs_fill_call *call, uint32_t index, costs_fill_row *row) {
    static const char *const names[] = {"line", "date", "amount", "number"};
    costs_enter_call *sub = &call->state->scratch_call;
    if (!costs_ask_known(&sub->work, names, sizeof names / sizeof names[0])) return false;
    sub->line = costs_ask_line(&sub->work, "line");
    if (sub->line == 0u) return false;
    sub->how = call->work.input->book->line[sub->line - 1u].how;
    if (!read_row_date(call, index, sub, &row->day)) return false;
    if (!read_row_value(call, index, sub, row)) return false;
    row->line = sub->line;
    row->how = sub->how;
    return true;
}

static bool parse_row(costs_fill_call *call, uint32_t index, const json_value_t *element) {
    costs_fill_row *row = &call->state->rows[index];
    bool parsed = false;
    bool raw_name = false;
    memset(row, 0, sizeof *row);
    begin_row(call, element);
    if (json_type(element) != JSON_OBJECT) {
        args_fail(&call->state->inner_reader, "rows: each row is {line, amount} or {line, number}.");
    } else {
        parsed = parse_row_fields(call, index, row);
    }
    if (!parsed) {
        call->work.input->reader->failed = call->state->inner_reader.failed;
        if (call->state->inner_reader.failed || call->state->scratch_call.line == 0u) {
            costs_fill_prefix_error(call, index, row_label(call, element, &raw_name), raw_name);
        }
    }
    return parsed;
}

static bool parse_row_at(costs_fill_call *call, const json_value_t *rows, size_t index) {
    uint32_t row_index = 0u;
    if (!core_narrow_u32(index, &row_index)) {
        args_fail(call->work.input->reader, "At most 24 at once: save some first.");
        return false;
    }
    return parse_row(call, row_index, json_at(rows, index));
}

bool costs_fill_read_rows(costs_fill_call *call) {
    const json_value_t *rows = args_value(call->work.input->reader, "rows");
    size_t len = json_type(rows) == JSON_ARRAY ? json_len(rows) : 0u;
    if (len == 0u) {
        args_fail(call->work.input->reader, "rows: a list of 1 to 24 rows.");
        return false;
    }
    if (len > COSTS_ASK_FILL_MAX) {
        args_fail(call->work.input->reader, "At most 24 at once: save some first.");
        return false;
    }
    for (size_t index = 0; index < len; index++) {
        if (!parse_row_at(call, rows, index)) return false;
        call->count++;
    }
    return true;
}

static bool pick_stored_event(costs_fill_call *call, uint32_t index, costs_enter_call *sub) {
    costs_enter_found stored = costs_enter_search(sub, sub->night);
    if (stored.count == 1u) {
        memcpy(sub->said.event, stored.found->said.event, MONEY_COSTS_ID_BYTES);
        return true;
    }
    costs_fill_refuse_row(call, index, sub->line,
                          stored.count == 0u ? "has no event on that night; use set_cost for it."
                                             : "has more than one fitting event; use set_cost for it.");
    return false;
}

static bool pick_event(costs_fill_call *call, uint32_t index, costs_enter_call *sub, costs_fill_row *row) {
    costs_enter_fitting found;
    uint32_t count;
    if (sub->how != MONEY_COSTS_PER_PERSON_EVENT || row->has_event) return true;
    found = costs_enter_events_that_fit(sub);
    count = found.n_live != 0u ? found.n_live : found.n_cancelled;
    if (count > 1u) {
        costs_fill_refuse_row(call, index, sub->line, "has more than one fitting event; use set_cost for it.");
        return false;
    }
    if (count == 0u) {
        if (!pick_stored_event(call, index, sub)) return false;
    } else {
        memcpy(sub->said.event, found.n_live != 0u ? found.live : found.cancelled, MONEY_COSTS_ID_BYTES);
    }
    memcpy(row->said.event, sub->said.event, MONEY_COSTS_ID_BYTES);
    row->has_event = true;
    return true;
}

static bool has_room(costs_fill_call *call) {
    const costs_book *book = call->work.input->book;
    bool numbered = (uint64_t)costs_entry_last(book) + call->write_count + 1u <= MONEY_COSTS_FACT_MAX;
    bool room = book->n_entries < COSTS_ENTRIES_CAP && call->write_count < COSTS_ENTRIES_CAP - book->n_entries;
    if (numbered && room) return true;
    costs_ask_refuse(&call->work, "the book of the costs is full for this. Nothing changed.");
    return false;
}

static bool row_unchanged(const costs_fill_call *call, const costs_enter_call *sub) {
    if (sub->old == NULL || !costs_enter_same_figures(&sub->old->said, &sub->said)) return false;
    return core_str_eq(costs_words_stored(sub->old->reason, MONEY_COSTS_REASON_MAX), call->reason);
}

static bool accept_entry(costs_fill_call *call, uint32_t index, costs_enter_call *sub, costs_fill_row *row) {
    const costs_book *book = call->work.input->book;
    uint8_t why;
    row->unchanged = row_unchanged(call, sub);
    if (row->unchanged) return true;
    if (!has_room(call)) return false;
    sub->said.fact = costs_entry_last(book) + 1u + call->write_count;
    why = costs_entry_refused(book, &sub->said);
    if (why != COSTS_ENTRY_STANDS) {
        costs_fill_refuse_row(call, index, row->line, costs_enter_why_words(why));
        return false;
    }
    call->write_count++;
    return true;
}

static void prepare_entry(costs_fill_call *call, costs_fill_row *row, costs_enter_call *sub) {
    row->said.line = row->line;
    row->said.day = row->day;
    row->said.person = call->work.input->person;
    row->said.state = MONEY_COSTS_ENTRY_REAL;
    row->said.reason_bytes = core_at_most_u16(call->reason.len, MONEY_COSTS_REASON_MAX);
    *sub = (costs_enter_call){.work = call->work, .room = call->state->enter, .said = row->said,
                              .reason = call->reason, .night = row->day, .line = row->line, .how = row->how,
                              .has_amount = row->has_amount};
}

static bool settle_one(costs_fill_call *call, uint32_t index) {
    costs_fill_row *row = &call->state->rows[index];
    costs_enter_call *sub = &call->state->scratch_call;
    uint32_t holder;
    if (duplicate_row(call, index, row)) {
        costs_fill_refuse_row(call, index, row->line, "is named twice on that night.");
        return false;
    }
    prepare_entry(call, row, sub);
    if (!pick_event(call, index, sub, row)) return false;
    holder = costs_enter_holder_there(sub);
    if (holder != 0u) {
        sub->old = costs_entry_living(call->work.input->book, sub->line, holder);
        sub->said.replaces = holder;
    }
    if (!costs_fill_resolve_figures(call, index, sub) || !accept_entry(call, index, sub, row)) return false;
    row->old = sub->old;
    row->said = sub->said;
    return true;
}

static bool ensure_enter_room(costs_fill_call *call) {
    core_arena_t *arena = call->work.input->reader->arena;
    if (call->state->enter != NULL) return true;
    call->state->enter = core_arena_alloc(arena, sizeof *call->state->enter, _Alignof(costs_enter_room));
    if (call->state->enter != NULL) return true;
    costs_ask_refuse(&call->work, "this cannot be worked out now. Nothing changed.");
    return false;
}

bool costs_fill_settle_rows(costs_fill_call *call) {
    if (!ensure_enter_room(call)) return false;
    for (uint32_t index = 0; index < call->count; index++) {
        if (!settle_one(call, index)) return false;
    }
    return costs_fill_check_unused_vat(call);
}
