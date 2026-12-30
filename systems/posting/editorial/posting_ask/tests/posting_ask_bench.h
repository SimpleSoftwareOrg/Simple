#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_TESTS_POSTING_ASK_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_TESTS_POSTING_ASK_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    POSTING_ASK_BENCH_AREA = 262144,
    POSTING_ASK_BENCH_JOURNAL = 524288,
    POSTING_ASK_BENCH_STEP = 131072,
    POSTING_ASK_BENCH_BLOBS = 4,
    POSTING_ASK_BENCH_START_UTC = 1800000000
};

typedef struct posting_ask_bench_blob {
    uint8_t hash[EDITORIAL_HASH_BYTES];
    uint32_t bytes;
    uint8_t used;
    uint8_t reserved[3];
    unsigned char data[EDITORIAL_TEXT_MAX];
} posting_ask_bench_blob;

typedef struct posting_ask_bench_call {
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
    uint32_t person;
    uint64_t conn;
    const char *args;
} posting_ask_bench_call;

typedef struct posting_ask_bench_post_spec {
    uint32_t num;
    uint8_t channel;
    uint8_t reserved[3];
    int64_t start_utc;
    const char *text;
} posting_ask_bench_post_spec;

typedef struct posting_ask_bench {
    evtest_kit kit;
    posting_ask_bench_blob blobs[POSTING_ASK_BENCH_BLOBS];
    bool hide_blobs;
    uint8_t reserved[7];
    int64_t shift_s;
} posting_ask_bench;

typedef struct posting_ask_bench_pub_spec {
    int64_t due_utc;
    uint32_t num;
    uint32_t post;
    uint32_t revision;
    uint8_t channel;
    uint8_t state;
    uint8_t reason;
    uint8_t mode;
    const char *remote_id;
} posting_ask_bench_pub_spec;

__attribute__((warn_unused_result)) bool posting_ask_bench_open(posting_ask_bench *bench);
void posting_ask_bench_reset_facts(posting_ask_bench *bench);
__attribute__((warn_unused_result)) posting_ask_access *posting_ask_bench_access(void);
__attribute__((warn_unused_result)) posts_state *posting_ask_bench_posts(void);
__attribute__((warn_unused_result)) publications_book *posting_ask_bench_pubs(void);
__attribute__((warn_unused_result)) drafting_state *posting_ask_bench_drafting(void);
__attribute__((warn_unused_result)) rules_state *posting_ask_bench_rules(void);
__attribute__((warn_unused_result)) posting_content_state *posting_ask_bench_content(void);
__attribute__((warn_unused_result)) schedule_state *posting_ask_bench_schedule(void);
__attribute__((warn_unused_result)) week_batch_state *posting_ask_bench_week_batch(void);
__attribute__((warn_unused_result)) pub_follow_state *posting_ask_bench_follow(void);
__attribute__((warn_unused_result)) pub_marks_state *posting_ask_bench_marks(void);
__attribute__((warn_unused_result)) posting_alerts_state *posting_ask_bench_alerts(void);
__attribute__((warn_unused_result)) bool posting_ask_bench_shown(const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t out_hash[EDITORIAL_HASH_BYTES]);

void posting_ask_bench_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t num);
void posting_ask_bench_hex(const uint8_t *bytes, size_t len, char *out);
void posting_ask_bench_put_blob(posting_ask_bench *bench, const unsigned char *data, uint32_t len,
                                uint8_t out_hash[EDITORIAL_HASH_BYTES]);
void posting_ask_bench_corrupt_blob(posting_ask_bench *bench, uint32_t slot, unsigned char byte);

__attribute__((warn_unused_result)) evtest_rc posting_ask_bench_step(posting_ask_bench *bench, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) evtest_rc posting_ask_bench_set_editor(posting_ask_bench *bench, uint32_t person, uint8_t role);
__attribute__((warn_unused_result)) evtest_rc posting_ask_bench_set_approver(posting_ask_bench *bench, uint32_t person, uint8_t enabled);
__attribute__((warn_unused_result)) evtest_rc posting_ask_bench_ask(posting_ask_bench *bench, const posting_ask_bench_call *call);
__attribute__((warn_unused_result)) evtest_rc posting_ask_bench_ask_raw(posting_ask_bench *bench, const call_request *req, const unsigned char *tail,
                                                                        uint32_t tail_len);

__attribute__((warn_unused_result)) uint32_t posting_ask_bench_count(const posting_ask_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) bool posting_ask_bench_answer(const posting_ask_bench *bench, editorial_posting_answered *out);
__attribute__((warn_unused_result)) bool posting_ask_bench_words(const posting_ask_bench *bench, char *out, size_t cap);
__attribute__((warn_unused_result)) bool posting_ask_bench_payload(const posting_ask_bench *bench, uint16_t kind, void *out, uint32_t len);
__attribute__((warn_unused_result)) bool posting_ask_bench_seed_pub(const posting_ask_bench_pub_spec *spec);
__attribute__((warn_unused_result)) bool posting_ask_bench_due(const posting_ask_bench *bench, int64_t *out_due_utc);
__attribute__((warn_unused_result)) bool posting_ask_bench_seed_place(uint8_t channel, uint8_t kind, const char *value);
__attribute__((warn_unused_result)) bool posting_ask_bench_copy(const posting_ask_bench *bench, uint16_t kind, void *dest, uint32_t room);
__attribute__((warn_unused_result)) bool posting_ask_bench_mark_approved(uint32_t slot);
__attribute__((warn_unused_result)) bool posting_ask_bench_audit(const posting_ask_bench *bench, editorial_posting_audited *out);
__attribute__((warn_unused_result)) bool posting_ask_bench_cleared(const posting_ask_bench *bench, editorial_desk_cleared *out);
__attribute__((warn_unused_result)) bool posting_ask_bench_seed_post(const posting_ask_bench_post_spec *spec, uint8_t out_hash[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool posting_ask_bench_approval_hash(uint32_t slot, uint8_t out_hash[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool posting_ask_bench_seed_event_cut(const uint8_t event_id[EDITORIAL_ID_BYTES], uint16_t cut_mask);
__attribute__((warn_unused_result)) bool posting_ask_bench_records_valid(const posting_ask_bench *bench);

#endif
