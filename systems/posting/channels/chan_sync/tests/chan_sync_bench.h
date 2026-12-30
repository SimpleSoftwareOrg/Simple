#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_TESTS_CHAN_SYNC_BENCH_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_TESTS_CHAN_SYNC_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/chan_sync/chan_sync.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_book/posting_book.h"
#include "systems/posting/shared/posting_last_look/posting_last_look.h"

enum {
    BENCH_SYSTEM = 7,
    BENCH_PUB_DUE_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    BENCH_CHANNEL_DESC_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    BENCH_CHANNEL_SET_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2,
    BENCH_PUB_FOLLOW_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 3,
    BENCH_MISSED_LIMIT_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 4,
    BENCH_FOLLOW_ALERT_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 5,
    BENCH_ACCOUNT_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 6,
    BENCH_BASE_TIME_S = 1796032800,
    BENCH_TOKEN_AGE_S = 700
};

__attribute__((warn_unused_result)) bool chan_sync_bench_open(void);
void bench_event_starts(const uint8_t pub_id[CHANNELS_ID_BYTES], int64_t start_utc);
__attribute__((warn_unused_result)) const chan_sync_book *chan_sync_bench_book(void);
void bench_set_time_s(int64_t time_s);
void bench_set_unknown_time(void);
__attribute__((warn_unused_result)) bool chan_sync_bench_preset(const chan_sync_book *book);
__attribute__((warn_unused_result)) bool chan_sync_bench_refold(void);
__attribute__((warn_unused_result)) bool chan_sync_bench_fold(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool chan_sync_bench_step(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool bench_leaves(uint8_t channel);
__attribute__((warn_unused_result)) bool chan_sync_bench_start(uint64_t starts);
__attribute__((warn_unused_result)) bool bench_tick(uint32_t missed);
__attribute__((warn_unused_result)) bool bench_tick_or_idle(uint32_t missed);

void bench_make_id(uint8_t out_id[CHANNELS_ID_BYTES], uint32_t number);
__attribute__((warn_unused_result)) bool bench_add_tokenless_channel(uint8_t channel, uint8_t service, uint8_t outcome_class, uint16_t flags);
__attribute__((warn_unused_result)) bool bench_add_channel(uint8_t channel, uint8_t service, uint8_t outcome_class, uint16_t flags);
__attribute__((warn_unused_result)) bool bench_add_mode_channel(uint8_t channel, uint8_t mode, uint8_t outcome_class);
__attribute__((warn_unused_result)) bool bench_store_seen(uint8_t state);
__attribute__((warn_unused_result)) bool bench_set_switch(uint8_t channel, uint8_t enabled);
__attribute__((warn_unused_result)) bool bench_set_channel_enabled(uint8_t channel, uint8_t enabled);
__attribute__((warn_unused_result)) bool bench_set_gap(uint8_t channel, uint32_t min_gap_s);
__attribute__((warn_unused_result)) bool bench_set_missed_limit(uint32_t limit_s);
__attribute__((warn_unused_result)) posting_last_look_book *bench_last_look(void);
__attribute__((warn_unused_result)) posting_book_pub *bench_hold_message(uint32_t pub_num, uint32_t post_num, uint8_t channel);
__attribute__((warn_unused_result)) bool bench_queue_pub(uint32_t pub_num, uint8_t channel, uint8_t mode);
__attribute__((warn_unused_result)) bool bench_answer(const outcall_done *done);
__attribute__((warn_unused_result)) outcall_done bench_make_done(uint32_t call, uint8_t service, uint16_t operation, uint8_t outcome);
__attribute__((warn_unused_result)) outcall_done bench_done_with_arg(const outcall_done *base, const channels_done_arg *arg);

typedef struct bench_tail_buf {
    void *fixed;
    uint32_t fixed_len;
    char *tail;
    uint32_t tail_cap;
} bench_tail_buf;

__attribute__((warn_unused_result)) uint32_t chan_sync_bench_out_count(void);
__attribute__((warn_unused_result)) uint32_t chan_sync_bench_wakes(void);
__attribute__((warn_unused_result)) uint32_t bench_count_kind(uint16_t kind);
__attribute__((warn_unused_result)) bool bench_find_output(uint16_t kind, uint32_t nth, void *out, uint32_t len);
__attribute__((warn_unused_result)) bool bench_find_output_tail(uint16_t kind, uint32_t nth, const bench_tail_buf *buf);

#endif
