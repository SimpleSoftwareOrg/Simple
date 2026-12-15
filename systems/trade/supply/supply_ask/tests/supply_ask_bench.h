#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_ASK_TESTS_SUPPLY_ASK_BENCH_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_ASK_TESTS_SUPPLY_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/supply/catalog/supply_catalog.h"
#include "systems/trade/supply/supply_ask/supply_ask.h"
#include "systems/trade/supply/supply_keep/supply_keep.h"

enum { BENCH_SYSTEM = 5, BENCH_SLOT = 3, BENCH_CONN = 77, BENCH_PERSON = 9, BENCH_TAIL_MAX = 65472 };

enum { BENCH_DAY = 20820 };

bool supply_bench_reset(void);
bool supply_bench_preset(void);
supply_book *supply_bench_book(void);
void supply_bench_fold(uint16_t kind, const void *payload, uint32_t bytes);
void supply_bench_supplier(const char *eik, const char *name);
void supply_bench_article(const char *eik, const char *code, uint8_t unit, int32_t pack_milli);
void supply_bench_price(const char *eik, const char *code, int32_t effective, int32_t cents);
bool supply_bench_shelf(void);

uint32_t supply_bench_length(const char *text);
call_request supply_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc supply_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes);
evtest_rc supply_bench_ask_as(uint16_t tool, uint32_t person, const char *arguments);
evtest_rc supply_bench_ask(uint16_t tool, const char *arguments);
uint32_t supply_bench_outputs(void);
uint16_t supply_bench_output_kind(uint32_t index);
bool supply_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes);
const char *supply_bench_reply(bool *is_error);
bool supply_bench_answer_is(uint16_t tool, const char *arguments, const char *text);
bool supply_bench_refused_is(uint16_t tool, const char *arguments, const char *text);
evtest_rc supply_bench_fold_outputs(void);
const supply_book *supply_bench_kept(void);

#endif
