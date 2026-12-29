#ifndef SYSTEMS_POSTING_EDITORIAL_NOTICES_TESTS_NOTICES_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_NOTICES_TESTS_NOTICES_BENCH_H

#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/notices/tests/notice_words_bench.h"
#include "systems/posting/editorial/notices/notices.h"

enum {
    NOTICES_BENCH_FOREIGN = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS,
    NOTICES_BENCH_AREA = 65536,
    NOTICES_BENCH_STEP = 65536,
    NOTICES_BENCH_JOURNAL = 1048576,
    NOTICES_BENCH_NOON = 1800014400,
    NOTICES_BENCH_DAY = 86400
};

static const int64_t NOTICES_BENCH_CHAT = -1001234567890;

typedef struct notices_bench {
    notice_words_bench words;
    evtest_kit kit;
    char sent[EDITORIAL_NOTICE_TEXT_MAX + 1];
    editorial_notice_wanted wanted;
    uint32_t wake_s;
    uint8_t has_sent;
    uint8_t is_silent;
    uint8_t reserved[2];
} notices_bench;

void notices_bench_open(notices_bench *bench);
void notices_bench_restart(notices_bench *bench);
__attribute__((warn_unused_result)) const notices_state *notices_bench_state(void);
__attribute__((warn_unused_result)) notices_state *notices_bench_edit(void);
__attribute__((warn_unused_result)) posting_ask_access *notices_bench_access(void);
__attribute__((warn_unused_result)) notices_facts notices_bench_facts(int64_t utc);
__attribute__((warn_unused_result)) posting_alert_record *notices_bench_alert(notices_bench *bench, uint8_t kind, int64_t opened_utc);
void notices_bench_set(notices_bench *bench, const editorial_notices_set *set, int64_t utc);
void notices_bench_choose(notices_bench *bench, int64_t chat_id, uint8_t enabled, int64_t utc);
void notices_bench_ended(notices_bench *bench, const channels_notice_ended *ended, int64_t utc);
void notices_bench_switch(notices_bench *bench, uint8_t enabled, int64_t utc);
void notices_bench_store(notices_bench *bench, const channels_store_seen *seen);
__attribute__((warn_unused_result)) bool notices_bench_tick(notices_bench *bench, int64_t utc);
void notices_bench_end(notices_bench *bench, uint8_t result, int64_t utc);
__attribute__((warn_unused_result)) uint32_t notices_bench_raise(notices_bench *bench, const ev_handler *handler, uint16_t kind);
__attribute__((warn_unused_result)) uint32_t notices_bench_run(notices_bench *bench, int64_t from, int64_t until);

#endif
