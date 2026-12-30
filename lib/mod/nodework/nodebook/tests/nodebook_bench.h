#ifndef LIB_MOD_NODEWORK_NODEBOOK_TESTS_NODEBOOK_BENCH_H
#define LIB_MOD_NODEWORK_NODEBOOK_TESTS_NODEBOOK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/nodework/nodebook/nodebook.h"
#include "lib/rt/evtest/evtest.h"

enum {
    BENCH_REPORT = EV_SCOPE_KINDS,
    BENCH_WANT,
    BENCH_REFUSED,
    BENCH_BEAT,
    BENCH_JOB_WANTED,
    BENCH_NODE_CHANGED,
    BENCH_LOOK,
    BENCH_PLACED,
    BENCH_ENDED,
    BENCH_NOT_STARTED,
    BENCH_JOB_DROPPED
};

enum { BENCH_DIGEST_FILL = 0x5A, BENCH_MEMORY = 1000, BENCH_WALL_MS = 60000, BENCH_UNKNOWN_KEY = 1000000 };

__attribute__((warn_unused_result)) bool nodebook_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *nodebook_bench_kit(void);
__attribute__((warn_unused_result)) const nodebook_state *nodebook_bench_book(void);
__attribute__((warn_unused_result)) uint32_t bench_waiting_at_look(void);

__attribute__((warn_unused_result)) evtest_rc nodebook_bench_step(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) evtest_rc nodebook_bench_deliver(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) evtest_rc nodebook_bench_start(void);
__attribute__((warn_unused_result)) uint64_t bench_want_job(void);
__attribute__((warn_unused_result)) uint64_t bench_place(uint64_t job, uint16_t node);
__attribute__((warn_unused_result)) evtest_rc nodebook_bench_refuse(uint64_t seq, uint16_t node, uint8_t reason);

void bench_list_clear(void);
__attribute__((warn_unused_result)) nodework_seen *bench_list(uint64_t seq, uint8_t phase);
__attribute__((warn_unused_result)) evtest_rc bench_report(uint16_t node);
__attribute__((warn_unused_result)) evtest_rc bench_report_as(const nodework_report *report);

__attribute__((warn_unused_result)) uint8_t bench_phase(uint64_t seq);
__attribute__((warn_unused_result)) uint32_t bench_count(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t bench_orders(uint8_t verb);
__attribute__((warn_unused_result)) bool bench_ordered(uint8_t verb, uint64_t seq, uint16_t node);
__attribute__((warn_unused_result)) bool bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes);

#endif
