#ifndef SYSTEMS_DESK_WORK_CLUB_CALLS_TESTS_CLUB_CALLS_BENCH_H
#define SYSTEMS_DESK_WORK_CLUB_CALLS_TESTS_CLUB_CALLS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/catalog/work_catalog.h"
#include "systems/desk/work/club_calls/club_calls.h"

enum {
    CLUB_BENCH_AREA_BYTES = 131072,
    CLUB_BENCH_JOURNAL_BYTES = 524288,
    CLUB_BENCH_BLOB_MAX = 32768,
    CLUB_BENCH_FOREIGN_UNLOCKED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    CLUB_BENCH_FOREIGN_MONITOR_UP = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    CLUB_BENCH_FOREIGN_MONITOR_DOWN = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2
};

typedef struct club_calls_bench_blob {
    uint8_t hash[32];
    uint32_t bytes;
    uint8_t present;
    uint8_t reserved[3];
    unsigned char data[CLUB_BENCH_BLOB_MAX];
} club_calls_bench_blob;

typedef struct club_calls_bench {
    evtest_kit kit;
    club_calls_state state;
    club_calls_state initial;
    outcall_state outcall;
    outcall_state outcall_initial;
    ev_instance instances[2];
    ev_subsystem sub;
    _Alignas(8) unsigned char area[CLUB_BENCH_AREA_BYTES];
    _Alignas(8) unsigned char journal[CLUB_BENCH_JOURNAL_BYTES];
    _Alignas(8) unsigned char scratch[65536];
    _Alignas(8) unsigned char work_buf[CLUB_BENCH_BLOB_MAX + 128];
    club_calls_bench_blob blob;
    int64_t time_us;
} club_calls_bench;

__attribute__((warn_unused_result)) bool club_calls_bench_open(club_calls_bench *bench);
__attribute__((warn_unused_result)) bool club_calls_bench_step(club_calls_bench *bench, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool club_calls_bench_config(club_calls_bench *bench, uint32_t renew_s, uint32_t base_s, uint32_t max_s);
__attribute__((warn_unused_result)) bool club_calls_bench_unlock(club_calls_bench *bench);
__attribute__((warn_unused_result)) bool club_calls_bench_monitor_up(club_calls_bench *bench);
__attribute__((warn_unused_result)) bool club_calls_bench_monitor_down(club_calls_bench *bench);
__attribute__((warn_unused_result)) bool club_calls_bench_tick(club_calls_bench *bench, uint32_t missed);
__attribute__((warn_unused_result)) bool club_calls_bench_restart(club_calls_bench *bench, uint64_t starts);
__attribute__((warn_unused_result)) bool club_calls_bench_answer(club_calls_bench *bench, uint64_t go_seq, uint16_t status, const char *body);
__attribute__((warn_unused_result)) bool club_calls_bench_answer_blob(club_calls_bench *bench, uint64_t go_seq, uint16_t status, const char *body);
__attribute__((warn_unused_result)) bool club_calls_bench_answer_outcome(club_calls_bench *bench, uint64_t go_seq, uint8_t outcome, uint16_t status);
__attribute__((warn_unused_result)) const club_calls_state *club_calls_bench_state(const club_calls_bench *bench);
__attribute__((warn_unused_result)) bool club_calls_bench_find_out(const club_calls_bench *bench, uint16_t kind, ev_head *head,
                                                                   const unsigned char **payload);
__attribute__((warn_unused_result)) uint32_t club_calls_bench_count_out(const club_calls_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) bool club_calls_bench_journal_has(const club_calls_bench *bench, const char *needle);
__attribute__((warn_unused_result)) bool club_calls_bench_outputs_have(const club_calls_bench *bench, const char *needle);
void club_calls_bench_fill(uint8_t *dst, uint32_t len, uint8_t seed);

#endif
