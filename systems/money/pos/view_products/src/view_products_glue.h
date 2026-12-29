#ifndef SYSTEMS_MONEY_POS_VIEW_PRODUCTS_SRC_VIEW_PRODUCTS_GLUE_H
#define SYSTEMS_MONEY_POS_VIEW_PRODUCTS_SRC_VIEW_PRODUCTS_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "lib/view/words/words.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/pos/view_products/view_products.h"

enum {
    VIEW_PRODUCTS_SYNC_NONE = 0,
    VIEW_PRODUCTS_SYNC_IN_THE_TILL = 1,
    VIEW_PRODUCTS_SYNC_NOT_YET = 2,
    VIEW_PRODUCTS_SYNC_REFUSED = 3,
    VIEW_PRODUCTS_SYNC_WAITS_FOR_CATEGORY = 4,
    VIEW_PRODUCTS_SYNC_CATEGORY_REFUSED = 5
};

typedef struct view_products_subject {
    const pos_answered_products *answered;
    const items_menu *menu;
    view_products_scratch *scratch;
    core_str_t text;
} view_products_subject;

typedef struct view_products_plan {
    rows_fill_fn fill;
    rows_fill_fn fill_data;
    const rows_table *table;
    uint8_t is_error;
    uint8_t reserved[7];
} view_products_plan;

typedef void (*view_products_line_fn)(rows *builder, const view_products_subject *subject, uint32_t item);

typedef struct view_products_run {
    const view_products_subject *subject;
    view_products_line_fn put;
    const uint32_t *ids;
    size_t from;
    size_t count;
} view_products_run;

typedef struct view_products_range {
    const items_menu *menu;
    const uint32_t *ids;
    size_t count;
    size_t before;
    size_t rows;
} view_products_range;

__attribute__((warn_unused_result)) const items_menu *view_products_read_menu(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *view_products_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
void view_products_on_answered(const ev_view *view, const ev_head *head, const pos_answered_products *event, ev_out *out);
__attribute__((warn_unused_result)) view_products_plan view_products_plan_for(const view_products_subject *subject, uint32_t tail_bytes);

enum { VIEW_PRODUCTS_END_LIMIT = 120, VIEW_PRODUCTS_END_ROOM = 128 };

typedef struct view_products_end {
    char bytes[VIEW_PRODUCTS_END_ROOM];
    size_t used;
    bool over;
    uint8_t reserved[7];
} view_products_end;

void view_products_end_add(view_products_end *end, core_str_t text);
void view_products_end_emit(rows *builder, uint8_t key, const view_products_end *end);

void view_products_put_user(rows *builder, uint8_t key, core_str_t text);
void view_products_put_product_id(rows *builder, uint32_t pos_id, uint32_t key);
void view_products_put_category_id(rows *builder, uint32_t group);
void view_products_put_group(rows *builder, const items_menu *menu, uint32_t group);
void view_products_put_category(rows *builder, const items_menu *menu, const items_view *shown);
void view_products_put_reason(rows *builder, core_str_t reason);
void view_products_put_product_line(rows *builder, const items_menu *menu, const items_view *shown);
void view_products_put_key_line(rows *builder, const items_menu *menu, uint32_t key);
void view_products_put_requested(rows *builder, const items_menu *menu, const items_change_info *change);
void view_products_put_refusal(rows *builder, const view_products_subject *subject);

__attribute__((warn_unused_result)) size_t view_products_put_lines(rows *builder, const view_products_run *run);
void view_products_put_more(rows *builder, size_t left, size_t next, const char *tail);
void view_products_put_key_row(rows *builder, const view_products_subject *subject, uint32_t key);

void view_products_data_format_id(core_buf_t *buffer, uint32_t pos_id, uint32_t key);
void view_products_data_format_group_id(core_buf_t *buffer, uint32_t group);
void view_products_data_append_group(core_buf_t *buffer, const items_menu *menu, uint32_t group);
void view_products_data_put_id_open(rows *builder, uint32_t pos_id, uint32_t key);
void view_products_data_put_sync(rows *builder, const items_view *shown);
void view_products_data_put_sync_pair(rows *builder, uint8_t sync_key, uint8_t words_key, uint8_t state);
void view_products_data_put_product_base(rows *builder, const items_menu *menu, const items_view *shown);
void view_products_data_put_change_name(rows *builder, const items_menu *menu, const items_change_info *change);
void view_products_waits_row(rows *builder, const items_menu *menu, uint32_t change_id);
void view_products_page_row(rows *builder, const view_products_read *read, uint32_t key);
__attribute__((warn_unused_result)) bool view_products_waits_for_category(const items_change_info *change);

void view_products_fill_list(rows *builder, const void *subject);
void view_products_data_list(rows *builder, const void *subject);
void view_products_data_changes(rows *builder, const void *subject);
void view_products_data_one(rows *builder, const void *subject);
void view_products_fill_change(rows *builder, const void *subject);
void view_products_fill_changed(rows *builder, const void *subject);
void view_products_fill_unchanged(rows *builder, const void *subject);
void view_products_fill_dropped(rows *builder, const void *subject);
void view_products_fill_refused(rows *builder, const void *subject);
void view_products_fill_text(rows *builder, const void *subject);
void view_products_fill_broken(rows *builder, const void *subject);

#endif
