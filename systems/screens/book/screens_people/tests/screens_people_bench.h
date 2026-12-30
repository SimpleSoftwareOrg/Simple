#ifndef SYSTEMS_SCREENS_BOOK_SCREENS_PEOPLE_TESTS_SCREENS_PEOPLE_BENCH_H
#define SYSTEMS_SCREENS_BOOK_SCREENS_PEOPLE_TESTS_SCREENS_PEOPLE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/screens/foreign/screens_foreign.h"
#include "systems/screens/book/screens_people/screens_people.h"

__attribute__((warn_unused_result)) bool screens_people_bench_open(void);
__attribute__((warn_unused_result)) const screens_people_book *screens_people_bench_book(void);
void screens_people_bench_at(int64_t time_us);
void screens_people_bench_source(uint64_t source_seq);
__attribute__((warn_unused_result)) evtest_rc screens_people_bench_fold(uint16_t kind, const void *bytes, uint32_t length);
__attribute__((warn_unused_result)) evtest_rc screens_people_bench_added(uint32_t person, const char *name, const char *email);
__attribute__((warn_unused_result)) evtest_rc screens_people_bench_named(uint32_t person, const char *name);
__attribute__((warn_unused_result)) evtest_rc screens_people_bench_email(uint32_t person, const char *email);
__attribute__((warn_unused_result)) evtest_rc screens_people_bench_removed(uint32_t person);
__attribute__((warn_unused_result)) evtest_rc screens_people_bench_owners(uint8_t count, const char *const *emails);
__attribute__((warn_unused_result)) bool screens_people_bench_owner(uint32_t person);

#endif
