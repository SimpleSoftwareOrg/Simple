#ifndef SYSTEMS_FACTORY_WORK_RUN_DISK_BOOK_TESTS_DISK_BOOK_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_DISK_BOOK_TESTS_DISK_BOOK_BENCH_H

#include <stdint.h>

#include "systems/factory_work/run/disk_book/disk_book.h"

static const uint64_t BENCH_MIB = UINT64_C(1048576);
static const uint64_t BENCH_GIB = UINT64_C(1073741824);
static const uint64_t BENCH_SEC_US = UINT64_C(1000000);
static const uint64_t BENCH_MIN_US = UINT64_C(60000000);
static const uint64_t BENCH_HOUR_US = UINT64_C(3600000000);
static const uint64_t BENCH_DAY_US = UINT64_C(86400000000);
static const int64_t BENCH_EPOCH = INT64_C(1700000000000000);

__attribute__((warn_unused_result)) ev_head bench_head(int64_t time_us, uint32_t len);
__attribute__((warn_unused_result)) ev_bytes bench_pack_free(const run_disk_free *event, const char *path);
__attribute__((warn_unused_result)) ev_bytes bench_pack_size(const run_disk_size *event, const char *name);
__attribute__((warn_unused_result)) ev_bytes bench_pack_same(const uint64_t *numbers, uint32_t count);
void bench_add_root(disk_book *book, uint8_t root, const char *path, int64_t time_us);
__attribute__((warn_unused_result)) run_disk_size bench_whole_size(uint64_t number, uint8_t root, uint64_t bytes, const char *name);

#endif
