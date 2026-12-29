#ifndef SYSTEMS_TRADE_RECIPES_RECIPES_KEEP_TESTS_RECIPES_KEEP_KIT_H
#define SYSTEMS_TRADE_RECIPES_RECIPES_KEEP_TESTS_RECIPES_KEEP_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"
#include "systems/trade/supply/catalog/supply_catalog.h"

__attribute__((warn_unused_result)) recipes_book *keep_reset(void);
void keep_fold(uint16_t kind, const void *payload, uint32_t bytes);
void keep_item(uint32_t pos_id, uint8_t group_count, const uint32_t *groups, uint8_t status);
void keep_name(uint32_t pos_id, const char *name);
void keep_category(uint32_t group, const char *name);
void keep_size(uint32_t stock, uint8_t unit, int32_t size_milli);
void keep_recipe(uint32_t product, uint8_t count, const recipes_part *parts);
void keep_recipe_bytes(uint32_t product, uint8_t count, const recipes_part *parts, uint32_t tail_bytes);
void keep_drop(uint32_t product);
void keep_article(const char *code, uint8_t unit, int32_t pack_milli, uint32_t stock);
void keep_named_article(const char *code, uint32_t stock, const char *name);
__attribute__((warn_unused_result)) bool keep_sorted(const recipes_book *book);
__attribute__((warn_unused_result)) bool keep_drainable(const recipes_book *book);
__attribute__((warn_unused_result)) bool keep_linked(const recipes_book *book);

#endif
