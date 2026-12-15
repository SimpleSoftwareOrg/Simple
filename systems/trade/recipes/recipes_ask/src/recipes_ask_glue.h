#ifndef SYSTEMS_TRADE_RECIPES_RECIPES_ASK_SRC_RECIPES_ASK_GLUE_H
#define SYSTEMS_TRADE_RECIPES_RECIPES_ASK_SRC_RECIPES_ASK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/recipes/recipes_ask/recipes_ask.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"
#include "systems/trade/recipes/recipes_sold/recipes_sold.h"

enum { RECIPES_ASK_SET_BYTES = sizeof(recipes_recipe_set), RECIPES_ASK_PART_BYTES = sizeof(recipes_part) };

typedef struct recipes_ask_run {
    const call_request *call;
    args_reader *reader;
    const recipes_book *book;
    const recipes_sold_book *sold;
    recipes_ask_scratch *scratch;
    ev_out *out;
} recipes_ask_run;

typedef struct recipes_ask_nights {
    int32_t from;
    int32_t until;
    uint32_t found;
    bool one;
    bool own;
    uint8_t reserved[2];
} recipes_ask_nights;

typedef struct recipes_ask_shown {
    const recipes_book *book;
    const trade_drain_recipe *recipe;
    uint32_t product;
    bool stock_item;
    uint8_t reserved[3];
    const char *head;
} recipes_ask_shown;

unsigned char *recipes_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
unsigned char *recipes_ask_emit_recipe_set(ev_out *out, const recipes_recipe_set *event, uint32_t tail_bytes);
bool recipes_ask_emit_recipe_dropped(ev_out *out, const recipes_recipe_dropped *event);
bool recipes_ask_emit_size_set(ev_out *out, const recipes_size_set *event);
const recipes_book *recipes_ask_read_book(const ev_view *view);
const recipes_sold_book *recipes_ask_read_sold(const ev_view *view);

void recipes_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void recipes_ask_list(const recipes_ask_run *run);
void recipes_ask_get(const recipes_ask_run *run);
void recipes_ask_set(const recipes_ask_run *run);
void recipes_ask_remove(const recipes_ask_run *run);
void recipes_ask_set_size(const recipes_ask_run *run);
void recipes_ask_missing(const recipes_ask_run *run);
void recipes_ask_drain(const recipes_ask_run *run);

bool recipes_ask_read_nights(const recipes_ask_run *run, recipes_ask_nights *nights);
bool recipes_ask_drained(const recipes_ask_run *run, recipes_ask_nights *nights);
void recipes_ask_nights_head(rows *builder, const recipes_ask_nights *nights, const char *head);
void recipes_ask_fail_text(const recipes_ask_run *run, const char *text);

void recipes_ask_reply(const recipes_ask_run *run, rows_fill_fn fill, const void *subject, uint8_t is_error);
bool recipes_ask_refused(const recipes_ask_run *run);
bool recipes_ask_nobody(const recipes_ask_run *run);
void recipes_ask_known(const recipes_ask_run *run, const char *const *names, uint8_t count);
void recipes_ask_fail_id(args_reader *reader, const char *head, uint32_t number, const char *rest);

args_rc recipes_ask_product(args_reader *reader, const args_field *field, uint32_t *value);
args_rc recipes_ask_milli(args_reader *reader, const args_field *field, int32_t *value);
args_rc recipes_ask_unit(args_reader *reader, const args_field *field, uint8_t *value);
const recipes_item *recipes_ask_stock(args_reader *reader, const recipes_book *book, uint32_t stock, const char *name);

size_t recipes_ask_name_bytes(const char *name);
void recipes_ask_name(rows *builder, const char *name);
const char *recipes_ask_unit_word(uint8_t unit, int64_t milli);
void recipes_ask_line(rows *builder, const char *literal);
void recipes_ask_amount(rows *builder, int64_t milli);
void recipes_ask_item_head(rows *builder, const recipes_book *book, uint32_t product);
void recipes_ask_size_text(rows *builder, const trade_drain_size *size);
void recipes_ask_stock_name(rows *builder, const recipes_book *book, uint32_t stock);
void recipes_ask_part(rows *builder, const recipes_book *book, const trade_drain_part *part);
void recipes_ask_parts(rows *builder, const recipes_book *book, const trade_drain_recipe *recipe);
void recipes_ask_fill_shown(rows *builder, const void *subject);

#endif
