#ifndef APPS_FACTORY_ROOT_TESTS_AGAIN_BENCH_H
#define APPS_FACTORY_ROOT_TESTS_AGAIN_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/root/tests/again_files.h"
#include "apps/factory/root/tests/again_watch.h"
#include "lib/base/core/str.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/simproc/simproc.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum { AGAIN_ISSUE = 576, AGAIN_NAME_BYTES = 65 };

extern const char again_bench_secret[];

bool again_bench_open(uint8_t engine);
bool again_bench_stop(void);
bool again_bench_close(void);
bool again_bench_waited(void);
bool again_bench_says(const char *action, uint64_t run_id, const char *want);
bool again_bench_refuses(const char *action, uint64_t run_id, const char *want);
const run_ledger_row *again_bench_row(uint64_t run_id);
void again_bench_newer(bool harvest, bool publish);
void again_bench_report(void);
void again_bench_agent(int32_t code, int32_t exec_error);
void again_bench_apply_other(void);
bool again_bench_shows(const char *action, uint64_t run_id);
void again_bench_scan(char letter, int32_t code);
bool again_bench_until(char letter);
bool again_bench_crash(void);
uint32_t again_bench_orphans(void);
const char *again_bench_hash(const uint8_t *hash);
bool again_bench_lose(const char *name);
bool again_bench_spoil(const char *name);
uint32_t again_bench_blobs(const char *text, char *name);
uint32_t again_bench_records(uint32_t kind);
uint32_t again_bench_lines(void);

#endif
