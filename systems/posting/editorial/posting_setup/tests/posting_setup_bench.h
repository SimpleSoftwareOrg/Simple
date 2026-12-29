#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_SETUP_TESTS_POSTING_SETUP_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_SETUP_TESTS_POSTING_SETUP_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum {
    POSTING_SETUP_BENCH_AREA = 524288,
    POSTING_SETUP_BENCH_JOURNAL = 524288,
    POSTING_SETUP_BENCH_STEP = 131072,
    POSTING_SETUP_BENCH_TEXT_CAP = 2048,
    POSTING_SETUP_BENCH_BLOB_CAP = 16384,
    POSTING_SETUP_BENCH_START_UTC = 1800000000
};

typedef struct posting_setup_bench_call {
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
    uint32_t person;
    uint64_t conn;
    const char *args;
} posting_setup_bench_call;

typedef struct posting_setup_bench {
    evtest_kit kit;
    char reply_text[POSTING_SETUP_BENCH_TEXT_CAP];
    uint32_t reply_len;
    uint8_t reply_error;
    uint8_t has_reply;
    uint8_t has_blob;
    uint8_t reserved;
    unsigned char blob_data[POSTING_SETUP_BENCH_BLOB_CAP];
    uint32_t blob_len;
} posting_setup_bench;

__attribute__((warn_unused_result)) bool posting_setup_bench_open(posting_setup_bench *bench);
void posting_setup_bench_reset(posting_setup_bench *bench);
__attribute__((warn_unused_result)) posting_setup_state *posting_setup_bench_owners(void);
__attribute__((warn_unused_result)) posting_ask_access *posting_setup_bench_access(void);
__attribute__((warn_unused_result)) rules_state *posting_setup_bench_rules(void);
__attribute__((warn_unused_result)) drafting_state *posting_setup_bench_drafting(void);
__attribute__((warn_unused_result)) schedule_state *posting_setup_bench_schedule(void);
__attribute__((warn_unused_result)) posts_state *posting_setup_bench_posts(void);
__attribute__((warn_unused_result)) posting_content_state *posting_setup_bench_content(void);

typedef struct posting_setup_bench_ev {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    const void *payload;
    int64_t time_us;
} posting_setup_bench_ev;

__attribute__((warn_unused_result)) evtest_rc posting_setup_bench_step(posting_setup_bench *bench, const posting_setup_bench_ev *event);
__attribute__((warn_unused_result)) evtest_rc posting_setup_bench_add_person(posting_setup_bench *bench, uint32_t person, const char *name,
                                                                             const char *email);
__attribute__((warn_unused_result)) evtest_rc posting_setup_bench_set_email(posting_setup_bench *bench, uint32_t person, const char *email,
                                                                            int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc posting_setup_bench_remove_person(posting_setup_bench *bench, uint32_t person, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc posting_setup_bench_seed_owners(posting_setup_bench *bench, const char *const *emails, uint8_t count,
                                                                              int64_t time_us);

__attribute__((warn_unused_result)) evtest_rc posting_setup_bench_ask(posting_setup_bench *bench, const posting_setup_bench_call *call);
__attribute__((warn_unused_result)) evtest_rc posting_setup_bench_ask_raw(posting_setup_bench *bench, const call_request *req,
                                                                          const unsigned char *tail, uint32_t tail_len);
__attribute__((warn_unused_result)) evtest_rc posting_setup_bench_run_show_handoff(posting_setup_bench *bench);

__attribute__((warn_unused_result)) uint32_t posting_setup_bench_count(const posting_setup_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) bool posting_setup_bench_first(const posting_setup_bench *bench, uint16_t kind, ev_head *head_out,
                                                                   const unsigned char **payload_out);
__attribute__((warn_unused_result)) bool posting_setup_bench_audit(const posting_setup_bench *bench, editorial_setup_audited *out);
void posting_setup_bench_capture(posting_setup_bench *bench);
__attribute__((warn_unused_result)) bool posting_setup_bench_records_valid(const posting_setup_bench *bench);

#endif
