#ifndef LIB_MOD_CLOCK_CATALOG_CLOCKWAKE_H
#define LIB_MOD_CLOCK_CATALOG_CLOCKWAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { CLOCKWAKE_DATA_MAX_S = 3600, CLOCKWAKE_UNKNOWN_S = 60 };

typedef struct clockwake_need {
    uint32_t seconds;
    bool data_time;
} clockwake_need;

typedef clockwake_need (*clockwake_need_fn)(const ev_view *view, int64_t time_us);

typedef struct clockwake_probe {
    const char *selector;
    uint32_t wake_offset;
    clockwake_need_fn need;
} clockwake_probe;

__attribute__((warn_unused_result)) uint32_t clockwake_fold(uint32_t wake_s, const clock_wake *wake);
__attribute__((warn_unused_result)) uint32_t clockwake_end(int64_t time_us, uint32_t wait_s);
__attribute__((warn_unused_result)) uint32_t clockwake_left(uint32_t end_s, uint32_t wait_s, int64_t time_us);
__attribute__((warn_unused_result)) clockwake_need clockwake_data(int64_t until_s, bool time_known);
__attribute__((warn_unused_result)) clockwake_need clockwake_least(clockwake_need first, clockwake_need second);
__attribute__((warn_unused_result)) bool clockwake_after_tick(ev_out *out, uint16_t kind, clockwake_need need, const clock_tick *tick);
__attribute__((warn_unused_result)) bool clockwake_after_step(ev_out *out, uint16_t kind, clockwake_need need, uint32_t wake_s);
__attribute__((warn_unused_result)) bool clockwake_after_start(ev_out *out, uint16_t kind, clockwake_need need);

#endif
