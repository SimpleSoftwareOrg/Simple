#ifndef SYSTEMS_FACTORY_CREW_WORK_LIMITS_TESTS_LIMITS_BENCH_H
#define SYSTEMS_FACTORY_CREW_WORK_LIMITS_TESTS_LIMITS_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_crew/work/limits/limits.h"

enum { BENCH_PERSON = 1, BENCH_OTHER = 2, BENCH_FIRST = 501, BENCH_SECOND = 502 };

enum { BENCH_MINUTE_S = 60, BENCH_HOUR_S = 3600, BENCH_DAY_S = 86400, BENCH_POINT = 10000, BENCH_TABLE_BYTES = 65536 };

static const int64_t BENCH_SECOND_US = 1000000;

typedef struct bench_line {
    uint64_t account;
    const char *window;
    const char *state;
    int64_t reset_us;
    int64_t age_s;
    uint32_t used_ppm;
    uint32_t pace_ppm;
    bool has_no_share;
    bool has_no_pace;
} bench_line;

__attribute__((warn_unused_result)) bool limits_bench_open(void);
__attribute__((warn_unused_result)) const limits_book *limits_bench_book(void);
__attribute__((warn_unused_result)) int64_t limits_bench_now(void);
void limits_bench_pass(int64_t seconds);
void limits_bench_lose_time(void);
__attribute__((warn_unused_result)) bool limits_bench_restart(void);
__attribute__((warn_unused_result)) bool limits_bench_folds_again(void);

__attribute__((warn_unused_result)) bool limits_bench_add(uint64_t account, uint64_t person, uint8_t vendor);
__attribute__((warn_unused_result)) bool limits_bench_change(uint64_t account, uint8_t what, uint32_t value, int64_t until_us);
__attribute__((warn_unused_result)) uint8_t limits_bench_hold(const crew_asked *asked);
__attribute__((warn_unused_result)) bool limits_bench_refuse(uint64_t account, int64_t resets_us);

void limits_bench_line(const bench_line *line);
void limits_bench_text(const char *text, size_t length);
__attribute__((warn_unused_result)) const char *limits_bench_table(size_t *length);
__attribute__((warn_unused_result)) bool limits_bench_tick(void);
__attribute__((warn_unused_result)) bool limits_bench_ask(void);
void limits_bench_end(uint32_t lines);
__attribute__((warn_unused_result)) bool limits_bench_store(uint64_t run, uint8_t stream);
__attribute__((warn_unused_result)) bool limits_bench_read(void);
__attribute__((warn_unused_result)) bool limits_bench_see(const bench_line *line);

__attribute__((warn_unused_result)) bool limits_bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) uint32_t limits_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t limits_bench_outputs(void);
__attribute__((warn_unused_result)) uint32_t limits_bench_total(uint16_t kind);
__attribute__((warn_unused_result)) const limits_row *limits_bench_row(uint64_t account, uint8_t window, uint8_t group);
__attribute__((warn_unused_result)) uint8_t limits_bench_pace(uint64_t account, uint8_t window, uint8_t group);

#endif
