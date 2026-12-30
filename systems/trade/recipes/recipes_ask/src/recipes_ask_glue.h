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
    uint32_t full;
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

typedef struct recipes_ask_listing {
    const recipes_book *book;
    uint32_t group;
    uint32_t offset;
    bool missing_only;
    uint8_t reserved[7];
} recipes_ask_listing;

typedef struct recipes_ask_summary_buf {
    core_buf_t buffer;
    char *place;
    size_t fit_len;
    size_t first_len;
    bool stopped;
    uint8_t reserved[7];
} recipes_ask_summary_buf;

enum { RECIPES_ASK_USERS_MAX = 20 };

__attribute__((warn_unused_result)) unsigned char *recipes_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *recipes_ask_emit_recipe_set(ev_out *out, const recipes_recipe_set *event, uint32_t tail_bytes);
void recipes_ask_emit_recipe_dropped(ev_out *out, const recipes_recipe_dropped *event);
void recipes_ask_emit_size_set(ev_out *out, const recipes_size_set *event);
__attribute__((warn_unused_result)) const recipes_book *recipes_ask_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const recipes_sold_book *recipes_ask_read_sold(const ev_view *view);

void recipes_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void recipes_ask_list(const recipes_ask_run *run);
void recipes_ask_get(const recipes_ask_run *run);
void recipes_ask_set(const recipes_ask_run *run);
void recipes_ask_remove(const recipes_ask_run *run);
void recipes_ask_set_size(const recipes_ask_run *run);
void recipes_ask_missing(const recipes_ask_run *run);
void recipes_ask_drain(const recipes_ask_run *run);

__attribute__((warn_unused_result)) bool recipes_ask_read_nights(const recipes_ask_run *run, recipes_ask_nights *nights);
__attribute__((warn_unused_result)) bool recipes_ask_drained(const recipes_ask_run *run, recipes_ask_nights *nights);
void recipes_ask_nights_full(rows *builder, const recipes_ask_nights *nights);
void recipes_ask_nights_head(rows *builder, const recipes_ask_nights *nights, const char *head);
void recipes_ask_fail_text(const recipes_ask_run *run, const char *text);

void recipes_ask_answer(const recipes_ask_run *run, const rows_reply *reply);
void recipes_ask_reply(const recipes_ask_run *run, rows_fill_fn fill, const void *subject, uint8_t is_error);
__attribute__((warn_unused_result)) bool recipes_ask_listed(const recipes_ask_listing *listing, const recipes_item *item);
void recipes_ask_say_failure(const recipes_ask_run *run);
__attribute__((warn_unused_result)) bool recipes_ask_refused(const recipes_ask_run *run);
__attribute__((warn_unused_result)) bool recipes_ask_nobody(const recipes_ask_run *run);
void recipes_ask_known(const recipes_ask_run *run, const char *const *names, uint8_t count);
void recipes_ask_fail_id(args_reader *reader, const char *head, uint32_t number, const char *rest);

void recipes_ask_product(args_reader *reader, const args_field *field, uint32_t *value);
void recipes_ask_milli(args_reader *reader, const args_field *field, int32_t *value);
void recipes_ask_unit(args_reader *reader, const args_field *field, uint8_t *value);
__attribute__((warn_unused_result)) const recipes_item *recipes_ask_stock(args_reader *reader, const recipes_book *book, uint32_t stock, const char *name);

__attribute__((warn_unused_result)) size_t recipes_ask_name_bytes(const char *name);
void recipes_ask_name(rows *builder, const char *name);
__attribute__((warn_unused_result)) const char *recipes_ask_unit_word(uint8_t unit, int64_t milli);
void recipes_ask_line(rows *builder, const char *literal);
void recipes_ask_amount(rows *builder, int64_t milli);
void recipes_ask_item_head(rows *builder, const recipes_book *book, uint32_t product);
void recipes_ask_size_text(rows *builder, const trade_drain_size *size);
__attribute__((warn_unused_result)) core_str_t recipes_ask_article_name(const recipes_link *link);
__attribute__((warn_unused_result)) core_str_t recipes_ask_article_code(const recipes_link *link);
void recipes_ask_stock_name(rows *builder, const recipes_book *book, uint32_t stock);
void recipes_ask_part(rows *builder, const recipes_book *book, const trade_drain_part *part);
void recipes_ask_parts(rows *builder, const recipes_book *book, const trade_drain_recipe *recipe);
void recipes_ask_fill_shown(rows *builder, const void *subject);

void recipes_ask_data_id(rows *builder, uint8_t key, uint32_t number);
void recipes_ask_data_item_name(rows *builder, const recipes_item *item);
void recipes_ask_data_open(rows *builder, const recipes_book *book, uint32_t stock);
void recipes_ask_page_row(rows *builder, const recipes_book *book, uint32_t product, const char *role);
void recipes_ask_page_amount(rows *builder, const recipes_book *book, uint32_t stock, int64_t milli);
void recipes_ask_data_put_amount(core_buf_t *buffer, int64_t milli);
void recipes_ask_data_put_unit(core_buf_t *buffer, uint8_t unit, int64_t milli);
void recipes_ask_data_put_size(core_buf_t *buffer, const trade_drain_size *size);
void recipes_ask_data_put_part_name(core_buf_t *buffer, const recipes_book *book, uint32_t stock);
void recipes_ask_data_put_part(core_buf_t *buffer, const recipes_book *book, const trade_drain_part *part);
__attribute__((warn_unused_result)) size_t recipes_ask_data_utf8_cut(core_str_t text, size_t limit);
void recipes_ask_data_summary_start(recipes_ask_summary_buf *summary, char *place, size_t capacity);
void recipes_ask_data_summary_add(recipes_ask_summary_buf *summary, core_str_t part, bool first);
__attribute__((warn_unused_result)) core_str_t recipes_ask_data_summary_finish(const recipes_ask_summary_buf *summary);
__attribute__((warn_unused_result)) core_str_t recipes_ask_data_summary(const recipes_book *book, const trade_drain_recipe *recipe, char *place,
                                                                        size_t capacity);

void recipes_ask_page_users(rows *builder, const recipes_book *book, uint32_t stock);
void recipes_ask_fill_get_data(rows *builder, const void *subject);
void recipes_ask_fill_list_data(rows *builder, const void *subject);

#endif
