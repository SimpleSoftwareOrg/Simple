#ifndef SYSTEMS_TRADE_RECIPES_RECIPES_KEEP_SRC_RECIPES_KEEP_PART_H
#define SYSTEMS_TRADE_RECIPES_RECIPES_KEEP_SRC_RECIPES_KEEP_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"

enum { RECIPES_KEEP_SLOT_ARTICLE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + RECIPES_KEEP_BIND_ARTICLE };

typedef struct recipes_keep_span {
    void *base;
    uint32_t *count;
    uint32_t cap;
    uint32_t stride;
} recipes_keep_span;

__attribute__((warn_unused_result)) uint32_t recipes_keep_lower(const void *base, uint32_t count, uint32_t stride, uint32_t key);
__attribute__((warn_unused_result)) uint32_t recipes_keep_find(const void *base, uint32_t count, uint32_t stride, uint32_t key);
__attribute__((warn_unused_result)) uint32_t recipes_keep_open(const recipes_keep_span *span, uint32_t key);
void recipes_keep_close(const recipes_keep_span *span, uint32_t key);
__attribute__((warn_unused_result)) uint32_t recipes_keep_bounded(uint32_t count, uint32_t cap);

void recipes_keep_book_on_recipe_set(recipes_book *book, const ev_head *head, const recipes_recipe_set *event, ev_bytes tail);
void recipes_keep_book_on_recipe_dropped(recipes_book *book, const ev_head *head, const recipes_recipe_dropped *event);
void recipes_keep_book_on_size_set(recipes_book *book, const ev_head *head, const recipes_size_set *event);
void recipes_keep_book_on_put_item(recipes_book *book, const ev_head *head, const pos_put_item *event);
void recipes_keep_book_on_put_item_name(recipes_book *book, const ev_head *head, const pos_put_name *event);
void recipes_keep_book_on_category_name(recipes_book *book, const ev_head *head, const pos_group *event);
void recipes_keep_book_on_article_set(recipes_book *book, const ev_head *head, const supply_article_set *event);

#endif
