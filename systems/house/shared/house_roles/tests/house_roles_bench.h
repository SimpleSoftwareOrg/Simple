#ifndef SYSTEMS_HOUSE_SHARED_HOUSE_ROLES_TESTS_HOUSE_ROLES_BENCH_H
#define SYSTEMS_HOUSE_SHARED_HOUSE_ROLES_TESTS_HOUSE_ROLES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/shared/house_roles/house_roles.h"

__attribute__((warn_unused_result)) bool roles_bench_open(void);
__attribute__((warn_unused_result)) const house_roles_book *roles_bench_book(void);
void roles_bench_at(int64_t time_us);
void roles_bench_source(uint64_t source_seq);
__attribute__((warn_unused_result)) evtest_rc roles_bench_fold(uint16_t kind, const void *bytes, uint32_t length);
__attribute__((warn_unused_result)) evtest_rc roles_bench_added(uint32_t person, const char *name, const char *email);
__attribute__((warn_unused_result)) evtest_rc roles_bench_named(uint32_t person, const char *name);
__attribute__((warn_unused_result)) evtest_rc roles_bench_email(uint32_t person, const char *email);
__attribute__((warn_unused_result)) evtest_rc roles_bench_removed(uint32_t person);
__attribute__((warn_unused_result)) evtest_rc roles_bench_owners(uint8_t count, const char *const *emails);
__attribute__((warn_unused_result)) house_caller roles_bench_caller(uint32_t person, uint8_t caller_class);

#endif
