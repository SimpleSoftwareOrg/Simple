#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argnum/argnum.h"
#include "systems/money/money/costs_enter/src/costs_enter_part.h"

static bool flag(costs_enter_night_call *call, const char *name) {
    args_field field = {.name = name, .wrong = "confirm and estimated are true or false."};
    bool value = false;
    return args_bool(call->work.input->reader, &field, &value) == ARGS_GIVEN && value;
}

static bool start(costs_enter_night_call *call) {
    static const char *const names[] = {"date", "costs", "reason", "confirm", "seen"};
    args_field seen = {.name = "seen", .wrong = "seen: a whole number.", .low = 0,
                       .high = COSTS_ENTER_FACTS_IN_SEEN * (int64_t)MONEY_COSTS_FACT_MAX};
    args_field date = {.name = "date", .missing = "date: required, the night as YYYY-MM-DD.",
                       .wrong = "a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."};
    if (!costs_ask_known(&call->work, names, sizeof names / sizeof names[0])) return false;
    call->work.confirmed = flag(call, "confirm");
    call->work.has_seen = args_i64(call->work.input->reader, &seen, &call->work.seen) == ARGS_GIVEN;
    if (argday_day_2000(call->work.input->reader, &date, &call->night) != ARGS_GIVEN) return false;
    if (args_value(call->work.input->reader, "reason") != NULL) {
        if (!costs_ask_words(&call->work, "reason", MONEY_COSTS_REASON_MAX, &call->reason)) return false;
    }
    return !args_failing(call->work.input->reader);
}

static bool refuse_row(costs_enter_night_call *call, uint32_t line, const char *words) {
    costs_ask_refuse(&call->work, "\"");
    core_buf_put_str(call->work.text, costs_words_name(call->work.input->book, line));
    costs_words_text(call->work.text, "\": ");
    costs_words_text(call->work.text, words);
    costs_words_text(call->work.text, " Nothing changed.");
    return false;
}

static bool repeated_line(const costs_enter_night_call *call, uint32_t line) {
    for (uint32_t index = 0; index < call->count; index++) {
        if (call->state->rows[index].line == line) return true;
    }
    return false;
}

static bool line_allowed(costs_enter_night_call *call, uint32_t line) {
    if (repeated_line(call, line)) return refuse_row(call, line, "is named twice.");
    if (call->work.input->book->line[line - 1].how == MONEY_COSTS_PER_MONTH) {
        return refuse_row(call, line, "is per month; use set_cost with month for it.");
    }
    return true;
}

static bool read_row_amount(costs_enter_call *sub) {
    args_field field = {.name = "amount", .missing = "amount: required.",
                        .wrong = "amount: euro with at most two decimals, up to 10000000.",
                        .low = -MONEY_COSTS_CENTS_MAX, .high = MONEY_COSTS_CENTS_MAX};
    return argnum_amount_12(sub->work.input->reader, &field, &sub->said.amount_cents) == ARGS_GIVEN;
}

static bool read_row_vat(costs_enter_call *sub, bool *has_vat) {
    int64_t vat = 0;
    *has_vat = args_value(sub->work.input->reader, "vat") != NULL;
    if (!*has_vat) return true;
    if (!costs_ask_hundredths(&sub->work, "vat", MONEY_COSTS_VAT_MAX, &vat)) return false;
    sub->said.vat = core_at_most_u16((uint64_t)vat, MONEY_COSTS_VAT_MAX);
    return true;
}

static bool read_row_figures(costs_enter_call *sub, bool *has_vat) {
    args_field estimated = {.name = "estimated", .wrong = "confirm and estimated are true or false."};
    bool about;
    if (!read_row_amount(sub) || !read_row_vat(sub, has_vat) || !costs_enter_read_paid(sub)) return false;
    about = args_bool_or(sub->work.input->reader, &estimated, false);
    sub->said.state = about ? MONEY_COSTS_ENTRY_ESTIMATED : MONEY_COSTS_ENTRY_REAL;
    return !args_failing(sub->work.input->reader);
}

static costs_enter_call *row_call(costs_enter_night_call *call, costs_enter_night_row *row) {
    costs_enter_call *sub = &call->state->scratch_call;
    *sub = (costs_enter_call){.work = call->work, .room = &call->state->room, .old = row->old, .said = row->said,
                              .reason = call->reason, .event_given = row->event_given, .night = call->night,
                              .line = row->line, .how = row->how, .has_amount = true};
    return sub;
}

static bool pick_stored_event(costs_enter_night_call *call, costs_enter_call *sub) {
    costs_enter_found found = costs_enter_search(sub, call->night);
    const char *missing = sub->event_given.len != 0
                              ? "is per person and event and that night has no such event; use set_cost for it."
                              : "is per person and event and that night has no event; use set_cost for it.";
    if (found.count == 1) {
        memcpy(sub->said.event, found.found->said.event, MONEY_COSTS_ID_BYTES);
        return true;
    }
    return refuse_row(call, sub->line,
                      found.count == 0
                          ? missing
                          : "is per person and event and that night has more than one event; use set_cost for it.");
}

static bool pick_event(costs_enter_night_call *call, costs_enter_call *sub) {
    costs_enter_fitting found;
    uint32_t count;
    if (sub->how != MONEY_COSTS_PER_PERSON_EVENT) {
        if (sub->event_given.len != 0)
            return refuse_row(call, sub->line, costs_enter_why_words(COSTS_ENTRY_EVENT_UNWANTED));
        return true;
    }
    found = costs_enter_events_that_fit(sub);
    count = found.n_live != 0 ? found.n_live : found.n_cancelled;
    if (count > 1) {
        return refuse_row(call, sub->line,
                          "is per person and event and that night has more than one event; use set_cost for it.");
    }
    if (count == 0) return pick_stored_event(call, sub);
    memcpy(sub->said.event, found.n_live != 0 ? found.live : found.cancelled, MONEY_COSTS_ID_BYTES);
    return true;
}

static bool resolve_vat(costs_enter_night_call *call, costs_enter_call *sub, bool has_vat) {
    costs_enter_rate_search found;
    if (has_vat) return true;
    if (sub->old != NULL) {
        sub->said.vat = sub->old->said.vat;
        return true;
    }
    found = costs_enter_rate_of_night(sub);
    if (!found.two && !found.two_vat && found.rate.kind == COSTS_RATE_AMOUNT) {
        sub->said.vat = found.rate.vat;
        return true;
    }
    return refuse_row(call, sub->line, "vat is not known for this line; give vat, 0 for none.");
}

static bool has_room(costs_enter_night_call *call) {
    const costs_book *book = call->work.input->book;
    bool numbered = (uint64_t)costs_entry_last(book) + call->write_count + 1u <= MONEY_COSTS_FACT_MAX;
    bool room = book->n_entries < COSTS_ENTRIES_CAP && call->write_count < COSTS_ENTRIES_CAP - book->n_entries;
    if (numbered && room) return true;
    costs_ask_refuse(&call->work, "the book of the costs is full for this. Nothing changed.");
    return false;
}

static bool row_unchanged(const costs_enter_night_call *call, const costs_enter_call *sub) {
    if (sub->old == NULL || !costs_enter_same_figures(&sub->old->said, &sub->said)) return false;
    return core_str_eq(costs_words_stored(sub->old->reason, MONEY_COSTS_REASON_MAX), call->reason);
}

static bool fill_row_entry(costs_enter_night_call *call, costs_enter_night_row *row, costs_enter_call *sub) {
    const costs_book *book = call->work.input->book;
    uint8_t why;
    row->unchanged = row_unchanged(call, sub);
    if (row->unchanged) return true;
    if (!has_room(call)) return false;
    sub->said.fact = costs_entry_last(book) + 1u + call->write_count;
    why = costs_entry_refused(book, &sub->said);
    if (why != COSTS_ENTRY_STANDS) return refuse_row(call, sub->line, costs_enter_why_words(why));
    call->write_count++;
    return true;
}

static void fill_row_sources(costs_enter_night_call *call, costs_enter_night_row *row, costs_enter_call *sub) {
    row->before = costs_enter_source_at(sub, call->night, 0, 0);
    row->after = row->unchanged ? row->before : costs_entry_source(&sub->said);
    if (!row->unchanged) row->after.counted = sub->said.state == MONEY_COSTS_ENTRY_REAL || !costs_enter_gone_on(sub);
    row->old = sub->old;
    row->said = sub->said;
    row->below = costs_below_result(&call->work.input->book->line[row->line - 1]);
}

static bool settle_row(costs_enter_night_call *call, costs_enter_night_row *row) {
    const costs_book *book = call->work.input->book;
    costs_enter_call *sub = row_call(call, row);
    uint32_t holder;
    if (!pick_event(call, sub)) return false;
    holder = costs_enter_holder_there(sub);
    if (holder != 0) {
        sub->old = costs_entry_living(book, sub->line, holder);
        sub->said.replaces = holder;
    }
    if (!resolve_vat(call, sub, row->has_vat) || !fill_row_entry(call, row, sub)) return false;
    fill_row_sources(call, row, sub);
    return true;
}

static bool read_row_event(costs_enter_call *sub) {
    if (args_value(sub->work.input->reader, "event") == NULL) return true;
    return costs_ask_string(&sub->work, "event", &sub->event_given, NULL);
}

static bool read_one_fields(costs_enter_call *sub, bool *has_vat, costs_enter_night_call *call) {
    static const char *const names[] = {"line", "amount", "vat", "paid", "estimated", "event"};
    if (!costs_ask_known(&sub->work, names, sizeof names / sizeof names[0])) return false;
    sub->line = costs_ask_line(&sub->work, "line");
    if (sub->line == 0 || !line_allowed(call, sub->line)) return false;
    return read_row_event(sub) && read_row_figures(sub, has_vat);
}

static void save_row_fields(costs_enter_night_call *call, costs_enter_night_row *row, const costs_enter_call *sub) {
    row->line = sub->line;
    row->how = call->work.input->book->line[sub->line - 1].how;
    row->event_given = sub->event_given;
    row->said = sub->said;
    row->said.line = row->line;
    row->said.day = call->night;
    row->said.person = call->work.input->person;
    row->said.reason_bytes = core_at_most_u16(call->reason.len, MONEY_COSTS_REASON_MAX);
}

static void begin_row(costs_enter_night_call *call, const json_value_t *element) {
    args_reader *inner = &call->state->inner_reader;
    costs_ask_in *own = &call->state->inner_input;
    costs_enter_call *sub = &call->state->scratch_call;
    *inner = *call->work.input->reader;
    inner->root = element;
    *own = *call->work.input;
    own->reader = inner;
    *sub = (costs_enter_call){.work = call->work, .room = &call->state->room, .night = call->night};
    sub->work.input = own;
}

static bool read_one(costs_enter_night_call *call, const json_value_t *element) {
    args_reader *outer = call->work.input->reader;
    args_reader *inner = &call->state->inner_reader;
    costs_enter_night_row *row = &call->state->rows[call->count];
    costs_enter_call *sub = &call->state->scratch_call;
    bool good = false;
    memset(row, 0, sizeof *row);
    begin_row(call, element);
    if (json_type(element) != JSON_OBJECT) args_fail(inner, "costs: each row is {line, amount}.");
    good = !args_failing(inner) && read_one_fields(sub, &row->has_vat, call);
    outer->failed = inner->failed;
    if (!good) return false;
    save_row_fields(call, row, sub);
    return settle_row(call, row);
}

static bool read_rows(costs_enter_night_call *call) {
    const json_value_t *costs = args_value(call->work.input->reader, "costs");
    if (json_type(costs) != JSON_ARRAY || json_len(costs) == 0) {
        args_fail(call->work.input->reader, "costs: a list of 1 to 12 rows of {line, amount}.");
        return false;
    }
    if (json_len(costs) > COSTS_ASK_NIGHT_MAX) {
        args_fail(call->work.input->reader, "costs: at most 12 rows in one call.");
        return false;
    }
    for (size_t index = 0; index < json_len(costs); index++) {
        if (!read_one(call, json_at(costs, index))) return false;
        call->count++;
    }
    return true;
}

void costs_enter_plan_night(const costs_ask_in *input, costs_ask_plan *plan) {
    costs_enter_night_call call = {.work = {.input = input, .plan = plan, .text = input->reader->text}};
    if (!start(&call)) return;
    call.state = core_arena_alloc(input->reader->arena, sizeof *call.state, _Alignof(costs_enter_night_state));
    if (call.state == NULL) {
        costs_ask_refuse(&call.work, "this cannot be worked out now. Nothing changed.");
        return;
    }
    if (!read_rows(&call)) return;
    if (call.write_count == 0) {
        costs_ask_unchanged(&call.work);
        return;
    }
    costs_enter_night_describe(&call);
    costs_enter_night_settle(&call);
}
