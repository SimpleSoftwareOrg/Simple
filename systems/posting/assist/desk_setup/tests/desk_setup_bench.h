#ifndef SYSTEMS_POSTING_ASSIST_DESK_SETUP_TESTS_DESK_SETUP_BENCH_H
#define SYSTEMS_POSTING_ASSIST_DESK_SETUP_TESTS_DESK_SETUP_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/assist/desk_ask/desk_ask.h"
#include "systems/posting/assist/desk_jobs/desk_jobs.h"
#include "systems/posting/assist/desk_setup/desk_setup.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum {
    DESK_SETUP_BENCH_AREA = 262144,
    DESK_SETUP_BENCH_JOURNAL = 262144,
    DESK_SETUP_BENCH_STEP = 65536,
    DESK_SETUP_BENCH_TEXT_CAP = 2048,
    DESK_SETUP_BENCH_START_UTC = 1800000000
};

typedef struct desk_setup_bench_call {
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
    uint32_t person;
    uint64_t conn;
    const char *args;
} desk_setup_bench_call;

typedef struct desk_setup_bench {
    evtest_kit kit;
    char reply_text[DESK_SETUP_BENCH_TEXT_CAP];
    uint32_t reply_len;
    uint8_t reply_error;
    uint8_t has_reply;
    uint8_t reserved[2];
} desk_setup_bench;

__attribute__((warn_unused_result)) bool desk_setup_bench_open(desk_setup_bench *bench);
void desk_setup_bench_reset(desk_setup_bench *bench);
__attribute__((warn_unused_result)) desk_setup_state *desk_setup_bench_owners(void);
__attribute__((warn_unused_result)) desk_ask_state *desk_setup_bench_ask_state(void);
__attribute__((warn_unused_result)) desk_jobs_state *desk_setup_bench_jobs(void);

typedef struct desk_setup_bench_ev {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    const void *payload;
    int64_t time_us;
} desk_setup_bench_ev;

__attribute__((warn_unused_result)) evtest_rc desk_setup_bench_step(desk_setup_bench *bench, const desk_setup_bench_ev *event);
__attribute__((warn_unused_result)) evtest_rc desk_setup_bench_add_person(desk_setup_bench *bench, uint32_t person, const char *name,
                                                                          const char *email);
__attribute__((warn_unused_result)) evtest_rc desk_setup_bench_remove_person(desk_setup_bench *bench, uint32_t person, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc desk_setup_bench_seed_owners(desk_setup_bench *bench, const char *const *emails, uint8_t count,
                                                                           int64_t time_us);

__attribute__((warn_unused_result)) evtest_rc desk_setup_bench_ask(desk_setup_bench *bench, const desk_setup_bench_call *call);
__attribute__((warn_unused_result)) evtest_rc desk_setup_bench_ask_raw(desk_setup_bench *bench, const call_request *req,
                                                                       const unsigned char *tail, uint32_t tail_len);

__attribute__((warn_unused_result)) uint32_t desk_setup_bench_count(const desk_setup_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) bool desk_setup_bench_first(const desk_setup_bench *bench, uint16_t kind, ev_head *head_out,
                                                                const unsigned char **payload_out);
__attribute__((warn_unused_result)) bool desk_setup_bench_audit(const desk_setup_bench *bench, assist_setup_audited *out);
__attribute__((warn_unused_result)) bool desk_setup_bench_records_valid(const desk_setup_bench *bench);

__attribute__((warn_unused_result)) bool desk_setup_audit_open_seeded(desk_setup_bench *bench, const char *person_email, const char *owner_email);
__attribute__((warn_unused_result)) evtest_rc desk_setup_audit_ask_call(desk_setup_bench *bench, uint16_t tool, const char *args);
__attribute__((warn_unused_result)) evtest_rc desk_setup_audit_ask_stored(desk_setup_bench *bench, const call_request *req,
                                       const unsigned char *tail, uint32_t tail_len);
void desk_setup_audit_mark_state(void);
__attribute__((warn_unused_result)) bool desk_setup_audit_state_same(void);
__attribute__((warn_unused_result)) uint32_t desk_setup_audit_output_total(const desk_setup_bench *bench);

#endif
