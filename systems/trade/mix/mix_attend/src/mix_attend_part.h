#ifndef SYSTEMS_TRADE_MIX_MIX_ATTEND_SRC_MIX_ATTEND_PART_H
#define SYSTEMS_TRADE_MIX_MIX_ATTEND_SRC_MIX_ATTEND_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/mix/mix_attend/mix_attend.h"

enum {
    MIX_ATTEND_SHAPE_LINE = 1,
    MIX_ATTEND_KEY_DAY = 1,
    MIX_ATTEND_KEY_COUNT = 2,
    MIX_ATTEND_KEY_CENTS = 3,
    MIX_ATTEND_KEY_NAME = 4,
    MIX_ATTEND_MILLI_PER_UNIT = 1000
};

typedef struct mix_attend_query {
    int32_t first;
    int32_t last;
    uint64_t hour;
    uint8_t hour_given;
    uint8_t set_free;
    uint8_t reserved[6];
} mix_attend_query;

typedef struct mix_attend_run {
    const call_request *call;
    const mix_sales_book *book;
    const mix_attend_book *entries;
    const mix_scheme_book *schemes;
    const mix_free_book *free_book;
    mix_attend_scratch *scratch;
    args_reader *reader;
    int64_t now_us;
    mix_attend_query query;
    mix_entries_set wanted;
} mix_attend_run;

__attribute__((warn_unused_result)) bool mix_attend_parse_night(mix_attend_run *run);
__attribute__((warn_unused_result)) bool mix_attend_parse_range(mix_attend_run *run);
__attribute__((warn_unused_result)) bool mix_attend_parse_products(mix_attend_run *run);
__attribute__((warn_unused_result)) bool mix_attend_parse_free(mix_attend_run *run);

void mix_attend_scan(mix_attend_run *run);
void mix_attend_mark(mix_attend_run *run);
void mix_attend_count_entry(mix_attend_sums *sums, uint8_t reg, const mix_sales_line *line, mix_scheme_visitors each);
__attribute__((warn_unused_result)) mix_attend_price *mix_attend_price_of(mix_attend_price *prices, uint32_t *count, uint32_t most, const mix_sales_line *line);
__attribute__((warn_unused_result)) mix_scheme_visitors mix_attend_visitors(const mix_sales_book *book, const mix_scheme_entry *entry,
                                                                            const mix_sales_line *line);
__attribute__((warn_unused_result)) bool mix_attend_well_formed(const mix_entries_set *event);

void mix_attend_fill_night(rows *builder, const void *subject);
void mix_attend_fill_range(rows *builder, const void *subject);
void mix_attend_fill_set(rows *builder, const void *subject);
void mix_attend_fill_free(rows *builder, const void *subject);
void mix_attend_set_free(mix_attend_run *run, ev_out *out);
void mix_attend_reply(const call_request *call, const rows_reply *answer, ev_out *out);
void mix_attend_fail(const call_request *call, core_str_t text, ev_out *out);

void mix_attend_put_rule(rows *builder, const mix_attend_run *run);
void mix_attend_put_category(rows *builder);
void mix_attend_put_scheme(rows *builder, const mix_attend_run *run);
void mix_attend_put_plain_nights(rows *builder, const mix_attend_run *run);
void mix_attend_put_each(rows *builder, const mix_attend_run *run, const mix_attend_price *price);
void mix_attend_put_range(rows *builder, const mix_attend_query *query);
void mix_attend_put_quantity(rows *builder, int64_t quantity_milli);
void mix_attend_put_item(rows *builder, const mix_sales_item *item);
void mix_attend_put_sums(rows *builder, const mix_attend_sums *sums, bool with_receipts);
void mix_attend_put_visitors(rows *builder, const mix_attend_sums *sums);
void mix_attend_put_discount(rows *builder, int64_t cents);
void mix_attend_put_gone(rows *builder, uint32_t receipts);
void mix_attend_put_paid_only(rows *builder, uint32_t receipts);

void mix_attend_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void mix_attend_entries_on_entries_set(mix_attend_book *book, const ev_head *head, const mix_entries_set *event);

__attribute__((warn_unused_result)) const mix_attend_book *mix_attend_read_entries(const ev_view *view);
__attribute__((warn_unused_result)) const mix_sales_book *mix_attend_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const mix_scheme_book *mix_attend_read_schemes(const ev_view *view);
__attribute__((warn_unused_result)) const mix_free_book *mix_attend_read_free(const ev_view *view);
__attribute__((warn_unused_result)) bool mix_attend_emit_entries_set(ev_out *out, const mix_entries_set *event);
__attribute__((warn_unused_result)) unsigned char *mix_attend_emit_free_set(ev_out *out, const mix_free_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *mix_attend_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

#endif
