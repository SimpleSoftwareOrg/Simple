#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_ASK_SRC_SUPPLY_ASK_GLUE_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_ASK_SRC_SUPPLY_ASK_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/supply/supply_ask/supply_ask.h"
#include "systems/trade/supply/supply_keep/supply_keep.h"

enum { SUPPLY_ASK_ROW_BYTES = sizeof(supply_price_row), SUPPLY_ASK_PRICES_BYTES = sizeof(supply_prices_set) };

typedef struct supply_ask_run {
    const call_request *call;
    args_reader *reader;
    const supply_book *book;
    supply_ask_scratch *scratch;
    ev_out *out;
} supply_ask_run;

typedef struct supply_ask_rule {
    const char *name;
    const char *missing;
    const char *wrong;
    int64_t low;
    int64_t high;
    uint8_t whole;
    uint8_t decimals;
    uint8_t reserved[6];
} supply_ask_rule;

typedef void (*supply_ask_fill_article)(rows *builder, const supply_article *article);

typedef struct supply_ask_page {
    const supply_supplier *supplier;
    supply_ask_fill_article fill;
    const char *none;
    uint32_t offset;
    bool priced_only;
    uint8_t reserved[3];
} supply_ask_page;

__attribute__((warn_unused_result)) unsigned char *supply_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool supply_ask_emit_supplier_set(ev_out *out, const supply_supplier_set *event);
__attribute__((warn_unused_result)) bool supply_ask_emit_article_set(ev_out *out, const supply_article_set *event);
__attribute__((warn_unused_result)) unsigned char *supply_ask_emit_prices_set(ev_out *out, const supply_prices_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) const supply_book *supply_ask_read_book(const ev_view *view);

void supply_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void supply_ask_suppliers(const supply_ask_run *run);
void supply_ask_set_supplier(const supply_ask_run *run);
void supply_ask_articles(const supply_ask_run *run);
void supply_ask_set_article(const supply_ask_run *run);
void supply_ask_submit_prices(const supply_ask_run *run);
void supply_ask_prices(const supply_ask_run *run);

void supply_ask_reply(const supply_ask_run *run, rows_fill_fn fill, const void *subject, uint8_t is_error);
void supply_ask_fail_text(const supply_ask_run *run, const char *text);
__attribute__((warn_unused_result)) bool supply_ask_refused(const supply_ask_run *run);
__attribute__((warn_unused_result)) bool supply_ask_nobody(const supply_ask_run *run);
void supply_ask_known(const supply_ask_run *run, const char *const *names, uint8_t count);
void supply_ask_fail_id(args_reader *reader, const char *head, uint32_t number, const char *rest);

void supply_ask_eik(args_reader *reader, const args_field *field, char eik[SUPPLY_EIK_BYTES]);
__attribute__((warn_unused_result)) const supply_supplier *supply_ask_supplier(const supply_ask_run *run, char eik[SUPPLY_EIK_BYTES]);
void supply_ask_text(args_reader *reader, const args_field *field, char *into, size_t room);
void supply_ask_scaled(args_reader *reader, const supply_ask_rule *rule, int64_t *value);
__attribute__((warn_unused_result)) uint32_t supply_ask_offset(const supply_ask_run *run);
__attribute__((warn_unused_result)) uint32_t supply_ask_read_rows(const supply_ask_run *run);

__attribute__((warn_unused_result)) size_t supply_ask_bytes(const char *text, size_t room);
void supply_ask_line(rows *builder, const char *literal);
void supply_ask_chars(rows *builder, const char *text, size_t room);
void supply_ask_milli(rows *builder, int64_t milli);
void supply_ask_permille(rows *builder, uint16_t permille);
void supply_ask_day(rows *builder, int32_t day);
void supply_ask_pack(rows *builder, const supply_article *article);
void supply_ask_price(rows *builder, const supply_price *price);
void supply_ask_fill_page(rows *builder, const void *subject);

#endif
