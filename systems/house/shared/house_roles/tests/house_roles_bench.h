#ifndef SYSTEMS_HOUSE_SHARED_HOUSE_ROLES_TESTS_HOUSE_ROLES_BENCH_H
#define SYSTEMS_HOUSE_SHARED_HOUSE_ROLES_TESTS_HOUSE_ROLES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/shared/house_roles/house_roles.h"

bool roles_bench_open(void);
const house_roles_book *roles_bench_book(void);
void roles_bench_at(int64_t time_us);
void roles_bench_source(uint64_t source_seq);
evtest_rc roles_bench_fold(uint16_t kind, const void *bytes, uint32_t length);
evtest_rc roles_bench_added(uint32_t person, const char *name, const char *email);
evtest_rc roles_bench_named(uint32_t person, const char *name);
evtest_rc roles_bench_email(uint32_t person, const char *email);
evtest_rc roles_bench_removed(uint32_t person);
evtest_rc roles_bench_owners(uint8_t count, const char *const *emails);
house_caller roles_bench_caller(uint32_t person, uint8_t caller_class);

#endif
