#ifndef LIB_MOD_PRESS_TESTS_PRESS_BENCH_H
#define LIB_MOD_PRESS_TESTS_PRESS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/press/press.h"
#include "lib/rt/evtest/evtest.h"

enum {
    PRESS_BENCH_ASKED = EV_SCOPE_FIRST_SUBSYSTEM * EV_SCOPE_KINDS + 0,
    PRESS_BENCH_ANSWERED = EV_SCOPE_FIRST_SUBSYSTEM * EV_SCOPE_KINDS + 1,
    PRESS_BENCH_REPLY = EV_SCOPE_FIRST_SUBSYSTEM * EV_SCOPE_KINDS + 2,
    PRESS_BENCH_TICK = EV_SCOPE_FIRST_SUBSYSTEM * EV_SCOPE_KINDS + 3,
    PRESS_BENCH_WAKE = EV_SCOPE_FIRST_SUBSYSTEM * EV_SCOPE_KINDS + 4,
    PRESS_BENCH_REQUEST_1 = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    PRESS_BENCH_REQUEST_2 = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1
};

static const int64_t press_bench_base_time = 1767225600000000LL;
static const int64_t press_bench_second = 1000000LL;

enum {
    PRESS_BENCH_FAM_BOOK = 10,
    PRESS_BENCH_ACT_CREATE = 101,
    PRESS_BENCH_ACT_READ = 102,
    PRESS_BENCH_FAM_NOTE = 20,
    PRESS_BENCH_ACT_SAVE = 201,
    PRESS_BENCH_ACT_BAD_SYSTEM = 202
};

typedef struct press_direct_out {
    unsigned char bytes[65536];
    uint16_t kind;
    uint32_t len;
    uint32_t reserves;
    uint32_t commits;
} press_direct_out;

void press_bench_default_settings(press_settings *settings);
__attribute__((warn_unused_result)) bool press_bench_open(const press_settings *settings);
__attribute__((warn_unused_result)) evtest_kit *press_bench_kit(void);
__attribute__((warn_unused_result)) const press_book *press_bench_book(void);
__attribute__((warn_unused_result)) press_status press_bench_status(const press_asked *event, uint32_t person);
__attribute__((warn_unused_result)) uint64_t press_bench_conn(uint64_t starts, uint32_t counter);
void press_bench_number(uint8_t number[PRESS_NUMBER_BYTES], uint32_t value);
__attribute__((warn_unused_result)) press_asked press_bench_asked(uint32_t number_val, uint64_t starts, uint32_t counter, uint32_t person);
__attribute__((warn_unused_result)) evtest_rc press_bench_send_asked(const press_asked *event, const void *tail, uint32_t tail_bytes, bool stored);
__attribute__((warn_unused_result)) evtest_rc press_bench_send_reply(uint64_t conn, uint8_t is_error, bool stored);
__attribute__((warn_unused_result)) evtest_rc press_bench_send_words(uint64_t conn, uint8_t is_error, const char *words);
__attribute__((warn_unused_result)) evtest_rc press_bench_send_refusal(uint64_t conn, const char *words);
__attribute__((warn_unused_result)) evtest_rc press_bench_fold_answered(const press_answered *event);
__attribute__((warn_unused_result)) evtest_rc press_bench_tick(uint32_t missed);
__attribute__((warn_unused_result)) evtest_rc press_bench_tick_at(int64_t time_us, uint32_t missed);
__attribute__((warn_unused_result)) evtest_rc press_bench_start(uint64_t starts);
__attribute__((warn_unused_result)) uint32_t press_bench_count_kind(uint16_t kind);
__attribute__((warn_unused_result)) bool press_bench_get_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
void press_bench_direct_asked(const press_state *state, const press_asked *event, const unsigned char *tail,
                              uint32_t tail_bytes);
__attribute__((warn_unused_result)) const press_direct_out *press_bench_direct_result(void);

#endif
