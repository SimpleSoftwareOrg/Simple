#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SAID_TESTS_SAID_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SAID_TESTS_SAID_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_said/run_said.h"

enum { SAID_BENCH_TASK = 7 };

bool said_bench_open(void);
const evtest *said_bench_view(void);
evtest_rc said_bench_run(uint64_t run_id);
evtest_rc said_bench_chunk(uint64_t run_id, uint8_t stream, uint32_t index);
evtest_rc said_bench_exit(uint64_t run_id, uint32_t chunks, uint8_t truncated);
evtest_rc said_bench_end(uint16_t kind, uint64_t run_id, uint32_t chunks);
evtest_rc said_bench_blob(uint64_t run_id, uint8_t outcome);
evtest_rc said_bench_output(uint64_t run_id, uint8_t stream, const void *bytes, size_t len);
void said_bench_forget(void);
evtest_rc said_bench_restart(void);
evtest_rc said_bench_refold(void);
void said_bench_replay(bool only_folds);
void said_bench_hash(uint32_t number, uint8_t *hash);
const run_said_table *said_bench_table(void);
uint32_t said_bench_kinds(uint16_t kind);
bool said_bench_copy(uint16_t kind, void *into, size_t cap, size_t *len);

#endif
