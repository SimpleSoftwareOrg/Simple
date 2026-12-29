#ifndef SYSTEMS_FACTORY_CREW_TALK_WAITS_TESTS_WAITS_BENCH_H
#define SYSTEMS_FACTORY_CREW_TALK_WAITS_TESTS_WAITS_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_crew/talk/waits/waits.h"

static const int64_t WAITS_BENCH_SECOND_US = 1000000;

__attribute__((warn_unused_result)) bool waits_bench_open(void);
__attribute__((warn_unused_result)) const waits_book *waits_bench_book(void);
__attribute__((warn_unused_result)) int64_t waits_bench_now(void);
void waits_bench_set_time(int64_t time_us);
void waits_bench_pass(int64_t seconds);
void waits_bench_lose_time(void);
__attribute__((warn_unused_result)) bool waits_bench_restart(void);
__attribute__((warn_unused_result)) bool waits_bench_folds_again(void);

__attribute__((warn_unused_result)) bool waits_bench_ask(const crew_wait_asked *asked);
__attribute__((warn_unused_result)) bool waits_bench_say(uint64_t from_run, uint64_t about, uint64_t *seq_out);
__attribute__((warn_unused_result)) bool waits_bench_say_raw(const crew_talk_said *said, uint64_t *seq_out);
__attribute__((warn_unused_result)) bool waits_bench_give(uint64_t said, uint64_t run);
__attribute__((warn_unused_result)) bool waits_bench_give_seq(uint64_t said, uint64_t run, uint64_t *seq_out);
__attribute__((warn_unused_result)) bool waits_bench_answer(uint64_t said, uint64_t *seq_out);
__attribute__((warn_unused_result)) bool waits_bench_answer_raw(const crew_talk_answered *answered, uint64_t *seq_out);
__attribute__((warn_unused_result)) bool waits_bench_tick(uint32_t missed);
__attribute__((warn_unused_result)) bool waits_bench_tick_at(uint32_t at_s, uint32_t missed);
__attribute__((warn_unused_result)) bool waits_bench_fold_over(const crew_wait_over *over);
__attribute__((warn_unused_result)) bool waits_bench_fold_asked(const crew_wait_asked *asked);
__attribute__((warn_unused_result)) bool waits_bench_fold_said(const crew_talk_said *said);
__attribute__((warn_unused_result)) bool waits_bench_fold_answered(const crew_talk_answered *answered);

__attribute__((warn_unused_result)) uint32_t waits_bench_output_count(void);
__attribute__((warn_unused_result)) uint32_t waits_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) bool waits_bench_output(uint16_t kind, uint32_t which, void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) bool waits_bench_over_at(uint32_t which, crew_wait_over *over);
__attribute__((warn_unused_result)) uint32_t waits_bench_wake_count(void);
__attribute__((warn_unused_result)) bool waits_bench_wake_at(uint32_t which, evtest_wake_record *wake);
__attribute__((warn_unused_result)) uint32_t waits_bench_total(uint16_t kind);
__attribute__((warn_unused_result)) evtest_need_fault waits_bench_need_fault(void);

#endif
