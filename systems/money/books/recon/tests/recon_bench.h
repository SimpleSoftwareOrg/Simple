#ifndef SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_BENCH_H
#define SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/recon/tests/recon_world.h"

__attribute__((warn_unused_result)) evtest_rc recon_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *recon_bench_kit(void);
__attribute__((warn_unused_result)) const recon_matches *recon_bench_book(void);
__attribute__((warn_unused_result)) evtest_rc recon_bench_fold(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) bool bench_fold_log(void);
__attribute__((warn_unused_result)) bool recon_bench_refold_same(void);

#endif
