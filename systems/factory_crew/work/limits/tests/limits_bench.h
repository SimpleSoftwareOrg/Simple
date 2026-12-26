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

bool limits_bench_open(void);
const limits_book *limits_bench_book(void);
int64_t limits_bench_now(void);
void limits_bench_pass(int64_t seconds);
void limits_bench_lose_time(void);
bool limits_bench_restart(void);
bool limits_bench_folds_again(void);

bool limits_bench_add(uint64_t account, uint64_t person, uint8_t vendor);
bool limits_bench_change(uint64_t account, uint8_t what, uint32_t value, int64_t until_us);
uint8_t limits_bench_hold(const crew_asked *asked);
bool limits_bench_refuse(uint64_t account, int64_t resets_us);

void limits_bench_line(const bench_line *line);
void limits_bench_text(const char *text, size_t length);
const char *limits_bench_table(size_t *length);
bool limits_bench_tick(void);
bool limits_bench_ask(void);
void limits_bench_end(uint32_t lines);
bool limits_bench_store(uint64_t run, uint8_t stream);
bool limits_bench_read(void);
bool limits_bench_see(const bench_line *line);

bool limits_bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes);
uint32_t limits_bench_count(uint16_t kind);
uint32_t limits_bench_outputs(void);
uint32_t limits_bench_total(uint16_t kind);
const limits_row *limits_bench_row(uint64_t account, uint8_t window, uint8_t group);
uint8_t limits_bench_pace(uint64_t account, uint8_t window, uint8_t group);

#endif
