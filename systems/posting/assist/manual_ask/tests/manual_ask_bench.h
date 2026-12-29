#ifndef SYSTEMS_POSTING_ASSIST_MANUAL_ASK_TESTS_MANUAL_ASK_BENCH_H
#define SYSTEMS_POSTING_ASSIST_MANUAL_ASK_TESTS_MANUAL_ASK_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/assist/desk_setup/desk_setup.h"
#include "systems/posting/assist/manual/manual.h"
#include "systems/posting/assist/manual_ask/manual_ask.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    MANUAL_ASK_BENCH_AREA = 262144,
    MANUAL_ASK_BENCH_JOURNAL = 524288,
    MANUAL_ASK_BENCH_STEP = 131072,
    MANUAL_ASK_BENCH_START_UTC = 1800000000,
    MANUAL_ASK_BENCH_OWNER = 1,
    MANUAL_ASK_BENCH_EDITOR = 20,
    MANUAL_ASK_BENCH_APPROVER = 21,
    MANUAL_ASK_BENCH_READER = 22,
    MANUAL_ASK_BENCH_NOBODY = 99
};

typedef struct manual_ask_bench_call {
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
    uint32_t person;
    uint64_t conn;
    int64_t now_utc;
    const char *args;
} manual_ask_bench_call;

typedef struct manual_ask_bench_pack_spec {
    uint32_t num;
    uint8_t channel;
    uint8_t image_count;
    uint8_t approved;
    uint8_t reserved;
    int64_t due_utc;
    const char *text;
    const char *site_name;
} manual_ask_bench_pack_spec;

typedef struct manual_ask_bench {
    evtest_kit kit;
    char reply_text[MANUAL_ASK_JSON_BYTES];
    uint8_t reply_error;
    uint8_t has_reply;
    uint8_t reserved[6];
} manual_ask_bench;

__attribute__((warn_unused_result)) bool manual_ask_bench_open(manual_ask_bench *bench);
void manual_ask_bench_reset_facts(manual_ask_bench *bench);
__attribute__((warn_unused_result)) manual_ask_state *manual_ask_bench_state(void);
__attribute__((warn_unused_result)) manual_state *manual_ask_bench_manual(void);
__attribute__((warn_unused_result)) desk_setup_state *manual_ask_bench_owners(void);
__attribute__((warn_unused_result)) posting_content_state *manual_ask_bench_content(void);

void manual_ask_bench_id(uint8_t out[ASSIST_ID_BYTES], uint8_t tag, uint32_t num);
void manual_ask_bench_hex(const uint8_t *bytes, size_t len, char *out);
void manual_ask_bench_seed_owner(uint32_t person, const char *email);
void manual_ask_bench_seed_editor(uint32_t person, uint8_t role);
void manual_ask_bench_seed_approver(uint32_t person, uint8_t enabled);
void manual_ask_bench_seed_site(uint8_t channel, const char *name);
__attribute__((warn_unused_result)) bool manual_ask_bench_seed_pack(const manual_ask_bench_pack_spec *spec, uint8_t out_pub_id[ASSIST_ID_BYTES],
                                                                    uint8_t out_post_id[ASSIST_ID_BYTES]);

__attribute__((warn_unused_result)) evtest_rc manual_ask_bench_ask(manual_ask_bench *bench, const manual_ask_bench_call *call);
__attribute__((warn_unused_result)) evtest_rc manual_ask_bench_ask_raw(manual_ask_bench *bench, const call_request *req, core_str_t tail,
                                                                       int64_t now_utc);
__attribute__((warn_unused_result)) evtest_rc manual_ask_audit_ask_stored(manual_ask_bench *bench, const call_request *req,
                                                                          const unsigned char *tail, uint32_t tail_len);
__attribute__((warn_unused_result)) uint32_t manual_ask_bench_count(const manual_ask_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) bool manual_ask_bench_audit(const manual_ask_bench *bench, assist_manual_audited *out);
__attribute__((warn_unused_result)) bool manual_ask_bench_link(const manual_ask_bench *bench, assist_manual_link_recorded *out, char *url_out,
                                                               uint32_t *url_len);
__attribute__((warn_unused_result)) bool manual_ask_bench_closed(const manual_ask_bench *bench, assist_manual_closed *out);
__attribute__((warn_unused_result)) bool manual_ask_bench_blob_part(const manual_ask_bench *bench, io_blob_part *out, unsigned char *buf,
                                                                    uint32_t *out_len);
__attribute__((warn_unused_result)) bool manual_ask_bench_records_valid(const manual_ask_bench *bench);

void manual_ask_audit_mark_state(void);
__attribute__((warn_unused_result)) bool manual_ask_audit_state_same(void);
__attribute__((warn_unused_result)) bool manual_ask_audit_open_owner(manual_ask_bench *bench);
__attribute__((warn_unused_result)) bool manual_ask_audit_open_editor(manual_ask_bench *bench);
__attribute__((warn_unused_result)) bool manual_ask_audit_open_reader(manual_ask_bench *bench);
__attribute__((warn_unused_result)) bool manual_ask_audit_open_approver(manual_ask_bench *bench);
__attribute__((warn_unused_result)) bool manual_ask_audit_seed_person_only(uint32_t person, const char *email);
__attribute__((warn_unused_result)) bool manual_ask_audit_seed_link(const uint8_t pub_id[ASSIST_ID_BYTES], uint8_t channel, const char *url);
__attribute__((warn_unused_result)) bool manual_ask_audit_seed_closed(const uint8_t pub_id[ASSIST_ID_BYTES], uint8_t channel, uint8_t reason);
__attribute__((warn_unused_result)) uint32_t manual_ask_audit_output_total(const manual_ask_bench *bench);

#endif
