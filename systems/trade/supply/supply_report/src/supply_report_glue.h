#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_REPORT_SRC_SUPPLY_REPORT_GLUE_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_REPORT_SRC_SUPPLY_REPORT_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/supply/supply_report/supply_report.h"
#include "systems/trade/supply/supply_report/supply_report_goods.h"
#include "systems/trade/supply/supply_keep/supply_keep.h"
#include "systems/trade/supply/supply_nights/supply_nights.h"
#include "systems/trade/supply/supply_staff/supply_staff.h"

enum { SUPPLY_GOODS_NO_UNIT = 0 };

enum {
    SUPPLY_GOODS_PRICED = 1,
    SUPPLY_GOODS_NO_ARTICLE = 2,
    SUPPLY_GOODS_NO_PRICE = 4,
    SUPPLY_GOODS_TOO_LARGE = 8,
    SUPPLY_GOODS_PRICE_LEFT = 16
};

typedef struct supply_goods_cost {
    int64_t net_cents;
    int64_t gross_cents;
    uint8_t flags;
    uint8_t supplier;
    uint16_t article;
    uint8_t reserved[4];
} supply_goods_cost;

typedef struct supply_report_books {
    const supply_book *supply;
    const supply_staff_book *staff;
    const supply_nights_book *nights;
} supply_report_books;

typedef struct supply_report_run {
    const call_request *call;
    args_reader *reader;
    const supply_report_books *books;
    supply_report_scratch *scratch;
    ev_out *out;
} supply_report_run;

typedef struct supply_report_span {
    int32_t from;
    int32_t until;
    bool one;
    uint8_t reserved[3];
} supply_report_span;

typedef struct supply_report_shown {
    const supply_report_run *run;
    const supply_report_span *span;
    const supply_supplier *supplier;
} supply_report_shown;

__attribute__((warn_unused_result)) unsigned char *supply_report_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) const supply_book *supply_report_read_supply(const ev_view *view);
__attribute__((warn_unused_result)) const supply_staff_book *supply_report_read_staff(const ev_view *view);
__attribute__((warn_unused_result)) const supply_nights_book *supply_report_read_nights(const ev_view *view);

void supply_report_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void supply_report_restock(const supply_report_run *run);
void supply_report_contribution(const supply_report_run *run);
void supply_report_order(const supply_report_run *run);

void supply_report_reply(const supply_report_run *run, rows_fill_fn fill, const void *subject, uint8_t is_error);
void supply_report_fail_text(const supply_report_run *run, const char *text);
void supply_report_say_failure(const supply_report_run *run);
__attribute__((warn_unused_result)) bool supply_report_refused(const supply_report_run *run);
__attribute__((warn_unused_result)) bool supply_report_span_read(const supply_report_run *run, supply_report_span *span, bool dated);
__attribute__((warn_unused_result)) const supply_supplier *supply_report_supplier_read(const supply_report_run *run);

__attribute__((warn_unused_result)) bool supply_goods_add(int64_t *sum, int64_t value);
__attribute__((warn_unused_result)) bool supply_goods_mul_div(int64_t value, int64_t times, int64_t over, int64_t *result);
__attribute__((warn_unused_result)) supply_goods_cost supply_goods_price(const supply_book *book, const recipes_drained_stock *line, int32_t night);
__attribute__((warn_unused_result)) bool supply_goods_older(const supply_nights_book *book, int32_t night);
__attribute__((warn_unused_result)) bool supply_goods_incomplete(const supply_night *kept);
__attribute__((warn_unused_result)) bool supply_report_collect(const supply_report_run *run, const supply_report_span *span);
__attribute__((warn_unused_result)) bool supply_report_take_night(const supply_report_run *run, int32_t night, supply_report_night *into);
void supply_report_income(const supply_nights_book *book, supply_report_night *into);

void supply_report_line(rows *builder, const char *literal);
void supply_report_milli(rows *builder, int64_t milli);
void supply_report_unit(rows *builder, uint8_t unit, int64_t milli);
void supply_report_day(rows *builder, int32_t day);
void supply_report_chars(rows *builder, const char *text, size_t room);
__attribute__((warn_unused_result)) bool supply_report_stock_name(rows *builder, const supply_book *book, uint32_t stock);
void supply_report_span_head(rows *builder, const supply_report_span *span, uint32_t found, const char *head);
void supply_report_span_text(rows *builder, const supply_report_span *span, uint32_t found);
void supply_report_money(rows *builder, int64_t cents);
void supply_report_notes(rows *builder, const supply_report_scratch *scratch);

#endif
