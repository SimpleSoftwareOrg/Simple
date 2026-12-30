#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_PICTURE_TESTS_CHAN_PICTURE_BENCH_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_PICTURE_TESTS_CHAN_PICTURE_BENCH_H

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/channels/chan_picture/chan_picture.h"

enum { PIC_BENCH_STEP = 16384, PIC_BENCH_JOURNAL = 1048576, PIC_BENCH_NOON = 1800014400, PIC_BENCH_TEXT = 4096 };

extern const char PIC_BENCH_STORE[];

typedef struct pic_bench {
    evtest_kit kit;
    char request[PIC_BENCH_TEXT];
    outcall_want want;
    outcall_request_headers fixed;
    outcall_result result;
    channels_picture_said said;
    uint64_t go_seq;
    int64_t utc;
    uint32_t wants;
    uint32_t requests;
    uint32_t results;
    uint32_t saids;
} pic_bench;

void pic_bench_open(pic_bench *bench);
void pic_bench_restart(pic_bench *bench);
void pic_bench_base(const char *base);
void pic_bench_pictures(const char *const *addresses, uint8_t count);
void pic_bench_wanted(pic_bench *bench, uint8_t channel, uint8_t pub);
void pic_bench_tick(pic_bench *bench, uint32_t advance_s);
void pic_bench_go(pic_bench *bench, const outcall_want *want);
void pic_bench_answer(pic_bench *bench, uint16_t status, uint8_t outcome);
void pic_bench_done(pic_bench *bench, uint8_t outcome);
void pic_bench_round(pic_bench *bench, uint16_t status);
__attribute__((warn_unused_result)) bool pic_bench_find(const pic_bench *bench, const char *words);

#endif
