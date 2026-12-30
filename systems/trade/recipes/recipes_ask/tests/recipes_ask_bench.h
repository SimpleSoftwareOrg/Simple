#ifndef SYSTEMS_TRADE_RECIPES_RECIPES_ASK_TESTS_RECIPES_ASK_BENCH_H
#define SYSTEMS_TRADE_RECIPES_RECIPES_ASK_TESTS_RECIPES_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/recipes/catalog/recipes_catalog.h"
#include "systems/trade/recipes/recipes_ask/recipes_ask.h"
#include "systems/trade/recipes/recipes_keep/recipes_keep.h"
#include "systems/trade/recipes/recipes_sold/recipes_sold.h"

enum { BENCH_SYSTEM = 5, BENCH_SLOT = 2, BENCH_CONN = 77, BENCH_PERSON = 9, BENCH_TAIL_MAX = 65472 };

enum { BENCH_GIN = 201, BENCH_TONIC = 305, BENCH_LEMON = 410, BENCH_GIN_TONIC = 101, BENCH_LEMONADE = 102, BENCH_ENTRY = 118 };

enum { BENCH_BEER = 119, BENCH_NIGHT = 20792 };

enum { BENCH_GROUP_GIN = 7, BENCH_GROUP_MIXERS = 8, BENCH_GROUP_DRINKS = 3, BENCH_GROUP_DOOR = 4 };

__attribute__((warn_unused_result)) bool recipes_ask_bench_reset(void);
__attribute__((warn_unused_result)) bool bench_menu(void);
__attribute__((warn_unused_result)) bool recipes_ask_bench_preset(void);
__attribute__((warn_unused_result)) recipes_book *recipes_ask_bench_book(void);
void recipes_ask_bench_fold(uint16_t kind, const void *payload, uint32_t bytes);
void bench_item(uint32_t pos_id, uint32_t group, const char *name);
void bench_category(uint32_t group, const char *name);
void bench_size(uint32_t stock, uint8_t unit, int32_t size_milli);
void bench_recipe(uint32_t product, uint8_t count, const recipes_part *parts);
void bench_article(uint32_t product, int32_t pack_milli);
void bench_night(int32_t night, uint16_t count, const mix_sold_product *lines);
__attribute__((warn_unused_result)) recipes_sold_book *bench_sold(void);

__attribute__((warn_unused_result)) uint32_t recipes_ask_bench_length(const char *text);
__attribute__((warn_unused_result)) call_request bench_call(uint16_t tool, uint32_t args_bytes);
__attribute__((warn_unused_result)) evtest_rc recipes_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes);
__attribute__((warn_unused_result)) evtest_rc recipes_ask_bench_ask_as(uint16_t tool, uint32_t person, const char *arguments);
__attribute__((warn_unused_result)) evtest_rc recipes_ask_bench_ask(uint16_t tool, const char *arguments);
__attribute__((warn_unused_result)) uint32_t recipes_ask_bench_outputs(void);
__attribute__((warn_unused_result)) uint16_t recipes_ask_bench_output_kind(uint32_t index);
__attribute__((warn_unused_result)) bool recipes_ask_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes);
__attribute__((warn_unused_result)) const char *recipes_ask_bench_reply(bool *is_error);
__attribute__((warn_unused_result)) bool recipes_ask_bench_answer_is(uint16_t tool, const char *arguments, const char *text);
__attribute__((warn_unused_result)) bool recipes_ask_bench_refused_is(uint16_t tool, const char *arguments, const char *text);
__attribute__((warn_unused_result)) evtest_rc recipes_ask_bench_fold_outputs(void);
__attribute__((warn_unused_result)) const recipes_book *bench_kept(void);

#endif
