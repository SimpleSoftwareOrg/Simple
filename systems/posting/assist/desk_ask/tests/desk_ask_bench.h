#ifndef SYSTEMS_POSTING_ASSIST_DESK_ASK_TESTS_DESK_ASK_BENCH_H
#define SYSTEMS_POSTING_ASSIST_DESK_ASK_TESTS_DESK_ASK_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/assist/desk_ask/desk_ask.h"
#include "systems/posting/assist/desk_jobs/desk_jobs.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    DESK_ASK_BENCH_AREA = 262144,
    DESK_ASK_BENCH_JOURNAL = 524288,
    DESK_ASK_BENCH_STEP = 131072,
    DESK_ASK_BENCH_START_UTC = 1800000000,
    DESK_ASK_BENCH_WORKER = 77
};

typedef struct desk_ask_bench_call {
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
    uint32_t person;
    uint64_t conn;
    int64_t now_utc;
    const char *args;
} desk_ask_bench_call;

typedef struct desk_ask_bench_job_spec {
    uint32_t num;
    uint8_t channel;
    uint8_t image_count;
    uint8_t approved;
    uint8_t reserved;
    int64_t due_utc;
    const char *text;
    uint8_t playbook_byte;
    uint8_t pad[7];
} desk_ask_bench_job_spec;

typedef struct desk_ask_bench {
    evtest_kit kit;
    char reply_text[DESK_ASK_JSON_BYTES];
    uint8_t reply_error;
    uint8_t has_reply;
    uint8_t reserved[6];
} desk_ask_bench;

__attribute__((warn_unused_result)) bool desk_ask_bench_open(desk_ask_bench *bench);
void desk_ask_bench_reset_facts(desk_ask_bench *bench);
__attribute__((warn_unused_result)) desk_ask_state *desk_ask_bench_state(void);
__attribute__((warn_unused_result)) desk_jobs_state *desk_ask_bench_jobs(void);
__attribute__((warn_unused_result)) posting_content_state *desk_ask_bench_content(void);

void desk_ask_bench_id(uint8_t out[ASSIST_ID_BYTES], uint8_t tag, uint32_t num);
void desk_ask_bench_hex(const uint8_t *bytes, size_t len, char *out);
void desk_ask_bench_fill(uint8_t *bytes, size_t len, uint8_t value);

typedef struct desk_ask_bench_ev {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    const void *payload;
    int64_t now_utc;
} desk_ask_bench_ev;

__attribute__((warn_unused_result)) evtest_rc desk_ask_bench_step(desk_ask_bench *bench, const desk_ask_bench_ev *ev_spec);
__attribute__((warn_unused_result)) evtest_rc desk_ask_bench_set_caller(desk_ask_bench *bench, uint32_t person, uint8_t enabled);
__attribute__((warn_unused_result)) evtest_rc desk_ask_bench_set_site(desk_ask_bench *bench, uint8_t channel, uint16_t site_id, uint8_t flags);
__attribute__((warn_unused_result)) evtest_rc desk_ask_bench_set_lease_minutes(desk_ask_bench *bench, uint32_t minutes);
__attribute__((warn_unused_result)) evtest_rc desk_ask_bench_tick(desk_ask_bench *bench, int64_t now_utc);
__attribute__((warn_unused_result)) evtest_rc desk_ask_bench_ask(desk_ask_bench *bench, const desk_ask_bench_call *call);
__attribute__((warn_unused_result)) evtest_rc desk_ask_bench_ask_raw(desk_ask_bench *bench, const call_request *req, core_str_t tail, int64_t now_utc);

__attribute__((warn_unused_result)) bool desk_ask_bench_seed_job(const desk_ask_bench_job_spec *spec, uint8_t out_job_id[ASSIST_ID_BYTES],
                                                                 uint8_t out_pub_id[ASSIST_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t desk_ask_bench_count(const desk_ask_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) bool desk_ask_bench_audit(const desk_ask_bench *bench, assist_desk_audited *out);
__attribute__((warn_unused_result)) bool desk_ask_bench_blob_audit(const desk_ask_bench *bench, assist_desk_blob_audited *out);
__attribute__((warn_unused_result)) bool desk_ask_bench_claimed(const desk_ask_bench *bench, assist_job_claimed *out);
__attribute__((warn_unused_result)) bool desk_ask_bench_reported(const desk_ask_bench *bench, assist_job_reported *out, unsigned char *tail,
                                                                 uint32_t *tail_len);
__attribute__((warn_unused_result)) bool desk_ask_bench_renewed(const desk_ask_bench *bench, assist_lease_renewed *out);
__attribute__((warn_unused_result)) bool desk_ask_bench_expired(const desk_ask_bench *bench, assist_lease_expired *out);
__attribute__((warn_unused_result)) bool desk_ask_bench_records_valid(const desk_ask_bench *bench);

#endif
