#include "systems/trade/mix/mix_sales/src/mix_sales_part.h"

#include <string.h>

#include "lib/base/core/units.h"
#include "lib/fmt/eutime/eutime.h"

static const uint8_t hours[CORE_HOURS_PER_DAY] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23};

uint8_t mix_sales_hour(int64_t utc) {
    int64_t local = utc + eutime_offset_s(utc, MIX_SALES_UTC_OFFSET_S);
    int64_t second = local % CORE_SECONDS_PER_DAY;
    if (second < 0) second += CORE_SECONDS_PER_DAY;
    return hours[second / CORE_SECONDS_PER_HOUR];
}

static mix_sales_row *fresh_row(mix_sales_book *book, uint32_t receipt) {
    uint32_t place = book->row_next;
    mix_sales_row *row = &book->rows[place];
    if (row->receipt != 0) {
        mix_sales_index_drop(book, row->receipt);
        if (book->evicted < UINT32_MAX) book->evicted++;
    }
    memset(row, 0, sizeof *row);
    row->receipt = receipt;
    mix_sales_index_put(book, receipt, place);
    book->row_next = (place + 1u) % MIX_SALES_ROWS;
    if (book->row_count < MIX_SALES_ROWS) book->row_count++;
    return row;
}

mix_sales_row *mix_sales_take_row(mix_sales_book *book, uint32_t receipt) {
    uint32_t found = mix_sales_find(book, receipt);
    if (receipt == 0) return NULL;
    return found != 0 ? &book->rows[found - 1u] : fresh_row(book, receipt);
}

static bool older_money(const mix_sales_row *row, const ev_head *head) {
    return (row->flags & MIX_ROW_MONEY) != 0 && head->time_us < row->money_us;
}

void mix_sales_book_on_receipt_set(mix_sales_book *book, const ev_head *head, const money_sales_receipt *event) {
    mix_sales_row *row = mix_sales_take_row(book, event->receipt);
    if (row == NULL || older_money(row, head)) return;
    row->money_us = head->time_us;
    row->cash_cents = event->cash_cents;
    row->card_cents = event->card_cents;
    row->other_cents = event->other_cents;
    row->tip_cents = event->tip_cents;
    row->money_status = event->status;
    row->flags |= MIX_ROW_MONEY;
    if ((row->flags & MIX_ROW_LINES) != 0) return;
    row->night = event->night;
    row->complete_utc = event->complete_utc;
    row->reg = event->reg;
    row->kind = event->kind;
    row->hour = mix_sales_hour(event->complete_utc);
}

const mix_sales_row *mix_sales_row_of(const mix_sales_book *book, uint32_t receipt) {
    uint32_t found = book != NULL && receipt != 0 ? mix_sales_find(book, receipt) : 0u;
    return found != 0 ? &book->rows[found - 1u] : NULL;
}

bool mix_sales_only_paid(const mix_sales_row *row) {
    return (row->flags & (MIX_ROW_LINES | MIX_ROW_MONEY)) == MIX_ROW_MONEY && row->money_status == MONEY_RECEIPT_COMPLETE;
}
