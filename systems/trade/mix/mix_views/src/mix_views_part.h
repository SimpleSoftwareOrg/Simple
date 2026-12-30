#ifndef SYSTEMS_TRADE_MIX_MIX_VIEWS_SRC_MIX_VIEWS_PART_H
#define SYSTEMS_TRADE_MIX_MIX_VIEWS_SRC_MIX_VIEWS_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/args/args.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/mix/mix_views/mix_views.h"

enum { MIX_VIEWS_SHAPE_LINE = 1, MIX_VIEWS_KEY_DAY = 1, MIX_VIEWS_KEY_COUNT = 2, MIX_VIEWS_KEY_CENTS = 3, MIX_VIEWS_KEY_NAME = 4 };

typedef struct mix_views_query {
    int32_t first;
    int32_t last;
    uint64_t offset;
    uint64_t hour;
    uint32_t category;
    uint8_t reg;
    uint8_t hour_given;
    uint8_t reserved[2];
} mix_views_query;

typedef struct mix_views_run {
    const call_request *call;
    const mix_sales_book *book;
    mix_views_scratch *scratch;
    args_reader *reader;
    mix_views_query query;
    uint32_t count;
} mix_views_run;

__attribute__((warn_unused_result)) bool mix_views_parse_receipts(mix_views_run *run);
__attribute__((warn_unused_result)) bool mix_views_parse_range(mix_views_run *run, bool with_category);
__attribute__((warn_unused_result)) bool mix_views_parse_night(mix_views_run *run);

void mix_views_scan(mix_views_run *run);
void mix_views_sort_items(mix_views_run *run);
void mix_views_pick_receipts(mix_views_run *run);
__attribute__((warn_unused_result)) bool mix_views_counted(const mix_sales_row *row, int32_t first, int32_t last);

void mix_views_fill_receipts(rows *builder, const void *subject);
void mix_views_fill_products(rows *builder, const void *subject);
void mix_views_fill_categories(rows *builder, const void *subject);
void mix_views_fill_hours(rows *builder, const void *subject);

__attribute__((warn_unused_result)) size_t mix_views_length(const char *text, size_t capacity);
void mix_views_put_range(rows *builder, const mix_views_query *query);
void mix_views_put_quantity(rows *builder, int64_t quantity_milli);
void mix_views_put_share(rows *builder, int64_t part, int64_t whole);
void mix_views_put_item(rows *builder, const mix_sales_book *book, uint32_t item);
void mix_views_put_group(rows *builder, const mix_sales_book *book, uint32_t group);
void mix_views_put_sum(rows *builder, const mix_sales_book *book, uint32_t group, const mix_views_sum *sum);
void mix_views_put_gone(rows *builder, uint32_t receipts);
void mix_views_put_more(rows *builder, uint32_t receipts);
void mix_views_put_paid_only(rows *builder, uint32_t receipts);

void mix_views_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
__attribute__((warn_unused_result)) const mix_sales_book *mix_views_read_book(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *mix_views_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

#endif
