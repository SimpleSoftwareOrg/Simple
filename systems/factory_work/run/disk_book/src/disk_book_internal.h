#ifndef SYSTEMS_FACTORY_WORK_RUN_DISK_BOOK_SRC_DISK_BOOK_INTERNAL_H
#define SYSTEMS_FACTORY_WORK_RUN_DISK_BOOK_SRC_DISK_BOOK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/factory_work/run/disk_book/disk_book.h"

enum {
    DISK_BOOK_PCT_DIV = 20u,
    DISK_BOOK_QUARTER_DIV = 4u,
    DISK_BOOK_HOT_ROOT_MAX = 2u,
    DISK_BOOK_LIMIT_MIN_S = 300u,
    DISK_BOOK_LIMIT_MAX_S = 2400u,
    DISK_BOOK_MS_PER_S = 1000u
};

static const uint64_t DISK_BOOK_NEWS_BYTES = UINT64_C(268435456);
static const uint64_t DISK_BOOK_FREE_MOVE_BYTES = UINT64_C(1073741824);
static const uint64_t DISK_BOOK_SECOND_US = UINT64_C(1000000);
static const uint64_t DISK_BOOK_MIN_FALL_US = UINT64_C(600000000);
static const uint64_t DISK_BOOK_MARK_STEP_US = UINT64_C(1800000000);
static const uint64_t DISK_BOOK_HOUR_US = UINT64_C(3600000000);
static const uint64_t DISK_BOOK_CLEAR_FALL_US = UINT64_C(5400000000);
static const uint64_t DISK_BOOK_SIX_HOURS_US = UINT64_C(21600000000);
static const uint64_t DISK_BOOK_DAY_US = UINT64_C(86400000000);

typedef struct disk_book_u128 {
    uint64_t high;
    uint64_t low;
} disk_book_u128;

__attribute__((warn_unused_result)) bool disk_book_is_least(uint8_t state);
__attribute__((warn_unused_result)) bool disk_book_root_active(const disk_book_root *root);
__attribute__((warn_unused_result)) uint64_t disk_book_age_us(int64_t now_us, int64_t then_us);
__attribute__((warn_unused_result)) uint64_t disk_book_abs_diff(uint64_t first, uint64_t second);
__attribute__((warn_unused_result)) uint64_t disk_book_sat_add(uint64_t total, uint64_t more);
__attribute__((warn_unused_result)) bool disk_book_at_least_5pct(uint64_t diff, uint64_t larger);
__attribute__((warn_unused_result)) disk_book_u128 disk_book_mul128(uint64_t left, uint64_t right);
__attribute__((warn_unused_result)) uint64_t disk_book_div128(uint64_t high, uint64_t low, uint64_t den);
__attribute__((warn_unused_result)) uint64_t disk_book_mul_div(uint64_t first, uint64_t second, uint64_t den_a, uint64_t den_b);
__attribute__((warn_unused_result)) bool disk_book_u128_le(disk_book_u128 left, disk_book_u128 right);

#endif
