#ifndef SYSTEMS_POSTING_CHANNELS_NOTICE_SEND_TESTS_NOTICE_SEND_BENCH_H
#define SYSTEMS_POSTING_CHANNELS_NOTICE_SEND_TESTS_NOTICE_SEND_BENCH_H

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/channels/notice_send/notice_send.h"

enum {
    SEND_BENCH_FOREIGN = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS,
    SEND_BENCH_STEP = 131072,
    SEND_BENCH_JOURNAL = 1048576,
    SEND_BENCH_NOON = 1800014400
};

static const int64_t SEND_BENCH_CHAT = -1001234567890;

typedef struct notice_send_bench {
    evtest_kit kit;
    char request[NOTICE_SEND_BODY_MAX * 2];
    outcall_want want;
    outcall_request fixed;
    outcall_result result;
    channels_notice_ended ended;
    uint64_t go_seq;
    uint32_t wants;
    uint32_t requests;
    uint32_t results;
    uint32_t ends;
    uint32_t wakes;
    uint8_t is_first;
    uint8_t reserved[3];
} notice_send_bench;

void send_bench_open(notice_send_bench *bench);
void send_bench_restart(notice_send_bench *bench);
void send_bench_set(notice_send_bench *bench, int64_t chat_id, uint8_t enabled);
void send_bench_wanted(notice_send_bench *bench, uint32_t number, const char *text);
void send_bench_write(notice_send_bench *bench, uint32_t number, const char *text);
void send_bench_tick(notice_send_bench *bench);
void send_bench_go(notice_send_bench *bench, const outcall_want *want, int64_t utc);
void send_bench_answer(notice_send_bench *bench, const outcall_answered *event, const char *body);
void send_bench_done(notice_send_bench *bench, uint8_t outcome);
void send_bench_flight(notice_send_bench *bench);
__attribute__((warn_unused_result)) const char *send_bench_body(const notice_send_bench *bench);
__attribute__((warn_unused_result)) bool send_bench_find(const notice_send_bench *bench, const char *words);

#endif
