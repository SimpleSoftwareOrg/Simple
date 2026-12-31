#include "systems/trade/mix/mix_sales/src/mix_sales_part.h"

#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/trade/shared/trade_text/trade_text.h"

static uint8_t row_flags(const mix_put_receipt_lines *event) {
    uint8_t flags = MIX_ROW_LINES;
    if ((event->flags & MIX_FLAG_MORE) != 0) flags |= MIX_ROW_MORE;
    if ((event->flags & MIX_FLAG_TOTAL_KNOWN) != 0) flags |= MIX_ROW_TOTAL;
    return flags;
}

static int32_t turned(int32_t value) {
    return value == INT32_MIN ? INT32_MAX : -value;
}

static mix_receipt_line line_of(const mix_put_receipt_lines *event, ev_bytes tail, uint32_t index) {
    mix_receipt_line line;
    memcpy(&line, tail.bytes + index * sizeof line, sizeof line);
    if (event->kind == MIX_KIND_REFUND && line.unit_cents < 0 && line.quantity_milli > 0) {
        line.unit_cents = turned(line.unit_cents);
        line.quantity_milli = turned(line.quantity_milli);
    }
    return line;
}

static bool gives(const mix_put_receipt_lines *event, ev_bytes tail) {
    int64_t cents = 0;
    int64_t quantity = 0;
    for (uint32_t index = 0; index < event->line_count; index++) {
        mix_receipt_line line = line_of(event, tail, index);
        if (line.line_status != MIX_STATUS_NORMAL) continue;
        cents += line.line_cents;
        quantity += line.quantity_milli;
    }
    return cents > 0 || (cents == 0 && quantity > 0);
}

static mix_receipt_line as_given_back(mix_receipt_line line, uint8_t kind, bool turn) {
    if (turn) line.quantity_milli = turned(line.quantity_milli);
    if (turn) line.line_cents = turned(line.line_cents);
    if (kind == MIX_KIND_REFUND && line.line_cents == 0 && line.quantity_milli > 0) {
        line.quantity_milli = turned(line.quantity_milli);
    }
    return line;
}

static void head_into(mix_sales_row *row, const mix_put_receipt_lines *event, uint32_t first) {
    row->night = event->night;
    row->complete_utc = event->complete_utc;
    bool above = event->kind == MIX_KIND_REFUND && event->total_cents > 0;
    row->total_cents = above ? turned(event->total_cents) : event->total_cents;
    row->reg = event->cash_register;
    row->status = event->status;
    row->kind = event->kind;
    row->hour = mix_sales_hour(event->complete_utc);
    row->line_first = first;
    row->line_count = event->line_count;
    row->flags &= MIX_ROW_MONEY;
    row->flags |= row_flags(event);
}

static void take_back(mix_sales_book *book, const mix_sales_row *row) {
    if ((row->flags & MIX_ROW_LINES) == 0 || mix_sales_night_of(book, row->night) == NULL) return;
    mix_sales_night_count(book, row->night, -1);
    if (row->line_count > 0 && mix_sales_line_at(book, row->line_first) == NULL) {
        if (book->unsubtracted < UINT32_MAX) book->unsubtracted++;
        return;
    }
    for (uint32_t index = 0; index < row->line_count; index++) {
        mix_sales_night_add(book, row, mix_sales_line_at(book, row->line_first + index), -1);
    }
}

static void put_line(mix_sales_book *book, const mix_sales_row *row, const mix_receipt_line *line) {
    mix_sales_line *into = &book->lines[book->lines_written % MIX_SALES_LINES];
    char inventory[MIX_INVENTORY_BYTES];
    trade_text_keep(inventory, line->inventory, sizeof inventory);
    memset(into, 0, sizeof *into);
    into->item = mix_sales_item_of(book, inventory);
    into->quantity_milli = line->quantity_milli;
    into->unit_cents = line->unit_cents;
    into->line_cents = line->line_cents;
    into->hour = row->hour;
    into->flags = line->line_flags & MIX_LINE_FLAGS_ALL;
    if (line->line_status != MIX_STATUS_NORMAL) into->flags |= MIX_KEPT_VOID;
    into->category = mix_sales_category_slot(book, into->item);
    book->lines_written++;
    mix_sales_night_add(book, row, into, 1);
}

static bool part_fits(const mix_put_receipt_lines *event, ev_bytes tail) {
    return event->line_count <= MIX_LINES_MAX && tail.len >= event->line_count * sizeof(mix_receipt_line);
}

static void put_lines(mix_sales_book *book, const mix_sales_row *row, const mix_put_receipt_lines *event, ev_bytes tail) {
    bool turn = (row->flags & MIX_ROW_TURNED) != 0;
    for (uint32_t index = 0; index < event->line_count; index++) {
        mix_receipt_line line = as_given_back(line_of(event, tail, index), row->kind, turn);
        put_line(book, row, &line);
    }
}

static bool put_first(mix_sales_book *book, const mix_put_receipt_lines *event, ev_bytes tail) {
    mix_sales_row *row = part_fits(event, tail) ? mix_sales_take_row(book, event->receipt) : NULL;
    if (row == NULL) return false;
    take_back(book, row);
    head_into(row, event, book->lines_written);
    if (row->kind == MIX_KIND_REFUND && gives(event, tail)) row->flags |= MIX_ROW_TURNED;
    mix_sales_night_count(book, row->night, 1);
    put_lines(book, row, event, tail);
    return true;
}

static bool follows(const mix_sales_book *book, const mix_sales_row *row, const mix_put_receipt_lines *event) {
    if (row->night != event->night || row->complete_utc != event->complete_utc) return false;
    if (row->line_count != event->part * MIX_LINES_MAX || row->line_count + event->line_count > UINT8_MAX) return false;
    return row->line_first + row->line_count == book->lines_written;
}

static bool put_next(mix_sales_book *book, const mix_put_receipt_lines *event, ev_bytes tail) {
    uint32_t found = event->receipt != 0 ? mix_sales_find(book, event->receipt) : 0u;
    mix_sales_row *row = found != 0 ? &book->rows[found - 1u] : NULL;
    if (row == NULL || (row->flags & MIX_ROW_LINES) == 0) return false;
    if (!part_fits(event, tail) || !follows(book, row, event)) {
        row->flags |= MIX_ROW_MORE;
        return false;
    }
    row->line_count = core_at_most_u8((uint32_t)row->line_count + event->line_count, UINT8_MAX);
    put_lines(book, row, event, tail);
    return true;
}

void mix_sales_book_on_lines(mix_sales_book *book, const ev_head *head, const mix_put_receipt_lines *event, ev_bytes tail) {
    bool kept = event->part == 0 ? put_first(book, event, tail) : put_next(book, event, tail);
    (void)head;
    if (!kept && book->parts_dropped < UINT32_MAX) book->parts_dropped++;
}

const mix_sales_line *mix_sales_line_at(const mix_sales_book *book, uint32_t absolute) {
    if (book == NULL || absolute >= book->lines_written || book->lines_written - absolute > MIX_SALES_LINES) return NULL;
    return &book->lines[absolute % MIX_SALES_LINES];
}
