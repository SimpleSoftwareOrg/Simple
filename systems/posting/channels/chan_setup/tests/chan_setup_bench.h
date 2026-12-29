#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SETUP_TESTS_CHAN_SETUP_BENCH_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SETUP_TESTS_CHAN_SETUP_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/chan_setup/chan_setup.h"
#include "systems/posting/channels/chan_sync/chan_sync.h"
#include "systems/posting/channels/chan_watch/chan_watch.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum {
    CHAN_SETUP_BENCH_AREA = 524288,
    CHAN_SETUP_BENCH_JOURNAL = 262144,
    CHAN_SETUP_BENCH_STEP = 65536,
    CHAN_SETUP_BENCH_TEXT_CAP = 16384,
    CHAN_SETUP_BENCH_START_UTC = 1800000000
};

typedef struct chan_setup_bench_call {
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
    uint32_t person;
    uint64_t conn;
    const char *args;
} chan_setup_bench_call;

typedef struct chan_setup_bench {
    evtest_kit kit;
    char reply_text[CHAN_SETUP_BENCH_TEXT_CAP];
    uint32_t reply_len;
    uint8_t reply_error;
    uint8_t has_reply;
    uint8_t nobody_agrees;
    uint8_t reserved[1];
} chan_setup_bench;

__attribute__((warn_unused_result)) bool chan_setup_bench_open(chan_setup_bench *bench);
void chan_setup_bench_reset(chan_setup_bench *bench);
__attribute__((warn_unused_result)) chan_setup_state *chan_setup_bench_owners(void);
__attribute__((warn_unused_result)) chan_sync_book *chan_setup_bench_sync(void);
__attribute__((warn_unused_result)) chan_watch_book *chan_setup_bench_watch(void);
__attribute__((warn_unused_result)) posting_content_state *chan_setup_bench_content(void);
__attribute__((warn_unused_result)) posting_content_route_ids chan_setup_bench_place(uint8_t channel);

typedef struct chan_setup_bench_ev {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    const void *payload;
    int64_t time_us;
} chan_setup_bench_ev;

__attribute__((warn_unused_result)) evtest_rc chan_setup_bench_step(chan_setup_bench *bench, const chan_setup_bench_ev *spec);
__attribute__((warn_unused_result)) evtest_rc chan_setup_bench_add_person(chan_setup_bench *bench, uint32_t person, const char *name,
                                                                          const char *email);
__attribute__((warn_unused_result)) evtest_rc chan_setup_bench_remove_person(chan_setup_bench *bench, uint32_t person, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc chan_setup_bench_seed_owners(chan_setup_bench *bench, const char *const *emails, uint8_t count,
                                                                           int64_t time_us);
void chan_setup_bench_seed_ready_channel(uint8_t channel, uint8_t service, bool with_route, bool with_ids);

__attribute__((warn_unused_result)) evtest_rc chan_setup_bench_ask(chan_setup_bench *bench, const chan_setup_bench_call *call);
__attribute__((warn_unused_result)) evtest_rc chan_setup_bench_agree(chan_setup_bench *bench, const channels_switch_asked *asked);
__attribute__((warn_unused_result)) evtest_rc chan_setup_bench_ask_raw(chan_setup_bench *bench, const call_request *req,
                                                                       const unsigned char *tail, uint32_t tail_len);

__attribute__((warn_unused_result)) uint32_t chan_setup_bench_count(const chan_setup_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) bool chan_setup_bench_first(const chan_setup_bench *bench, uint16_t kind, ev_head *head_out,
                                                                const unsigned char **payload_out);
__attribute__((warn_unused_result)) bool chan_setup_bench_audit(const chan_setup_bench *bench, channels_setup_audited *out);
__attribute__((warn_unused_result)) bool chan_setup_bench_records_valid(const chan_setup_bench *bench);

#endif
