#ifndef SYSTEMS_PICTURES_SHARED_NIGHTS_TESTS_NIGHTS_BENCH_H
#define SYSTEMS_PICTURES_SHARED_NIGHTS_TESTS_NIGHTS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/pictures/foreign/pictures_foreign.h"
#include "systems/pictures/shared/nights/nights.h"
#include "systems/pictures/sets/catalog/sets_catalog.h"

enum { NIGHTS_BENCH_DAY_S = 86400 };

void nights_bench_open(void);
__attribute__((warn_unused_result)) const nights_state *nights_bench_state(void);
__attribute__((warn_unused_result)) const nights_book *nights_bench_book(void);
void nights_bench_day(int64_t day);
void nights_bench_time(int64_t time_us);
__attribute__((warn_unused_result)) bool nights_bench_fold(uint16_t kind, const void *payload, uint32_t length);
void nights_bench_tick(int64_t day);

void nights_bench_id(uint32_t night, uint8_t *event_id);
__attribute__((warn_unused_result)) const nights_night *nights_bench_night(uint32_t night);
void nights_bench_set(uint32_t night, int64_t start_s, int64_t end_s);
void nights_bench_event(uint32_t night, int64_t end_day);
void nights_bench_name_bytes(uint32_t night, const char *text, uint32_t length);
void nights_bench_name(uint32_t night, const char *text);
void nights_bench_lineup(uint32_t night, const char *text, uint32_t length);
void nights_bench_series(uint32_t night, uint32_t series);
void nights_bench_images(uint32_t night, const char *const *variants, const char *url, uint8_t count);
void nights_bench_remove(uint32_t night);
__attribute__((warn_unused_result)) bool nights_bench_hash(uint32_t night, uint8_t *facts);
void nights_bench_ok(uint32_t night, const uint8_t *facts);

#endif
