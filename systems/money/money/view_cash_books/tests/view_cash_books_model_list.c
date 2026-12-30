#include <stdio.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_cash_books/tests/view_cash_books_model.h"

enum { ENTRY_SLOTS = 6144, LINE_BYTES = 4096 };

model_picked model_chosen;
static char expected[MODEL_TEXT_BYTES];
static char want[LINE_BYTES];

static bool passes(const money_ledger_shared_record *record, const money_answered_cash_books *answered) {
    if (answered->kind != 0 && record->kind != answered->kind) return false;
    if (answered->category != 0 && record->category != answered->category) return false;
    return answered->direction == 0 || record->direction == answered->direction;
}

void model_pick(const model_state *state, const money_answered_cash_books *answered, bool lists_entries) {
    bool narrowed = answered->kind != 0 || answered->category != 0 || answered->direction != 0;
    model_chosen.matched = 0;
    for (uint32_t slot = 0; slot < model_lines(state->ledger); slot++) {
        uint16_t line = state->ledger->order[slot];
        int32_t night = model_line_night(state->ledger, line);
        bool wanted;
        if (night < answered->first_night || night > answered->last_night) continue;
        if (line >= ENTRY_SLOTS) wanted = lists_entries ? !narrowed : true;
        else wanted = lists_entries ? passes(&state->ledger->entries[line], answered) : false;
        if (wanted) {
            model_chosen.slots[model_chosen.matched] = slot;
            model_chosen.matched++;
        }
    }
}

static size_t put_filter(size_t used, const char **separator, const char *label, const char *value) {
    used = model_put_str(expected, model_put_str(expected, used, *separator), label);
    *separator = ", ";
    return model_put_str(expected, used, value);
}

static size_t put_filters(size_t used, const money_answered_cash_books *answered) {
    static const char *const kinds[] = {"", "income", "expense", "refund", "transfer", "correction", "opening"};
    static const char *const categories[] = {"", "operations", "supplies", "materials", "delivery_handling", "supplier_delivery",
                                             "transport_waste", "staff_advance", "owner_transfer", "pass_through",
                                             "count_reconciliation"};
    const char *separator = ", entries only (";
    if (answered->kind != 0) used = put_filter(used, &separator, "kind ", kinds[answered->kind]);
    if (answered->category != 0) used = put_filter(used, &separator, "category ", categories[answered->category]);
    if (answered->direction != 0) used = put_filter(used, &separator, "direction ", answered->direction == 1 ? "in" : "out");
    return strcmp(separator, ", ") == 0 ? model_put_str(expected, used, ")") : used;
}

static size_t put_range(size_t used, const money_answered_cash_books *answered) {
    used = model_put_str(expected, used, " in the cash ledger from ");
    used = view_cash_books_model_date(expected, used, answered->first_night);
    used = model_put_str(expected, used, " to ");
    used = view_cash_books_model_date(expected, used, answered->last_night);
    return put_filters(used, answered);
}

static void check_empty(const model_state *state, const money_answered_cash_books *answered, core_str_t text) {
    size_t used = model_put_str(expected, 0, "No lines");
    used = put_range(used, answered);
    used = model_put_str(expected, used, ". Book balance after ");
    used = view_cash_books_model_date(expected, used, answered->last_night);
    used = model_put_str(expected, used, ": ");
    used = model_cents(expected, used, model_balance_after(state->ledger, answered->last_night));
    used = model_put_str(expected, used, " EUR.\n");
    view_cash_books_model_require(text.len == used && memcmp(text.ptr, expected, used) == 0);
}

static size_t check_header(const model_state *state, const money_answered_cash_books *answered, core_str_t text) {
    size_t used = model_put_str(expected, model_put_u64(expected, 0, model_chosen.matched), model_chosen.matched == 1u ? " line" : " lines");
    used = put_range(used, answered);
    used = model_put_str(expected, used, ". Amounts in EUR. Book balance before ");
    used = view_cash_books_model_date(expected, used, answered->first_night);
    used = model_put_str(expected, used, ": ");
    used = model_cents(expected, used, model_balance_after(state->ledger, (int64_t)answered->first_night - 1));
    used = model_put_str(expected, used, ".\n");
    view_cash_books_model_require(text.len >= used && memcmp(text.ptr, expected, used) == 0);
    return used;
}

static bool take(const char **cursor, const char *end, const char *literal) {
    size_t length = strlen(literal);
    if ((size_t)(end - *cursor) < length || memcmp(*cursor, literal, length) != 0) return false;
    *cursor += length;
    return true;
}

static bool take_text(const char **cursor, const char *end, const char *wanted) {
    return take(cursor, end, wanted);
}

static void check_entry_line(const model_state *state, uint32_t slot, const char *line, const char *end) {
    const money_ledger_shared_record *record = &state->ledger->entries[state->ledger->order[slot]];
    size_t used = view_cash_books_model_date(want, 0, record->night);
    const char *cursor = line;
    const char *found;
    used = model_put_u64(want, model_put_str(want, used, " entry "), (uint64_t)state->ledger->order[slot] + 1u);
    used = model_put_str(want, used, (record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0 ? ": VOIDED, was " : ": ");
    used = model_put_str(want, used, record->direction == LEDGER_SHARED_OUT ? "out " : "in ");
    used = model_cents(want, used, record->amount_cents);
    want[used] = 0;
    view_cash_books_model_require(take_text(&cursor, end, want));
    found = strstr(line, " | balance ");
    view_cash_books_model_require(found != NULL && found < end);
    used = model_put_str(want, 0, " | balance ");
    used = model_cents(want, used, model_balance_before(state->ledger, slot + 1u));
    want[used] = 0;
    view_cash_books_model_require(take_text(&found, end, want));
}

static void check_count_line(const model_state *state, uint32_t slot, const char *line, const char *end) {
    uint32_t count = (uint32_t)state->ledger->order[slot] - ENTRY_SLOTS;
    size_t used = view_cash_books_model_date(want, 0, state->ledger->counts[count].night);
    const char *cursor = line;
    int64_t book = model_balance_before(state->ledger, slot);
    int64_t difference = (int64_t)state->ledger->counts[count].counted_cents - book;
    used = model_put_str(want, model_put_u64(want, model_put_str(want, used, " count "), count + 1u), ": counted ");
    used = model_cents(want, used, state->ledger->counts[count].counted_cents);
    want[used] = 0;
    view_cash_books_model_require(take_text(&cursor, end, want));
    view_cash_books_model_require(strstr(line, " | book ") != NULL);
    used = model_put_str(want, 0, " | book ");
    used = model_cents(want, used, book);
    used = model_put_str(want, used, difference < 0 ? " | difference " : " | difference +");
    used = model_cents(want, used, difference);
    used = model_put_str(want, used, " (");
    want[used] = 0;
    view_cash_books_model_require(strstr(line, want) != NULL);
}

static uint32_t check_lines(const model_state *state, const money_answered_cash_books *answered, core_str_t text, size_t start) {
    const char *cursor = text.ptr + start;
    const char *end = text.ptr + text.len;
    uint32_t shown = 0;
    while (end - cursor > 8 && core_ascii_digit((unsigned char)cursor[0]) && cursor[4] == '-' && cursor[7] == '-') {
        const char *stop = memchr(cursor, '\n', (size_t)(end - cursor));
        uint32_t slot;
        view_cash_books_model_require(stop != NULL && answered->offset + (uint64_t)shown < model_chosen.matched);
        slot = model_chosen.slots[answered->offset + shown];
        if (state->ledger->order[slot] < ENTRY_SLOTS) check_entry_line(state, slot, cursor, stop);
        else check_count_line(state, slot, cursor, stop);
        shown++;
        cursor = stop + 1;
    }
    return shown;
}

static void check_tail(const model_state *state, const money_answered_cash_books *answered, core_str_t text, size_t head_bytes) {
    uint32_t shown = check_lines(state, answered, text, head_bytes);
    uint64_t next = (uint64_t)answered->offset + shown;
    const char *rest = text.ptr + text.len;
    size_t used = model_put_str(expected, 0, "Book balance after ");
    used = view_cash_books_model_date(expected, used, answered->last_night);
    used = model_put_str(expected, used, ": ");
    used = model_cents(expected, used, model_balance_after(state->ledger, answered->last_night));
    used = model_put_str(expected, used, ".\n");
    view_cash_books_model_require(text.len >= used && memcmp(rest - used, expected, used) == 0);
    if (next < model_chosen.matched) {
        uint64_t left = model_chosen.matched - next;
        size_t cut = model_put_u64(expected, 0, left);
        cut = model_put_str(expected, cut, left == 1u ? " more line not shown; call again with offset " : " more lines not shown; call again with offset ");
        cut = model_put_str(expected, model_put_u64(expected, cut, next), " to see them.\n");
        view_cash_books_model_require(text.len >= used + cut && memcmp(rest - used - cut, expected, cut) == 0);
    } else {
        view_cash_books_model_require(answered->offset >= model_chosen.matched || shown == model_chosen.matched - answered->offset);
    }
}

void model_check_list(const model_state *state, const money_answered_cash_books *answered, core_str_t text) {
    size_t head;
    model_pick(state, answered, true);
    if (model_chosen.matched == 0) {
        check_empty(state, answered, text);
        return;
    }
    head = check_header(state, answered, text);
    check_tail(state, answered, text, head);
}
