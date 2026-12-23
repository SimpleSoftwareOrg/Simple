#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_WATCH_TESTS_CHAN_WATCH_BENCH_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_WATCH_TESTS_CHAN_WATCH_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"
#include "systems/posting/channels/chan_watch/chan_watch.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum {
    CHAN_WATCH_BENCH_SYSTEM = 7,
    CHAN_WATCH_BENCH_PUB_LIVE_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    CHAN_WATCH_BENCH_PUB_FAILED_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    CHAN_WATCH_BENCH_POST_WITHDRAWN_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2,
    CHAN_WATCH_BENCH_PUB_DUE_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 3,
    CHAN_WATCH_BENCH_CHANNEL_DESC_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 4,
    CHAN_WATCH_BENCH_CHANNEL_SET_KIND = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 5,
    CHAN_WATCH_BENCH_BASE_TIME_S = 1796032800
};

typedef struct chan_watch_tail_buf {
    void *fixed;
    uint32_t fixed_len;
    char *tail;
    uint32_t tail_cap;
} chan_watch_tail_buf;

bool chan_watch_bench_open(void);
void chan_watch_bench_switch(bool is_on, bool is_halted);
const chan_watch_book *chan_watch_bench_book(void);
void chan_watch_bench_event_starts(uint32_t pub_num, int64_t start_utc);
void chan_watch_bench_set_time_s(int64_t time_s);
void chan_watch_bench_set_unknown_time(void);
int64_t chan_watch_bench_time_s(void);
bool chan_watch_bench_preset(const chan_watch_book *book);
bool chan_watch_bench_fold(uint16_t kind, const void *payload, uint32_t len);
bool chan_watch_bench_step(uint16_t kind, const void *payload, uint32_t len);
bool chan_watch_bench_start(uint64_t starts);
evtest_idle chan_watch_bench_idle(void);
bool chan_watch_bench_tick(uint32_t missed);

void chan_watch_bench_make_id(uint8_t out_id[CHANNELS_ID_BYTES], uint32_t number);
bool chan_watch_bench_add_channel(uint8_t channel, uint8_t service, uint8_t mode, uint8_t outcome_class);
bool chan_watch_bench_set_config(uint32_t first_delay_s, uint32_t repeat_s, uint16_t watch_days);
bool chan_watch_bench_set_until(uint32_t pub_num, uint8_t channel, int64_t until_utc);
bool chan_watch_bench_pub_due(uint32_t pub_num, uint32_t post_num, uint32_t revision, uint8_t channel);
bool chan_watch_bench_pub_live(uint32_t pub_num, uint8_t channel, int64_t live_utc, const char *remote_id);
bool chan_watch_bench_pub_failed(uint32_t pub_num, uint8_t channel);
bool chan_watch_bench_post_withdrawn(uint32_t post_num, uint32_t revision);
bool chan_watch_bench_reactor_start(uint32_t pub_num, uint32_t call, uint8_t channel, uint8_t service);
bool chan_watch_bench_reactor_end(uint32_t pub_num, uint32_t call, uint8_t channel);
bool chan_watch_bench_answer(const outcall_done *done);
outcall_done chan_watch_bench_make_done(uint32_t call, uint8_t service, uint8_t outcome, uint8_t verdict);

uint32_t chan_watch_bench_out_count(void);
uint32_t chan_watch_bench_count_kind(uint16_t kind);
bool chan_watch_bench_output_at(uint32_t index, ev_head *head, const unsigned char **payload);
bool chan_watch_bench_find_output(uint16_t kind, uint32_t nth, void *out, uint32_t len);
bool chan_watch_bench_find_output_tail(uint16_t kind, uint32_t nth, const chan_watch_tail_buf *buf);

void chan_watch_audit_snapshot(chan_watch_book *out);
bool chan_watch_audit_unchanged(const chan_watch_book *before);
bool chan_watch_audit_no_outputs(void);
bool chan_watch_audit_fold_event(uint16_t kind, const void *fixed, const void *tail, uint32_t tail_len);

#endif
