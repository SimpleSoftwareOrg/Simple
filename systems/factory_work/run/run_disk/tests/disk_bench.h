#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_DISK_TESTS_DISK_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_DISK_TESTS_DISK_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/diskline/diskline.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/disk_book/disk_book.h"
#include "systems/factory_work/run/disk_look/disk_look.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"
#include "systems/factory_work/run/run_disk/run_disk.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/steps/steps.h"

enum {
    DISK_BENCH_BLOBS = 128,
    DISK_BENCH_CHUNK_MAX = 60000,
    DISK_BENCH_POOL_BYTES = 524288,
    DISK_BENCH_GIB = 1073741824u,
    DISK_BENCH_SEC_US = 1000000u,
    DISK_BENCH_TAIL_MAX = 1280
};

extern const int64_t disk_bench_t0;

__attribute__((warn_unused_result)) bool disk_bench_open(void);
__attribute__((warn_unused_result)) const evtest *disk_bench_view(void);
void disk_bench_advance(uint64_t seconds);
__attribute__((warn_unused_result)) int64_t disk_bench_now(void);
__attribute__((warn_unused_result)) evtest_rc disk_bench_watch(uint8_t value);
__attribute__((warn_unused_result)) bool disk_bench_next_look(uint32_t at_s);
__attribute__((warn_unused_result)) evtest_rc disk_bench_tick(uint32_t missed, uint32_t at_s);
__attribute__((warn_unused_result)) evtest_rc disk_bench_output(uint64_t step_id, uint8_t stream, uint32_t index, core_str_t data);
__attribute__((warn_unused_result)) evtest_rc disk_bench_exit(uint64_t step_id, int32_t code, uint32_t chunks);
__attribute__((warn_unused_result)) evtest_rc disk_bench_end(uint16_t kind, uint64_t step_id);
__attribute__((warn_unused_result)) evtest_rc disk_bench_restart(void);
__attribute__((warn_unused_result)) evtest_rc disk_bench_other_run(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc disk_bench_fold(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) evtest_rc disk_bench_refold(void);
__attribute__((warn_unused_result)) uint32_t disk_bench_odd(void);
__attribute__((warn_unused_result)) const run_disk_state *disk_bench_state(void);
__attribute__((warn_unused_result)) uint64_t disk_bench_step_id(void);
__attribute__((warn_unused_result)) uint32_t disk_bench_kinds(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t disk_bench_wakes(void);
__attribute__((warn_unused_result)) bool disk_bench_last_wanted(run_wanted *fixed, unsigned char *tail, uint32_t cap, uint32_t *tail_len);
__attribute__((warn_unused_result)) bool disk_bench_nth_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool disk_bench_put_free(core_buf_t *buf, uint8_t root, uint64_t free_bytes, const char *path);
__attribute__((warn_unused_result)) bool disk_bench_put_size(core_buf_t *buf, uint64_t number, uint64_t bytes, const char *name);
__attribute__((warn_unused_result)) bool disk_bench_put_size_at(core_buf_t *buf, uint8_t root, uint64_t number, uint64_t bytes);
__attribute__((warn_unused_result)) bool disk_bench_put_found(core_buf_t *buf, uint64_t number, uint8_t hidden, const char *name);
__attribute__((warn_unused_result)) bool disk_bench_put_gone(core_buf_t *buf, uint8_t root, uint64_t number);
__attribute__((warn_unused_result)) bool disk_bench_put_end(core_buf_t *buf, uint8_t last_root, uint32_t folders);
__attribute__((warn_unused_result)) bool disk_bench_asked(core_str_t *life, core_str_t *list);
__attribute__((warn_unused_result)) uint32_t disk_bench_items(core_str_t list, const char *mark);

#endif
