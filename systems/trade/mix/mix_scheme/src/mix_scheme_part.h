#ifndef SYSTEMS_TRADE_MIX_MIX_SCHEME_SRC_MIX_SCHEME_PART_H
#define SYSTEMS_TRADE_MIX_MIX_SCHEME_SRC_MIX_SCHEME_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"
#include "systems/trade/mix/mix_scheme/mix_scheme.h"

enum {
    MIX_SCHEME_SHAPE_LINE = 1,
    MIX_SCHEME_KEY_DAY = 1,
    MIX_SCHEME_KEY_COUNT = 2,
    MIX_SCHEME_KEY_CENTS = 3,
    MIX_SCHEME_KEY_NAME = 4,
    MIX_SCHEME_KEY_ID = 5
};

typedef struct mix_scheme_run {
    const call_request *call;
    const mix_scheme_book *book;
    const mix_sales_book *sales;
    mix_scheme_scratch *scratch;
    args_reader *reader;
    int64_t now_us;
} mix_scheme_run;

__attribute__((warn_unused_result)) bool mix_scheme_parse(mix_scheme_run *run);
__attribute__((warn_unused_result)) bool mix_scheme_empty_args(const mix_scheme_run *run);
__attribute__((warn_unused_result)) bool mix_scheme_series_known(const mix_scheme_book *book, const uint8_t series[MIX_SERIES_BYTES]);
__attribute__((warn_unused_result)) bool mix_scheme_has_room(const mix_scheme_book *book, const mix_scheme_set *key);
__attribute__((warn_unused_result)) bool mix_scheme_of_series(const mix_scheme_set *key);
__attribute__((warn_unused_result)) const mix_scheme_event *mix_scheme_latest(const mix_scheme_book *book, const uint8_t series[MIX_SERIES_BYTES],
                                                                              int32_t last);
__attribute__((warn_unused_result)) const mix_scheme_entry *mix_scheme_series_on(const mix_scheme_book *book, const uint8_t series[MIX_SERIES_BYTES],
                                                                                 int32_t night);

void mix_scheme_fill_set(rows *builder, const void *subject);
void mix_scheme_fill_all(rows *builder, const void *subject);

void mix_scheme_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void mix_scheme_book_on_scheme_set(mix_scheme_book *book, const ev_head *head, const mix_scheme_set *event, ev_bytes tail);
void mix_scheme_book_on_event_set(mix_scheme_book *book, const ev_head *head, const calendar_event_set *event);
void mix_scheme_book_on_removed(mix_scheme_book *book, const ev_head *head, const calendar_drop_event *event);
void mix_scheme_book_on_series(mix_scheme_book *book, const ev_head *head, const calendar_put_event_series *event);
void mix_scheme_book_on_named(mix_scheme_book *book, const ev_head *head, const calendar_put_name *event, ev_bytes tail);

__attribute__((warn_unused_result)) const mix_scheme_book *mix_scheme_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const mix_sales_book *mix_scheme_read_sales(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *mix_scheme_emit_scheme_set(ev_out *out, const mix_scheme_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *mix_scheme_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

#endif
