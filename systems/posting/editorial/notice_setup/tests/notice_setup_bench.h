#ifndef SYSTEMS_POSTING_EDITORIAL_NOTICE_SETUP_TESTS_NOTICE_SETUP_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_NOTICE_SETUP_TESTS_NOTICE_SETUP_BENCH_H

#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/notice_setup/notice_setup.h"
#include "systems/posting/editorial/notices/tests/notices_bench.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"

enum { SETUP_BENCH_ARGS = 1024, SETUP_BENCH_REPLY = 8192 };

typedef struct notice_setup_bench {
    notices_bench notices;
    evtest_kit kit;
    char reply[SETUP_BENCH_REPLY];
    editorial_notices_set set;
    editorial_switch_agreed agreed;
    uint32_t sets;
    uint32_t audits;
    uint32_t replies;
    uint32_t agrees;
    uint8_t is_error;
    uint8_t outcome;
    uint8_t reserved[2];
} notice_setup_bench;

void setup_bench_open(notice_setup_bench *bench);
void setup_bench_ask_as(notice_setup_bench *bench, uint8_t caller, const char *args, uint32_t person);
void setup_bench_ask_switch(notice_setup_bench *bench, const channels_switch_asked *asked);
void setup_bench_ask(notice_setup_bench *bench, const char *args, uint32_t person);

#endif
