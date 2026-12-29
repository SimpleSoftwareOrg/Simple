#ifndef SYSTEMS_PICTURES_SETS_PICTURE_BOOK_TESTS_PICTURE_BOOK_BENCH_H
#define SYSTEMS_PICTURES_SETS_PICTURE_BOOK_TESTS_PICTURE_BOOK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/pictures/foreign/pictures_foreign.h"
#include "systems/pictures/sets/catalog/sets_subject.h"
#include "systems/pictures/sets/picture_book/picture_book.h"

enum { PICTURE_BOOK_BENCH_DAY_S = 86400 };

void picture_book_bench_open(void);
void picture_book_bench_load(const picture_book_state *state);
__attribute__((warn_unused_result)) const picture_book_state *picture_book_bench_state(void);
__attribute__((warn_unused_result)) const picture_book_book *picture_book_bench_book(void);
void picture_book_bench_day(int64_t day);
void picture_book_bench_time(int64_t time_us);
__attribute__((warn_unused_result)) bool picture_book_bench_fold(uint16_t kind, const void *payload, uint32_t length);

void picture_book_bench_night(uint32_t night, uint8_t *subject);
void picture_book_bench_hash(uint32_t seed, uint8_t *hash);
__attribute__((warn_unused_result)) const picture_book_set *picture_book_bench_set(uint32_t night);
__attribute__((warn_unused_result)) const picture_book_place *picture_book_bench_place(uint32_t night, uint8_t size);

__attribute__((warn_unused_result)) sets_attached picture_book_bench_own(uint32_t night, uint8_t size, uint32_t seed);
void picture_book_bench_attached(const sets_attached *event);
void picture_book_bench_bring(uint32_t night, uint8_t size, uint32_t seed);
__attribute__((warn_unused_result)) sets_ok_record picture_book_bench_record(uint32_t night, uint32_t facts);
void picture_book_bench_name(sets_ok_record *record, uint8_t size, uint32_t seed);
void picture_book_bench_ok(uint32_t number, const sets_ok_record *records, uint8_t count);
void picture_book_bench_ok_one(uint32_t number, uint32_t night, uint8_t size, uint32_t seed);
void picture_book_bench_undo(uint32_t number);
void picture_book_bench_note(uint32_t night, const char *text);
void picture_book_bench_waive(uint32_t night, uint8_t size, uint8_t waived);
void picture_book_bench_event(uint32_t night, int64_t end_day);

#endif
