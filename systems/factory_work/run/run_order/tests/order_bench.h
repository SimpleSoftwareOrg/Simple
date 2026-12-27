#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_ORDER_TESTS_ORDER_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_ORDER_TESTS_ORDER_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/project/catalog/project_book.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_issues/run_issues.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/run_order/run_order.h"
#include "systems/factory_work/run/run_output/run_output.h"
#include "systems/factory_work/run/run_screen/run_screen.h"

enum { ORDER_BENCH_CALL = 77, ORDER_BENCH_BLOBS = 8 };

bool order_bench_open(void);
void order_bench_every(int64_t step_us);
void order_bench_at(int64_t now_us);
bool order_bench_rows(const uint8_t *phases, uint32_t count);
bool order_bench_pulls(const uint32_t *pulls, uint32_t count);
bool order_bench_opened(uint32_t row, uint32_t parts, uint32_t read);
bool order_bench_turned(uint8_t what);
bool order_bench_listed(const char *text);
bool order_bench_knows(uint32_t project, uint8_t state, uint8_t held);
bool order_bench_cut_off(uint32_t row);
bool order_bench_titled(const char *title);
evtest_rc order_bench_step(uint16_t kind, const void *payload, uint32_t len);
evtest_rc order_bench_ask(const run_asked *asked);
evtest_rc order_bench_start(const run_start_asked *asked);
evtest_rc order_bench_project(const run_project_asked *asked);
evtest_rc order_bench_seen(uint64_t run_id, uint32_t pull, uint8_t state);
bool order_bench_limited(uint32_t row, uint16_t steps);
evtest_rc order_bench_read(uint64_t run_id, uint32_t steps);
evtest_rc order_bench_discarded(uint64_t run_id, uint8_t reason);
evtest_rc order_bench_verb(uint8_t verb, uint64_t run_id, uint32_t issue);
bool order_bench_answer(run_answered *answer);
bool order_bench_store(const unsigned char *hash, const void *bytes, uint32_t len);
bool order_bench_set_row(uint32_t row, const run_ledger_row *value);
evtest_rc order_bench_again(const run_again_asked *asked, const void *note, uint32_t note_bytes);
uint16_t order_bench_kind_at(uint32_t index);
const unsigned char *order_bench_sent_at(uint32_t index, uint16_t *kind, uint32_t *len);
const unsigned char *order_bench_sent(uint16_t kind, uint32_t *len);
const run_ledger_book *order_bench_ledger(void);
uint32_t order_bench_outputs(void);

#endif
