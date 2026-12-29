#ifndef SYSTEMS_FRONT_SHARED_FRONT_PEOPLE_TESTS_FRONT_PEOPLE_BENCH_H
#define SYSTEMS_FRONT_SHARED_FRONT_PEOPLE_TESTS_FRONT_PEOPLE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/front/foreign/front_foreign.h"
#include "systems/front/shared/front_people/front_people.h"

__attribute__((warn_unused_result)) bool front_people_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *front_people_bench_kit(void);
__attribute__((warn_unused_result)) const front_people_people *front_people_bench_people(void);
__attribute__((warn_unused_result)) evtest_rc front_people_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
__attribute__((warn_unused_result)) evtest_rc front_people_bench_texts(uint32_t person, const char *name, const char *email, bool stored);
__attribute__((warn_unused_result)) evtest_rc front_people_bench_added_step(uint32_t person, const char *name, const char *email);
__attribute__((warn_unused_result)) evtest_rc front_people_bench_added(uint32_t person, const char *name, const char *email);
__attribute__((warn_unused_result)) evtest_rc front_people_bench_named(uint32_t person, const char *name);
__attribute__((warn_unused_result)) evtest_rc front_people_bench_email_set(uint32_t person, const char *email);
__attribute__((warn_unused_result)) evtest_rc front_people_bench_removed(uint32_t person);
void front_people_bench_refusing(bool value);
__attribute__((warn_unused_result)) evtest_rc front_people_bench_step(uint16_t kind, const void *bytes, uint32_t length);
__attribute__((warn_unused_result)) evtest_rc front_people_bench_fill(uint32_t count);
__attribute__((warn_unused_result)) bool front_people_bench_is(core_str_t value, const char *expected);

#endif
