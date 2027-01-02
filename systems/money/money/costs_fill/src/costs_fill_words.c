#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_fill/src/costs_fill_part.h"

enum { COSTS_FILL_FOOTER_ROOM = 160, COSTS_FILL_LINE_BYTES = 256, COSTS_FILL_MONTH_TEXT = 7 };

static bool same_group(const costs_fill_row *left, const costs_fill_row *right) {
    if (left->line != right->line || left->how == MONEY_COSTS_PER_MONTH || right->how == MONEY_COSTS_PER_MONTH) return false;
    if (left->said.amount_cents != right->said.amount_cents || left->said.vat != right->said.vat) return false;
    if (left->said.paid != right->said.paid || left->said.has_number != right->said.has_number) return false;
    if (left->said.number != right->said.number || left->unchanged != right->unchanged) return false;
    return left->rate_nearest == right->rate_nearest && left->nearest_day == right->nearest_day;
}

static const char *unit_words(uint8_t how, uint32_t quarters) {
    bool one = quarters == MONEY_COSTS_QUARTERS;
    if (how == MONEY_COSTS_PER_HOUR) return one ? " hour" : " hours";
    if (how == MONEY_COSTS_PER_NIGHT) return one ? " night" : " nights";
    return one ? " person" : " people";
}

static void put_month(core_buf_t *text, int32_t first) {
    char date[16];
    core_buf_t tmp;
    CORE_BUF_START(&tmp, date);
    costs_words_day(&tmp, first);
    if (core_buf_len(&tmp) >= COSTS_FILL_MONTH_TEXT) core_buf_put(text, date, COSTS_FILL_MONTH_TEXT);
}

static void put_together(core_buf_t *text, const costs_fill_row *row, uint32_t count) {
    int64_t together = 0;
    costs_enter_amount(text, row->said.amount_cents);
    costs_words_text(text, " EUR each, ");
    if (__builtin_mul_overflow(row->said.amount_cents, (int64_t)count, &together)) {
        costs_words_text(text, "above limit");
    } else {
        costs_enter_amount(text, together);
        costs_words_text(text, " EUR together");
    }
}

static void put_group_tail(core_buf_t *text, const costs_fill_row *row) {
    costs_words_text(text, ", VAT ");
    costs_words_percent(text, row->said.vat);
    costs_words_paid(text, row->said.paid);
    if (row->rate_nearest) {
        costs_words_text(text, " (nearest rate from ");
        costs_words_day(text, row->nearest_day);
        costs_words_text(text, ")");
    }
    if (row->unchanged) costs_words_text(text, " (unchanged)");
    costs_words_text(text, ".");
}

static void put_group_body(core_buf_t *text, const costs_fill_call *call, const costs_fill_row *row, uint32_t count) {
    if (row->how == MONEY_COSTS_PER_MONTH) {
        costs_words_text(text, " for ");
        put_month(text, call->first);
        costs_words_text(text, ": ");
        costs_enter_amount(text, row->said.amount_cents);
        costs_words_text(text, " EUR");
        return;
    }
    costs_words_text(text, " on ");
    costs_words_number(text, count);
    costs_words_text(text, count == 1u ? " night: " : " nights: ");
    if (row->said.has_number != 0u) {
        costs_words_quarters(text, row->said.number);
        costs_words_text(text, unit_words(row->how, row->said.number));
        costs_words_text(text, ", ");
    }
    put_together(text, row, count);
}

static bool put_group(costs_fill_call *call, const costs_fill_row *row, uint32_t count) {
    char piece[COSTS_FILL_LINE_BYTES];
    core_buf_t line;
    core_buf_t *text = call->work.text;
    CORE_BUF_START(&line, piece);
    costs_words_text(&line, "\n");
    core_buf_put_str(&line, costs_words_name(call->work.input->book, row->line));
    put_group_body(&line, call, row, count);
    put_group_tail(&line, row);
    if (core_buf_overflow(&line) || core_buf_len(text) + core_buf_len(&line) + COSTS_FILL_FOOTER_ROOM > text->cap) {
        return false;
    }
    core_buf_put_str(text, core_buf_str(&line));
    return true;
}

static uint32_t count_group(costs_fill_call *call, uint32_t start) {
    uint32_t count = 1u;
    call->state->rows[start].grouped = true;
    for (uint32_t next = start + 1u; next < call->count; next++) {
        if (call->state->rows[next].grouped || !same_group(&call->state->rows[start], &call->state->rows[next])) continue;
        call->state->rows[next].grouped = true;
        count++;
    }
    return count;
}

void costs_fill_describe(costs_fill_call *call) {
    core_buf_t *text = call->work.text;
    uint32_t shown = 0u;
    core_buf_truncate(text, 0);
    costs_words_text(text, "Costs for ");
    put_month(text, call->first);
    costs_words_text(text, ".");
    for (uint32_t index = 0; index < call->count; index++) {
        uint32_t count;
        if (call->state->rows[index].grouped) continue;
        count = count_group(call, index);
        if (!put_group(call, &call->state->rows[index], count)) {
            costs_words_text(text, "\nMore rows left out of summary: ");
            costs_words_number(text, call->count - shown);
            costs_words_text(text, ".");
            return;
        }
        shown += count;
    }
}

static int64_t seen_of(const costs_book *book) {
    return (int64_t)book->last_fact + costs_entry_last(book);
}

static uint32_t copy_changed(const costs_fill_call *call, uint32_t *first) {
    uint32_t written = 0u;
    *first = 0u;
    for (uint32_t index = 0; index < call->count; index++) {
        const costs_fill_row *row = &call->state->rows[index];
        if (row->unchanged) continue;
        if (written == 0u) *first = row->said.fact;
        call->work.plan->entries[written++] = row->said;
    }
    return written;
}

static void write_entries(costs_fill_call *call) {
    uint32_t first = 0u;
    uint32_t written = copy_changed(call, &first);
    call->work.plan->outcome = MONEY_OUTCOME_CHANGED;
    call->work.plan->kind = MONEY_COSTS_ENTRY_SET;
    call->work.plan->count = written;
    call->work.plan->tail = call->reason;
    costs_words_text(call->work.text, written == 1u ? "\nDone: entry " : "\nDone: entries ");
    costs_words_number(call->work.text, first);
    if (written > 1u) {
        costs_words_text(call->work.text, " to ");
        costs_words_number(call->work.text, first + written - 1u);
    }
    costs_words_text(call->work.text, ".");
}

void costs_fill_settle(costs_fill_call *call) {
    int64_t current = seen_of(call->work.input->book);
    if (!call->work.confirmed) {
        call->work.plan->outcome = MONEY_OUTCOME_READ;
        call->work.plan->look.stands = true;
        call->work.plan->look.seen = current;
        call->work.plan->look.said_bytes = core_buf_len(call->work.text);
        costs_words_text(call->work.text, "\nNothing is changed yet. To do it, call again with confirm true and seen ");
        costs_words_number(call->work.text, (uint64_t)current);
        costs_words_text(call->work.text, ".");
    } else if (!call->work.has_seen) {
        costs_ask_refuse(&call->work, "confirm needs seen, the number the look before gave. Nothing changed.");
    } else if (call->work.seen != current) {
        costs_ask_refuse(&call->work, "not the newest state. Something was stored in the costs meanwhile. "
                                      "Look again without confirm. Nothing changed.");
    } else {
        write_entries(call);
    }
}
